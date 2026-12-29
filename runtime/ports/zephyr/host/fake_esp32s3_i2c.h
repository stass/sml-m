/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of the ESP32-S3's I2C controllers, of its pads and of its interrupts as the
 * port's glue calls, for its test on a host.  The names are those of the vendor's
 * functions, so that the glue is compiled unchanged; nothing here is the vendor's code.
 */

#ifndef SMLM_FAKE_ESP32S3_I2C_H
#define	SMLM_FAKE_ESP32S3_I2C_H

#include "fake_i2c.h"

/* ---- the devicetree and the interrupts ---- */

enum { FAKE_SOURCE = 42, ETS_FROM_CPU_INTR2_SOURCE = 81 };

#define	i2c1					1
#define	DT_NODELABEL(label)			label
#define	DT_REG_ADDR(n)				(n)
#define	DT_IRQN(n)				(FAKE_SOURCE + (n))

#define	CONFIG_XTENSA_TIMER_ID			0
#define	XCHAL_TIMER_INTERRUPT(timer)		6
#define	XCHAL_INT_LEVEL(number)			1

enum { ESP_INTR_FLAG_LEVEL1 = 2 };

int	esp_intr_alloc(int source, int flags, void (*handler)(void *), void *arg,
	    void *handle);

enum { SYSTEM_CPU_INTR_FROM_CPU_2_REG = 0x38, SYSTEM_CPU_INTR_FROM_CPU_2 = 1 };

void	WRITE_PERI_REG(uint32_t address, uint32_t value);

/* ---- the controllers ---- */

enum {
	I2C_LL_FIFO_LEN = 32,
	FAKE_COMMANDS = 8,
	I2C_LL_CMD_WRITE = 1, I2C_LL_CMD_STOP = 2, I2C_LL_CMD_READ = 3,
	I2C_LL_CMD_RESTART = 6,
	I2C_LL_INTR_MST_COMPLETE = 1 << 7,
	I2C_LL_INTR_NACK = 1 << 10,
};
typedef enum { I2C_CLK_SRC_NONE, I2C_CLK_SRC_XTAL } i2c_clock_source_t;
typedef enum { I2C_BUS_MODE_SLAVE, I2C_BUS_MODE_MASTER } i2c_bus_mode_t;
typedef enum { I2C_DATA_MODE_MSB_FIRST, I2C_DATA_MODE_LSB_FIRST } i2c_trans_mode_t;

typedef struct i2c_ll_hw_cmd {
	uint32_t	op_code, ack_en, ack_exp, ack_val, byte_num;
} i2c_ll_hw_cmd_t;

typedef struct i2c_hal_clk_config {
	uint32_t	source, hz;
} i2c_hal_clk_config_t;

/* What the glue wrote since the last reset, and where the transfer is. */
typedef struct i2c_dev {
	i2c_hal_clk_config_t	timing;
	i2c_ll_hw_cmd_t		commands[FAKE_COMMANDS];
	uint32_t		command_count;
	uint32_t		done;		/* of the commands */
	uint8_t			sent[I2C_LL_FIFO_LEN];
	uint32_t		sent_count;
	uint8_t			got[I2C_LL_FIFO_LEN];
	uint32_t		got_count, got_taken;
	uint32_t		told, enabled;	/* interrupts */
	uint32_t		filter;
	uint32_t		time_out;
	struct { uint32_t scl_st_to_i2c; } scl_st_time_out;
	struct { uint32_t scl_main_st_to_i2c; } scl_main_st_time_out;
	bool			active, crystal, master, open_drain;
	bool			alone;		/* no other controller is looked for */
	bool			updated;	/* behind the last setting */
	bool			started;
} i2c_dev_t;

extern i2c_dev_t	fake_i2c_controllers[FAKE_BUSES];
#define	I2C0	(fake_i2c_controllers[0])
#define	I2C1	(fake_i2c_controllers[1])

