/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of the ESP32-S3's I2S unit, of a channel of its DMA controller, of its pads and of
 * the kernel as the port's glue of a speaker calls, for its test on a host (i2s_model.h).
 * The names are those of the vendor's functions and Zephyr's, so that the glue is compiled
 * unchanged; nothing here is their code.
 */

#ifndef SMLM_FAKE_ESP32S3_I2S_H
#define	SMLM_FAKE_ESP32S3_I2S_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- the devicetree, the kernel and the interrupts ---- */

enum { FAKE_NODE_i2s0 = 5, FAKE_NODE_dma = 3, FAKE_SOURCE_OUT_1 = 74 };
#define	DT_PATH(name)			0
#define	DT_PHANDLE(node, property)	FAKE_NODE_i2s0
#define	DT_NODELABEL(label)		FAKE_NODE_##label
#define	DT_REG_ADDR(node)		(node)
#define	DT_IRQ_BY_IDX(node, index, cell)			\
	((index) == 3 ? FAKE_SOURCE_OUT_1 : 0)
#define	DT_NODE_HAS_STATUS(node, status)	1
#define	BUILD_ASSERT(condition, text)	static_assert(condition, text)
#define	SYS_INIT(function, level, priority)			\
	int	fake_i2s_init(void) { return (function()); }	\
	static_assert((priority) == 1, "behind the glue that starts the DMA's controller")
int		fake_i2s_init(void);

enum { ESP_INTR_FLAG_LEVEL1 = 2 };
int		esp_intr_alloc(int source, int flags, void (*handler)(void *), void *arg,
		    void *handle);

[[noreturn]] void	k_panic(void);
uint32_t	irq_lock(void);
void		irq_unlock(uint32_t before);

/* ---- the I2S unit, as the glue has set it ---- */

enum { I2S_CLK_SRC_PLL_160M = 160, I2S_PCM_DISABLE = 0 };

typedef struct hal_utils_clk_div {
	uint32_t	integer, denominator, numerator;
} hal_utils_clk_div_t;

typedef struct i2s_dev {
	struct {
		uint32_t	tx_stop_en : 1;
	}			tx_conf;
	hal_utils_clk_div_t	divisor;
	int			source;
	uint32_t		clocks_a_bit, sample_bits, channel_bits, half_bits, word_bits;
	uint32_t		channels, mask;
	bool			bus_clock, core_clock, clock;
	bool			slave, standard, mono, skips, big_endian, left, shifted;
	bool			word_rests_high, lsb_first, packed;
	bool			clean, clean_queue, started;
} i2s_dev_t;
extern i2s_dev_t	I2S0;

void	i2s_ll_enable_bus_clock(int id, bool enable);
void	i2s_ll_reset_register(int id);
void	i2s_ll_enable_core_clock(i2s_dev_t *unit, bool enable);
void	i2s_ll_tx_enable_clock(i2s_dev_t *unit);
void	i2s_ll_tx_clk_set_src(i2s_dev_t *unit, int source);
void	i2s_ll_tx_set_mclk(i2s_dev_t *unit, const hal_utils_clk_div_t *divisor);
void	i2s_ll_tx_set_bck_div_num(i2s_dev_t *unit, uint32_t divisor);
void	i2s_ll_tx_set_slave_mod(i2s_dev_t *unit, bool slave);
void	i2s_ll_tx_enable_std(i2s_dev_t *unit);
void	i2s_ll_tx_set_sample_bit(i2s_dev_t *unit, uint8_t channel, int sample);
void	i2s_ll_tx_set_half_sample_bit(i2s_dev_t *unit, int bits);
void	i2s_ll_tx_set_ws_width(i2s_dev_t *unit, int bits);
void	i2s_ll_tx_set_ws_idle_pol(i2s_dev_t *unit, bool high);
void	i2s_ll_tx_enable_msb_shift(i2s_dev_t *unit, bool enable);
void	i2s_ll_tx_enable_left_align(i2s_dev_t *unit, bool enable);
void	i2s_ll_tx_enable_big_endian(i2s_dev_t *unit, bool enable);
void	i2s_ll_tx_set_bit_order(i2s_dev_t *unit, bool lsb_first);
void	i2s_ll_tx_set_pcm_type(i2s_dev_t *unit, int type);
void	i2s_ll_tx_enable_mono_mode(i2s_dev_t *unit, bool enable);
void	i2s_ll_tx_set_chan_num(i2s_dev_t *unit, int count);
void	i2s_ll_tx_set_active_chan_mask(i2s_dev_t *unit, uint32_t mask);
void	i2s_ll_tx_set_skip_mask(i2s_dev_t *unit, bool enable);
void	i2s_ll_tx_reset(i2s_dev_t *unit);
void	i2s_ll_tx_reset_fifo(i2s_dev_t *unit);
void	i2s_ll_tx_start(i2s_dev_t *unit);
void	i2s_ll_tx_stop(i2s_dev_t *unit);

