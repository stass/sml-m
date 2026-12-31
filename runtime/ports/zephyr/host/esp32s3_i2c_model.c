/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The model of i2c_model.h over the ESP32-S3's controllers.  What a transfer is on the
 * wire is read from the commands that the glue gave, each held to what the chip needs of
 * it.
 */

#include <stdlib.h>
#include <string.h>

#include "fake_esp32s3_i2c.h"
#include "i2c_model.h"
#include "smlm_zephyr.h"

/*
 * A pad as it was configured, with the signal that it has out.  One with a line of a bus
 * is known by the input signal that was taken from it.
 */
typedef struct pad {
	bool		read, open_drain, driven, high;
	uint32_t	signal;
	uint32_t	line;		/* its input signal, or 0 */
} pad_t;

/* The third of the interrupts' lines is the one that software asks for. */
enum { PENDED = 2 };

/* What the bus's driver gives a transfer at most, its turn and then a stop, in us. */
enum { DRIVERS_BOUND_US = 51000, CRYSTAL_MHZ = 40, LONGEST_POWER = 22 };

i2c_dev_t fake_i2c_controllers[FAKE_BUSES];
gpio_dev_t GPIO;

static pad_t pads[FAKE_PADS];
static struct {
	void	(*handler)(void *);
	void	*arg;
} handlers[FAKE_LINES];
static bool clocked[FAKE_BUSES];	/* the controller's registers have a clock */
static uint32_t clocks[FAKE_BUSES];	/* in hertz, of the last transfer */
static bool pended;
static uint32_t refusals;

static void
expect(bool condition, const char *what)
{
	i2c_model_expect(condition, what);
}

void
i2c_controllers_reset(void)
{
	memset(fake_i2c_controllers, 0, sizeof(fake_i2c_controllers));
	memset(pads, 0, sizeof(pads));
	pended = false;
}

bool
i2c_controllers_ask(uint32_t line)
{
	if (line == PENDED)
		return (pended);
	return ((fake_i2c_controllers[line].told & fake_i2c_controllers[line].enabled) != 0);
}

/* ---- the wire ---- */

/* The command that a transfer is at next, which is of one kind. */
static const i2c_ll_hw_cmd_t *
take_command(const i2c_dev_t *i2c, uint32_t *at, uint32_t kind, const char *what)
{
	const i2c_ll_hw_cmd_t *const command = &i2c->commands[*at];

	expect(*at < i2c->command_count && command->op_code == kind, what);
	(*at)++;
	return (command);
}

/* An address on the wire behind a start, with count bytes behind it. */
static void
take_written(const i2c_dev_t *i2c, uint32_t *at, uint32_t *sent, smlm_i2c_wire_t *wire,
    bool *reads)
{
	const i2c_ll_hw_cmd_t *command;

	(void)take_command(i2c, at, I2C_LL_CMD_RESTART, "a start");
	command = take_command(i2c, at, I2C_LL_CMD_WRITE, "an address behind a start");
	expect(command->ack_en == 1 && command->ack_exp == 0,
	    "an acknowledgment is looked for");
	expect(command->byte_num > 0 && *sent + command->byte_num <= i2c->sent_count,
	    "what is sent is in the memory");
	wire->address = i2c->sent[*sent] >> 1;
	*reads = (i2c->sent[*sent] & 1) != 0;
	if (*reads) {
		expect(command->byte_num == 1, "nothing is sent behind a read's address");
	} else {
		wire->count = command->byte_num - 1;
		memcpy(wire->bytes, i2c->sent + *sent + 1, wire->count);
	}
	*sent += command->byte_num;
}

static smlm_i2c_wire_t
wire_of(const i2c_dev_t *i2c)
{
	smlm_i2c_wire_t wire = { 0 };
	const i2c_ll_hw_cmd_t *read;
	uint32_t at = 0, sent = 0, written_to;
	bool reads;

	take_written(i2c, &at, &sent, &wire, &reads);
	if (!reads && i2c->commands[at].op_code != I2C_LL_CMD_STOP) {
		written_to = wire.address;
		take_written(i2c, &at, &sent, &wire, &reads);
		expect(reads && wire.address == written_to, "a read of the same part");
	}
	while (reads && i2c->commands[at].op_code == I2C_LL_CMD_READ) {
		read = take_command(i2c, &at, I2C_LL_CMD_READ, "a read");
		wire.wanted += read->byte_num;
		expect((i2c->commands[at].op_code == I2C_LL_CMD_READ) == (read->ack_val == 0),
		    "every byte read is acknowledged but the last");
	}
	expect(!reads || wire.wanted > 0, "a read of some bytes");
	expect(wire.wanted <= I2C_LL_FIFO_LEN, "what is read has room in the memory");
	(void)take_command(i2c, &at, I2C_LL_CMD_STOP, "a stop behind the last byte");
	expect(at == i2c->command_count && sent == i2c->sent_count, "nothing is left over");
	return (wire);
}