void	i2c_ll_enable_bus_clock(int port, bool enable);
void	i2c_ll_reset_register(int port);
void	i2c_ll_enable_controller_clock(i2c_dev_t *i2c, bool enable);
void	i2c_ll_set_source_clk(i2c_dev_t *i2c, i2c_clock_source_t source);
void	i2c_ll_set_mode(i2c_dev_t *i2c, i2c_bus_mode_t mode);
void	i2c_ll_enable_pins_open_drain(i2c_dev_t *i2c, bool enable);
void	i2c_ll_enable_arbitration(i2c_dev_t *i2c, bool enable);
void	i2c_ll_master_rx_full_ack_level(i2c_dev_t *i2c, int level);
void	i2c_ll_set_data_mode(i2c_dev_t *i2c, i2c_trans_mode_t out, i2c_trans_mode_t in);
void	i2c_ll_master_cal_bus_clk(uint32_t source, uint32_t hz,
	    i2c_hal_clk_config_t *timing);
void	i2c_ll_master_set_bus_timing(i2c_dev_t *i2c, i2c_hal_clk_config_t *timing);
void	i2c_ll_master_set_filter(i2c_dev_t *i2c, uint8_t periods);
void	i2c_ll_set_tout(i2c_dev_t *i2c, int power);
void	i2c_ll_update(i2c_dev_t *i2c);
void	i2c_ll_master_write_cmd_reg(i2c_dev_t *i2c, i2c_ll_hw_cmd_t command, int at);
bool	i2c_ll_master_is_cmd_done(i2c_dev_t *i2c, int at);
void	i2c_ll_write_txfifo(i2c_dev_t *i2c, const uint8_t *bytes, uint8_t count);
void	i2c_ll_read_rxfifo(i2c_dev_t *i2c, uint8_t *bytes, uint8_t count);
void	i2c_ll_get_rxfifo_cnt(i2c_dev_t *i2c, uint32_t *count);
void	i2c_ll_get_intr_mask(i2c_dev_t *i2c, uint32_t *told);
void	i2c_ll_clear_intr_mask(i2c_dev_t *i2c, uint32_t mask);
void	i2c_ll_enable_intr_mask(i2c_dev_t *i2c, uint32_t mask);
void	i2c_ll_disable_intr_mask(i2c_dev_t *i2c, uint32_t mask);
void	i2c_ll_start_trans(i2c_dev_t *i2c);

/* ---- the pads ---- */

enum { FAKE_PADS = 49, SIG_GPIO_OUT_IDX = 256 };
enum {
	I2CEXT0_SCL_IN_IDX = 89, I2CEXT0_SCL_OUT_IDX = 89,
	I2CEXT0_SDA_IN_IDX = 90, I2CEXT0_SDA_OUT_IDX = 90,
	I2CEXT1_SCL_IN_IDX = 91, I2CEXT1_SCL_OUT_IDX = 91,
	I2CEXT1_SDA_IN_IDX = 92, I2CEXT1_SDA_OUT_IDX = 92,
};

typedef struct gpio_dev {
	int	unused;
} gpio_dev_t;

extern gpio_dev_t	GPIO;

void	gpio_ll_set_level(gpio_dev_t *gpio, uint32_t pad, uint32_t level);
int	gpio_ll_get_level(gpio_dev_t *gpio, uint32_t pad);
void	gpio_ll_od_enable(gpio_dev_t *gpio, uint32_t pad);
void	gpio_ll_output_enable(gpio_dev_t *gpio, uint32_t pad);
void	gpio_ll_set_output_signal_matrix_source(gpio_dev_t *gpio, uint32_t pad,
	    uint32_t signal, bool inverted);
void	gpio_ll_set_input_signal_matrix_source(gpio_dev_t *gpio, uint32_t signal,
	    uint32_t pad, bool inverted);

#endif /* !SMLM_FAKE_ESP32S3_I2C_H */
