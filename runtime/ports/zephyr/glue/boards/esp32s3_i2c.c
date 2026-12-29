/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The I2C buses over the ESP32-S3's controllers: those that the firmware's devicetree
 * lists in the property buses of its node zephyr,user, by their places there.
 *
 * A controller takes a whole transfer at once, its commands and what it sends, and then
 * runs to a stop by itself, so a handler that is late changes nothing on the wire.  Its
 * memory for what it sends has 32 bytes, two of them the part's address before the bytes
 * sent and before those read, which leaves an exchange its room.
 *
 * Its pads are on it for one transfer and are plain pins otherwise, let go and read: so
 * each transfer begins from the controller's reset state, whatever became of the one
 * before.  At a byte that the part refused it stops by itself; it cannot be asked for an
 * earlier stop, and one that does not end is taken off its pads.
 *
 * SMLM_ESP32S3_SEED_OWN_BOUND leaves the controller its own bound for a part that holds
 * the clock.
 */

#include <hal/gpio_ll.h>
#include <hal/i2c_ll.h>
#include <soc/gpio_sig_map.h>
#include <soc/i2c_reg.h>
#include <soc/soc.h>
#include <soc/system_reg.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/interrupt_controller/intc_esp32.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>

#include "board.h"
#include "i2c_alarm.h"
#include "smlm_zephyr.h"

BUILD_ASSERT(SMLM_ZEPHYR_I2C_ROOM + 2 <= I2C_LL_FIFO_LEN,
    "an exchange and the part's two addresses fit the controller's memory");

/*
 * The clocks that are asked for, of the chip's crystal.  The vendor's arithmetic has the
 * clock low for half of its period, and a fast part may ask for 1.3 us.
 */
enum { CRYSTAL_HZ = 40000000, SLOW_HZ = 100000, FAST_HZ = 375000 };

/* Pulses of a line that are shorter are none, in the crystal's periods. */
enum { FILTERED = 7 };

/*
 * The controller gives up by itself what does not move for two to this power of the
 * crystal's periods, 105 ms, the most that it takes.  That is above the driver's bound,
 * which is the one that a part meets; the vendor's settings leave a tenth of that or less.
 */
enum { OWN_BOUND = 22 };

typedef struct controller {
	i2c_dev_t	*i2c;
	int		 port;		/* the chip's number for it */
	int		 source;	/* of its interrupt */
	uint32_t	 data;		/* its signals, each way */
	uint32_t	 clock;
} controller_t;

#define	IS_SECOND(node)	(DT_REG_ADDR(node) == DT_REG_ADDR(DT_NODELABEL(i2c1)))
#define	CONTROLLER_AT(node)	{					\
	.i2c = IS_SECOND(node) ? &I2C1 : &I2C0,				\
	.port = IS_SECOND(node) ? 1 : 0,				\
	.source = DT_IRQN(node),					\
	.data = IS_SECOND(node) ? I2CEXT1_SDA_OUT_IDX : I2CEXT0_SDA_OUT_IDX, \
	.clock = IS_SECOND(node) ? I2CEXT1_SCL_OUT_IDX : I2CEXT0_SCL_OUT_IDX },
#define	CONTROLLER(node, property, n)					\
	CONTROLLER_AT(DT_PHANDLE_BY_IDX(node, property, n))

static const controller_t controllers[] = {
	DT_FOREACH_PROP_ELEM(DT_PATH(zephyr_user), buses, CONTROLLER)
};

BUILD_ASSERT(ARRAY_SIZE(controllers) == SMLM_ZEPHYR_I2C_BUSES,
    "the board's table and its devicetree have the same buses");

/* A signal has one number each way. */
BUILD_ASSERT(I2CEXT0_SDA_OUT_IDX == I2CEXT0_SDA_IN_IDX &&
    I2CEXT0_SCL_OUT_IDX == I2CEXT0_SCL_IN_IDX &&
    I2CEXT1_SDA_OUT_IDX == I2CEXT1_SDA_IN_IDX &&
    I2CEXT1_SCL_OUT_IDX == I2CEXT1_SCL_IN_IDX, "a bus's signals");

/* A driver of Zephyr's for the same controller would move its pads. */
#define	IS_LEFT_ALONE(node, property, n)				\
	BUILD_ASSERT(DT_NODE_HAS_STATUS(				\
	    DT_PHANDLE_BY_IDX(node, property, n), reserved),		\
	    "a bus of programs is reserved in the devicetree");
DT_FOREACH_PROP_ELEM(DT_PATH(zephyr_user), buses, IS_LEFT_ALONE)

/* The pads of each bus, and its transfer. */
static struct {
	uint32_t	 data;
	uint32_t	 clock;
	uint8_t		*bytes;
	uint32_t	 wanted;
	int		 last;		/* the command before the stop */
} buses[ARRAY_SIZE(controllers)];

/* ---- the interrupts ------------------------------------------------------ */