bool
i2c_model_at_work(uint32_t bus, smlm_i2c_wire_t *seen)
{
	if (!fake_i2c_controllers[bus].started || !i2c_model_is_on(bus))
		return (false);
	*seen = wire_of(&fake_i2c_controllers[bus]);
	return (true);
}

static uint32_t
signal_of(uint32_t bus, bool clock)
{
	return (I2CEXT0_SCL_OUT_IDX + 2 * bus + (clock ? 0 : 1));
}

/* The pads that have the bus's two signals out. */
static uint32_t
pads_of(uint32_t bus)
{
	uint32_t count = 0;

	for (uint32_t i = 0; i < FAKE_PADS; i++) {
		if (pads[i].signal != signal_of(bus, false) &&
		    pads[i].signal != signal_of(bus, true))
			continue;
		expect(pads[i].line == pads[i].signal, "a line has one pad");
		expect(pads[i].read && pads[i].open_drain && pads[i].driven && pads[i].high,
		    "a pad that is read, and pulls low alone");
		count++;
	}
	return (count);
}

bool
i2c_model_is_on(uint32_t bus)
{
	return (pads_of(bus) == 2);
}

uint32_t
i2c_model_clock(uint32_t bus)
{
	return (clocks[bus]);
}

static void
tell(uint32_t bus, uint32_t what)
{
	fake_i2c_controllers[bus].told |= what;
	i2c_model_serve();
}

/* So many of the commands are over, and the first arrived of the reply are there. */
static void
get(i2c_dev_t *i2c, const uint8_t *reply, uint32_t arrived)
{
	memcpy(i2c->got, reply, arrived);
	i2c->got_count = arrived;
}

void
i2c_model_whole(uint32_t bus, const uint8_t *reply)
{
	i2c_dev_t *const i2c = &fake_i2c_controllers[bus];
	smlm_i2c_wire_t wire;

	expect(i2c_model_at_work(bus, &wire), "a transfer that has begun");
	get(i2c, reply, wire.wanted);
	i2c->done = i2c->command_count;
	i2c->started = false;
	tell(bus, I2C_LL_INTR_MST_COMPLETE);
}

/*
 * A refusal has its stop from the controller, which the handler finds beside it or later.
 * Any other failure is a stop before the last command.
 */
void
i2c_model_break(uint32_t bus, smlm_i2c_end_t how, const uint8_t *reply,
    uint32_t arrived)
{
	i2c_dev_t *const i2c = &fake_i2c_controllers[bus];
	const bool refused = how == I2C_NO_PART || how == I2C_REFUSES;

	expect(i2c->started, "a transfer that has begun");
	get(i2c, reply, arrived);
	if (refused && refusals++ % 2 == 0)
		tell(bus, I2C_LL_INTR_NACK);
	i2c->started = false;
	tell(bus, refused ? I2C_LL_INTR_NACK | I2C_LL_INTR_MST_COMPLETE :
	    I2C_LL_INTR_MST_COMPLETE);
}

void
i2c_model_stop(uint32_t bus, const uint8_t *reply, uint32_t arrived)
{
	i2c_dev_t *const i2c = &fake_i2c_controllers[bus];

	expect(i2c->started, "a transfer that has begun");
	get(i2c, reply, arrived);
	i2c->started = false;
	tell(bus, I2C_LL_INTR_MST_COMPLETE);
}

void
i2c_model_refuse(uint32_t bus)
{
	expect(fake_i2c_controllers[bus].started, "a transfer that has begun");
	tell(bus, I2C_LL_INTR_NACK);
}

void
i2c_model_stray(uint32_t bus)
{
	fake_lines[bus].pending = true;
	i2c_model_serve();
}

/* ---- the interrupts ---- */

static void
handle(uint32_t line)
{
	handlers[line].handler(handlers[line].arg);
}

[[noreturn]] void
k_panic(void)
{
	i2c_model_expect(false, "an interrupt is there for each");
	abort();
}

int
esp_intr_alloc(int source, int flags, void (*handler)(void *), void *arg, void *handle_to)
{
	const uint32_t line = source == ETS_FROM_CPU_INTR2_SOURCE ? PENDED :
	    (uint32_t)(source - FAKE_SOURCE);

	expect(flags == ESP_INTR_FLAG_LEVEL1 && handle_to == NULL,
	    "an interrupt of the clock's level, for good");
	handlers[line].handler = handler;
	handlers[line].arg = arg;
	fake_lines[line].serve = handle;
	fake_lines[line].on = true;
	return (0);
}