/* ---- the channel of the DMA ---- */

enum { SOC_GDMA_TRIG_PERIPH_I2S0 = 3, GDMA_LL_EVENT_TX_DESC_ERROR = 1 << 2,
	GDMA_LL_EVENT_TX_EOF = 1 << 1, DMA_DESCRIPTOR_BUFFER_OWNER_CPU = 0,
	DMA_DESCRIPTOR_BUFFER_OWNER_DMA = 1 };

typedef struct dma_descriptor {
	struct {
		uint32_t	size : 12, length : 12, : 4, err_eof : 1, : 1, suc_eof : 1,
				owner : 1;
	}			 dw0;
	void			*buffer;
	struct dma_descriptor	*next;
} dma_descriptor_t;

typedef struct gdma_dev {
	uint32_t	told, enabled;		/* interrupts */
	uint32_t	address, ended;		/* of descriptors */
	int		peripheral;
	bool		checks_owner, writes_back, eof_as_popped;
} gdma_dev_t;
extern gdma_dev_t	GDMA;

void	gdma_ll_tx_reset_channel(gdma_dev_t *gdma, uint32_t channel);
void	gdma_ll_tx_connect_to_periph(gdma_dev_t *gdma, uint32_t channel, int peripheral);
void	gdma_ll_tx_enable_owner_check(gdma_dev_t *gdma, uint32_t channel, bool enable);
void	gdma_ll_tx_enable_auto_write_back(gdma_dev_t *gdma, uint32_t channel, bool enable);
void	gdma_ll_tx_set_eof_mode(gdma_dev_t *gdma, uint32_t channel, uint32_t mode);
void	gdma_ll_tx_enable_interrupt(gdma_dev_t *gdma, uint32_t channel, uint32_t mask,
	    bool enable);
uint32_t	gdma_ll_tx_get_interrupt_status(gdma_dev_t *gdma, uint32_t channel,
		    bool raw);
void	gdma_ll_tx_clear_interrupt_status(gdma_dev_t *gdma, uint32_t channel,
	    uint32_t mask);
uint32_t	gdma_ll_tx_get_eof_desc_addr(gdma_dev_t *gdma, uint32_t channel);
void	gdma_ll_tx_set_desc_addr(gdma_dev_t *gdma, uint32_t channel, uint32_t address);
void	gdma_ll_tx_start(gdma_dev_t *gdma, uint32_t channel);

/* ---- the pads ---- */

enum { FAKE_PADS = 49, SIG_GPIO_OUT_IDX = 256, I2S0O_BCK_OUT_IDX = 22, I2S0O_WS_OUT_IDX = 24,
	I2S0O_SD_OUT_IDX = 25 };

typedef struct gpio_dev {
	int	unused;
} gpio_dev_t;
extern gpio_dev_t	GPIO;

void	gpio_ll_set_output_enable_ctrl(gpio_dev_t *gpio, uint8_t pad, bool by_peripheral,
	    bool inverted);
void	gpio_ll_set_output_signal_matrix_source(gpio_dev_t *gpio, uint32_t pad,
	    uint32_t signal, bool inverted);

#endif /* !SMLM_FAKE_ESP32S3_I2S_H */