static void
controller_handler(void *which)
{
	const uint32_t bus = (uint32_t)(uintptr_t)which;
	i2c_dev_t *const i2c = controllers[bus].i2c;
	smlm_zephyr_i2c_seen_t seen = { 0 };
	uint32_t told, arrived;

	i2c_ll_get_intr_mask(i2c, &told);
	i2c_ll_clear_intr_mask(i2c, told);
	seen.refused = (told & I2C_LL_INTR_NACK) != 0;
	seen.stopped = (told & I2C_LL_INTR_MST_COMPLETE) != 0;
	if (seen.stopped) {
		i2c_ll_get_rxfifo_cnt(i2c, &arrived);
		seen.whole = arrived == buses[bus].wanted &&
		    i2c_ll_master_is_cmd_done(i2c, buses[bus].last);
		if (seen.whole)
			i2c_ll_read_rxfifo(i2c, buses[bus].bytes, (uint8_t)arrived);
	}
	smlm_zephyr_i2c_event(bus, &seen);
}

/*
 * A controller's interrupt cannot be asked for by software.  The chip has some for one of
 * its cores to interrupt the other, or itself, and nobody else uses the third.
 */
static void
pend_handler(void *unused)
{
	const smlm_zephyr_i2c_seen_t nothing = { 0 };

	(void)unused;
	WRITE_PERI_REG(SYSTEM_CPU_INTR_FROM_CPU_2_REG, 0);
	for (uint32_t bus = 0; bus < ARRAY_SIZE(controllers); bus++)
		smlm_zephyr_i2c_event(bus, &nothing);
}

void
smlm_zephyr_i2c_pend(uint32_t bus)
{
	(void)bus;
	WRITE_PERI_REG(SYSTEM_CPU_INTR_FROM_CPU_2_REG, SYSTEM_CPU_INTR_FROM_CPU_2);
}

/*
 * The kernel's clock is of the lowest level, and so are these: neither of the handlers
 * that share the driver's state then interrupts another.
 */
BUILD_ASSERT(XCHAL_INT_LEVEL(XCHAL_TIMER_INTERRUPT(CONFIG_XTENSA_TIMER_ID)) == 1,
    "the buses and the kernel's clock have one level");

static void
connect(int source, void (*handler)(void *), uint32_t bus)
{
	if (esp_intr_alloc(source, ESP_INTR_FLAG_LEVEL1, handler,
	    (void *)(uintptr_t)bus, NULL) != 0)
		k_panic();
}

static int
buses_ready(void)
{
	smlm_zephyr_i2c_alarms_ready();
	connect(ETS_FROM_CPU_INTR2_SOURCE, pend_handler, 0);
	for (uint32_t bus = 0; bus < ARRAY_SIZE(controllers); bus++) {
		const uint32_t before = irq_lock();

		i2c_ll_enable_bus_clock(controllers[bus].port, true);
		i2c_ll_reset_register(controllers[bus].port);
		irq_unlock(before);
		connect(controllers[bus].source, controller_handler, bus);
	}
	return (0);
}

SYS_INIT(buses_ready, APPLICATION, 0);

/* ---- the lines ----------------------------------------------------------- */

/* A pad that pulls its line down or lets it go, and is read either way. */
static void
take(uint32_t pad)
{
	smlm_zephyr_pin_claim(pad, false, false);
	gpio_ll_set_level(&GPIO, pad, 1);
	gpio_ll_od_enable(&GPIO, pad);
	gpio_ll_set_output_signal_matrix_source(&GPIO, pad, SIG_GPIO_OUT_IDX, false);
	gpio_ll_output_enable(&GPIO, pad);
}

void
smlm_zephyr_i2c_claim(uint32_t bus, uint32_t data, uint32_t clock)
{
	buses[bus].data = data;
	buses[bus].clock = clock;
	take(data);
	take(clock);
	gpio_ll_set_input_signal_matrix_source(&GPIO, controllers[bus].data, data, false);
	gpio_ll_set_input_signal_matrix_source(&GPIO, controllers[bus].clock, clock, false);
}

bool
smlm_zephyr_i2c_data_high(uint32_t bus)
{
	return (gpio_ll_get_level(&GPIO, buses[bus].data) != 0);
}

bool
smlm_zephyr_i2c_clock_high(uint32_t bus)
{
	return (gpio_ll_get_level(&GPIO, buses[bus].clock) != 0);
}

void
smlm_zephyr_i2c_clock(uint32_t bus, bool high)
{
	gpio_ll_set_level(&GPIO, buses[bus].clock, high);
}

/* ---- a transfer ---------------------------------------------------------- */