void
WRITE_PERI_REG(uint32_t address, uint32_t value)
{
	expect(address == SYSTEM_CPU_INTR_FROM_CPU_2_REG, "the third of the cores' own");
	pended = value != 0;
	i2c_model_serve();
}

/* ---- the controller ---- */

void
i2c_ll_enable_bus_clock(int port, bool enable)
{
	clocked[port] = enable;
}

/* Whatever it was at is over, with no event. */
void
i2c_ll_reset_register(int port)
{
	expect(clocked[port], "a controller with a clock is reset");
	expect(pads_of((uint32_t)port) == 0, "it is reset off its pads");
	fake_i2c_controllers[port] = (i2c_dev_t){ 0 };
}

void
i2c_ll_enable_controller_clock(i2c_dev_t *i2c, bool enable)
{
	i2c->active = enable;
}

void
i2c_ll_set_source_clk(i2c_dev_t *i2c, i2c_clock_source_t source)
{
	i2c->crystal = source == I2C_CLK_SRC_XTAL;
}

void
i2c_ll_set_mode(i2c_dev_t *i2c, i2c_bus_mode_t mode)
{
	i2c->master = mode == I2C_BUS_MODE_MASTER;
	i2c->updated = false;
}

void
i2c_ll_enable_pins_open_drain(i2c_dev_t *i2c, bool enable)
{
	i2c->open_drain = enable;
	i2c->updated = false;
}

void
i2c_ll_enable_arbitration(i2c_dev_t *i2c, bool enable)
{
	i2c->alone = !enable;
	i2c->updated = false;
}

void
i2c_ll_master_rx_full_ack_level(i2c_dev_t *i2c, int level)
{
	expect(level == 0, "a byte that fills the memory is acknowledged");
	i2c->updated = false;
}

void
i2c_ll_set_data_mode(i2c_dev_t *i2c, i2c_trans_mode_t out, i2c_trans_mode_t in)
{
	expect(out == I2C_DATA_MODE_MSB_FIRST && in == I2C_DATA_MODE_MSB_FIRST,
	    "the bus's order of bits");
	i2c->updated = false;
}

/* The vendor's arithmetic has the clock low for half of its period. */
void
i2c_ll_master_cal_bus_clk(uint32_t source, uint32_t hz, i2c_hal_clk_config_t *timing)
{
	enum { FAST_LOW_NS = 1300, SLOW_LOW_NS = 4700 };

	expect(500000000 / hz >= (hz > 100000 ? FAST_LOW_NS : SLOW_LOW_NS),
	    "the clock is low for as long as a part may ask");
	*timing = (i2c_hal_clk_config_t){ .source = source, .hz = hz };
}

/* It sets a bound of its own for the clock line, of some ten of the bus's periods. */
void
i2c_ll_master_set_bus_timing(i2c_dev_t *i2c, i2c_hal_clk_config_t *timing)
{
	enum { TEN_PERIODS = 12 };

	i2c->timing = *timing;
	i2c->time_out = TEN_PERIODS;
	i2c->updated = false;
}

void
i2c_ll_master_set_filter(i2c_dev_t *i2c, uint8_t periods)
{
	i2c->filter = periods;
	i2c->updated = false;
}

void
i2c_ll_set_tout(i2c_dev_t *i2c, int power)
{
	i2c->time_out = (uint32_t)power;
	i2c->updated = false;
}

/* It starts by its settings, and takes the first levels of its lines for a stop. */
void
i2c_ll_update(i2c_dev_t *i2c)
{
	i2c->updated = true;
	i2c->told |= I2C_LL_INTR_MST_COMPLETE;
}

void
i2c_ll_master_write_cmd_reg(i2c_dev_t *i2c, i2c_ll_hw_cmd_t command, int at)
{
	expect(at < FAKE_COMMANDS && (uint32_t)at == i2c->command_count,
	    "the commands follow one another");
	i2c->commands[i2c->command_count++] = command;
}

bool
i2c_ll_master_is_cmd_done(i2c_dev_t *i2c, int at)
{
	expect((uint32_t)at + 2 == i2c->command_count, "the command before the stop");
	return ((uint32_t)at < i2c->done);
}

void
i2c_ll_write_txfifo(i2c_dev_t *i2c, const uint8_t *bytes, uint8_t count)
{
	expect(i2c->sent_count + count <= I2C_LL_FIFO_LEN, "the memory has room");
	memcpy(i2c->sent + i2c->sent_count, bytes, count);
	i2c->sent_count += count;
}

void
i2c_ll_read_rxfifo(i2c_dev_t *i2c, uint8_t *bytes, uint8_t count)
{
	expect(i2c->got_taken + count <= i2c->got_count, "what is read has arrived");
	memcpy(bytes, i2c->got + i2c->got_taken, count);
	i2c->got_taken += count;
}