static void
configure(i2c_dev_t *i2c, bool fast)
{
	i2c_hal_clk_config_t clock;

#ifdef SMLM_ZEPHYR_SEED_ONE_CLOCK
	/* Seeded fault: the slow clock whatever is asked for. */
	fast = false;
#endif
	i2c_ll_enable_controller_clock(i2c, true);
	i2c_ll_set_source_clk(i2c, I2C_CLK_SRC_XTAL);
	i2c_ll_set_mode(i2c, I2C_BUS_MODE_MASTER);
	i2c_ll_enable_pins_open_drain(i2c, true);
	/* The vendor's drivers have no other controller on a bus either. */
	i2c_ll_enable_arbitration(i2c, false);
	i2c_ll_master_rx_full_ack_level(i2c, 0);
	i2c_ll_set_data_mode(i2c, I2C_DATA_MODE_MSB_FIRST, I2C_DATA_MODE_MSB_FIRST);
	i2c_ll_master_cal_bus_clk(CRYSTAL_HZ, fast ? FAST_HZ : SLOW_HZ, &clock);
	i2c_ll_master_set_bus_timing(i2c, &clock);
	i2c_ll_master_set_filter(i2c, FILTERED);
#ifndef SMLM_ESP32S3_SEED_OWN_BOUND
	i2c_ll_set_tout(i2c, OWN_BOUND);
	i2c->scl_st_time_out.scl_st_to_i2c = OWN_BOUND;
	i2c->scl_main_st_time_out.scl_main_st_to_i2c = OWN_BOUND;
#endif
	i2c_ll_update(i2c);
}

/*
 * The commands of a transfer, of at most seven of the chip's eight, and the number of the
 * one before the stop.  The last byte read is refused, which tells the part to send none.
 */
static int
write_commands(i2c_dev_t *i2c, uint32_t count, uint32_t wanted)
{
	const i2c_ll_hw_cmd_t start = { .op_code = I2C_LL_CMD_RESTART };
	const i2c_ll_hw_cmd_t stop = { .op_code = I2C_LL_CMD_STOP };
	int next = 0;

	if (count > 0) {
		i2c_ll_master_write_cmd_reg(i2c, start, next++);
		i2c_ll_master_write_cmd_reg(i2c, (i2c_ll_hw_cmd_t){
		    .op_code = I2C_LL_CMD_WRITE, .ack_en = 1, .byte_num = 1 + count },
		    next++);
	}
	if (wanted > 0) {
		i2c_ll_master_write_cmd_reg(i2c, start, next++);
		i2c_ll_master_write_cmd_reg(i2c, (i2c_ll_hw_cmd_t){
		    .op_code = I2C_LL_CMD_WRITE, .ack_en = 1, .byte_num = 1 }, next++);
	}
	if (wanted > 1)
		i2c_ll_master_write_cmd_reg(i2c, (i2c_ll_hw_cmd_t){
		    .op_code = I2C_LL_CMD_READ, .byte_num = wanted - 1 }, next++);
	if (wanted > 0)
		i2c_ll_master_write_cmd_reg(i2c, (i2c_ll_hw_cmd_t){
		    .op_code = I2C_LL_CMD_READ, .ack_val = 1, .byte_num = 1 }, next++);
	i2c_ll_master_write_cmd_reg(i2c, stop, next);
	return (next - 1);
}

void
smlm_zephyr_i2c_begin(uint32_t bus, bool fast, uint32_t address, uint8_t *bytes,
    uint32_t count, uint32_t wanted)
{
	const controller_t *const c = &controllers[bus];
	const uint8_t to_write = (uint8_t)(address << 1);
	const uint8_t to_read = (uint8_t)(to_write | 1);
	const uint32_t before = irq_lock();

	i2c_ll_reset_register(c->port);
	irq_unlock(before);
	configure(c->i2c, fast);
	buses[bus].bytes = bytes;
	buses[bus].wanted = wanted;
	buses[bus].last = write_commands(c->i2c, count, wanted);
	if (count > 0) {
		i2c_ll_write_txfifo(c->i2c, &to_write, 1);
		i2c_ll_write_txfifo(c->i2c, bytes, (uint8_t)count);
	}
	if (wanted > 0)
		i2c_ll_write_txfifo(c->i2c, &to_read, 1);
	gpio_ll_set_output_signal_matrix_source(&GPIO, buses[bus].data, c->data, false);
	gpio_ll_set_output_signal_matrix_source(&GPIO, buses[bus].clock, c->clock, false);
	i2c_ll_update(c->i2c);
	/* The levels that it finds on its lines when it starts can look like a stop. */
	i2c_ll_clear_intr_mask(c->i2c, UINT32_MAX);
	i2c_ll_enable_intr_mask(c->i2c, I2C_LL_INTR_NACK | I2C_LL_INTR_MST_COMPLETE);
	i2c_ll_start_trans(c->i2c);
}

/* Behind a refusal the controller stops by itself, and otherwise it cannot be asked. */
void
smlm_zephyr_i2c_stop(uint32_t bus)
{
	(void)bus;
}

void
smlm_zephyr_i2c_end(uint32_t bus)
{
	i2c_dev_t *const i2c = controllers[bus].i2c;

	gpio_ll_set_output_signal_matrix_source(&GPIO, buses[bus].clock, SIG_GPIO_OUT_IDX,
	    false);
	gpio_ll_set_output_signal_matrix_source(&GPIO, buses[bus].data, SIG_GPIO_OUT_IDX,
	    false);
	i2c_ll_disable_intr_mask(i2c, UINT32_MAX);
}