void
i2c_ll_get_rxfifo_cnt(i2c_dev_t *i2c, uint32_t *count)
{
	*count = i2c->got_count - i2c->got_taken;
}

void
i2c_ll_get_intr_mask(i2c_dev_t *i2c, uint32_t *told)
{
	*told = i2c->told & i2c->enabled;
}

void
i2c_ll_clear_intr_mask(i2c_dev_t *i2c, uint32_t mask)
{
	i2c->told &= ~mask;
}

void
i2c_ll_enable_intr_mask(i2c_dev_t *i2c, uint32_t mask)
{
	i2c->enabled |= mask;
}

void
i2c_ll_disable_intr_mask(i2c_dev_t *i2c, uint32_t mask)
{
	i2c->enabled &= ~mask;
}

/* It gives up later than the driver, and at all. */
static bool
is_a_bound(uint32_t power)
{
	return (power <= LONGEST_POWER && (1u << power) / CRYSTAL_MHZ > DRIVERS_BOUND_US);
}

void
i2c_ll_start_trans(i2c_dev_t *i2c)
{
	const uint32_t bus = (uint32_t)(i2c - fake_i2c_controllers);

	expect(!i2c->started, "one transfer at a time");
	expect(i2c->active && i2c->crystal && i2c->timing.source == 40000000,
	    "its clock is the crystal's");
	expect(i2c->master && i2c->open_drain && i2c->alone && i2c->filter > 0,
	    "it has the bus as the vendor's drivers do");
	expect(is_a_bound(i2c->time_out) &&
	    is_a_bound(i2c->scl_st_time_out.scl_st_to_i2c) &&
	    is_a_bound(i2c->scl_main_st_time_out.scl_main_st_to_i2c),
	    "it gives a part up after the driver");
	expect(i2c->updated, "its settings are carried over to it");
	expect(i2c->enabled == (I2C_LL_INTR_NACK | I2C_LL_INTR_MST_COMPLETE),
	    "its interrupts are on");
	expect(i2c->told == 0, "it tells of nothing from before the transfer");
	expect(i2c_model_is_on(bus), "it has its pads");
	i2c->started = true;
	(void)wire_of(i2c);
	clocks[bus] = i2c->timing.hz;
	wires[bus].begins++;
}

/* ---- the pads ---- */

static uint32_t
bus_of(const pad_t *pad)
{
	expect(pad->line >= I2CEXT0_SCL_IN_IDX, "a pad of a bus");
	return ((pad->line - I2CEXT0_SCL_IN_IDX) / 2);
}

static bool
is_clock(const pad_t *pad)
{
	return (pad->line % 2 == I2CEXT0_SCL_IN_IDX % 2);
}

void
smlm_zephyr_pin_claim(uint32_t pad, bool up, bool down)
{
	expect(!up && !down, "the board has the resistors");
	pads[pad] = (pad_t){ .read = true, .signal = SIG_GPIO_OUT_IDX,
	    .line = pads[pad].line };
}

void
gpio_ll_set_level(gpio_dev_t *gpio, uint32_t pad, uint32_t level)
{
	const bool moves = pads[pad].driven && pads[pad].high != (level != 0);

	(void)gpio;
	pads[pad].high = level != 0;
	if (moves && is_clock(&pads[pad]))
		i2c_model_clock_moved(bus_of(&pads[pad]), level != 0);
}

int
gpio_ll_get_level(gpio_dev_t *gpio, uint32_t pad)
{
	const pad_t *const p = &pads[pad];
	const wires_t *const w = &wires[bus_of(p)];

	(void)gpio;
	expect(p->read, "a pad that is read");
	if (p->driven && !p->high)
		return (0);
	return (is_clock(p) ? !w->clock_held : w->data_held == 0);
}

void
gpio_ll_od_enable(gpio_dev_t *gpio, uint32_t pad)
{
	(void)gpio;
	pads[pad].open_drain = true;
}

void
gpio_ll_output_enable(gpio_dev_t *gpio, uint32_t pad)
{
	(void)gpio;
	expect(pads[pad].open_drain && pads[pad].high && pads[pad].signal == SIG_GPIO_OUT_IDX,
	    "a pad is let go before it is an output");
	pads[pad].driven = true;
}

void
gpio_ll_set_output_signal_matrix_source(gpio_dev_t *gpio, uint32_t pad, uint32_t signal,
    bool inverted)
{
	(void)gpio;
	expect(!inverted, "a line as it is");
	pads[pad].signal = signal;
}

void
gpio_ll_set_input_signal_matrix_source(gpio_dev_t *gpio, uint32_t signal, uint32_t pad,
    bool inverted)
{
	(void)gpio;
	expect(!inverted, "a line as it is");
	pads[pad].line = signal;
}
