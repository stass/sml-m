/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of the ESP32-S3's second I2S unit, of a channel into its DMA controller, of its pads
 * and of the kernel as the port's glue of a microphone calls, for its test on a host
 * (esp32s3_microphone_model.h).  The names are those of the vendor's functions and Zephyr's, so
 * that the glue is compiled unchanged; nothing here is their code.
 */

#ifndef SMLM_FAKE_ESP32S3_MICROPHONE_H
#define	SMLM_FAKE_ESP32S3_MICROPHONE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- the devicetree, the kernel and the interrupts ---- */

enum { FAKE_NODE_i2s1 = 6, FAKE_NODE_dma = 3, FAKE_SOURCE_IN_1 = 73 };
#define	DT_PATH(name)			0
#define	DT_PHANDLE(node, property)	FAKE_NODE_i2s1
#define	DT_NODELABEL(label)		FAKE_NODE_##label
#define	DT_REG_ADDR(node)		(node)
#define	DT_IRQ_BY_IDX(node, index, cell)			\
	((index) == 2 ? FAKE_SOURCE_IN_1 : 0)
#define	DT_NODE_HAS_STATUS(node, status)	1
#define	BUILD_ASSERT(condition, text)	static_assert(condition, text)
#define	SYS_INIT(function, level, priority)				\
	int	fake_microphone_init(void) { return (function()); }	\
	static_assert((priority) == 1, "behind the glue that starts the DMA's controller")
int		fake_microphone_init(void);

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
	hal_utils_clk_div_t	divisor;
	int			source, eof_bytes;
	uint32_t		clocks_a_bit, sample_bits, channel_bits, half_bits, word_bits;
	uint32_t		channels, mask;
	bool			bus_clock, core_clock, clock, gives_master;
	bool			slave, in_turn, mono, big_endian, left, shifted;
	bool			word_rests_high, lsb_first, packed;
	bool			clean, clean_queue, started;
} i2s_dev_t;
extern i2s_dev_t	I2S1;

void	i2s_ll_enable_bus_clock(int id, bool enable);
void	i2s_ll_reset_register(int id);
void	i2s_ll_enable_core_clock(i2s_dev_t *unit, bool enable);
void	i2s_ll_mclk_bind_to_rx_clk(i2s_dev_t *unit);
void	i2s_ll_rx_enable_clock(i2s_dev_t *unit);
void	i2s_ll_rx_clk_set_src(i2s_dev_t *unit, int source);
void	i2s_ll_rx_set_mclk(i2s_dev_t *unit, const hal_utils_clk_div_t *divisor);
void	i2s_ll_rx_set_bck_div_num(i2s_dev_t *unit, uint32_t divisor);
void	i2s_ll_rx_set_slave_mod(i2s_dev_t *unit, bool slave);
void	i2s_ll_rx_enable_tdm(i2s_dev_t *unit);
void	i2s_ll_rx_set_sample_bit(i2s_dev_t *unit, uint8_t channel, int sample);
void	i2s_ll_rx_set_half_sample_bit(i2s_dev_t *unit, int bits);
void	i2s_ll_rx_set_ws_width(i2s_dev_t *unit, int bits);
void	i2s_ll_rx_set_ws_idle_pol(i2s_dev_t *unit, bool high);
void	i2s_ll_rx_enable_msb_shift(i2s_dev_t *unit, bool enable);
void	i2s_ll_rx_enable_left_align(i2s_dev_t *unit, bool enable);
void	i2s_ll_rx_enable_big_endian(i2s_dev_t *unit, bool enable);
void	i2s_ll_rx_set_bit_order(i2s_dev_t *unit, bool lsb_first);
void	i2s_ll_rx_set_pcm_type(i2s_dev_t *unit, int type);
void	i2s_ll_rx_enable_mono_mode(i2s_dev_t *unit, bool enable);
void	i2s_ll_rx_set_chan_num(i2s_dev_t *unit, int count);
void	i2s_ll_rx_set_active_chan_mask(i2s_dev_t *unit, uint32_t mask);
void	i2s_ll_rx_set_eof_num(i2s_dev_t *unit, int bytes);
void	i2s_ll_rx_reset(i2s_dev_t *unit);
void	i2s_ll_rx_reset_fifo(i2s_dev_t *unit);
void	i2s_ll_rx_start(i2s_dev_t *unit);
void	i2s_ll_rx_stop(i2s_dev_t *unit);

/* ---- the channel of the DMA ---- */

enum { SOC_GDMA_TRIG_PERIPH_I2S1 = 4, GDMA_LL_EVENT_RX_DESC_ERROR = 1 << 3,
	GDMA_LL_EVENT_RX_SUC_EOF = 1 << 1, DMA_DESCRIPTOR_BUFFER_OWNER_CPU = 0,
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
	uint32_t	address;		/* of a descriptor */
	int		peripheral;
	bool		checks_owner;
} gdma_dev_t;
extern gdma_dev_t	GDMA;

void	gdma_ll_rx_reset_channel(gdma_dev_t *gdma, uint32_t channel);
void	gdma_ll_rx_connect_to_periph(gdma_dev_t *gdma, uint32_t channel, int peripheral);
void	gdma_ll_rx_enable_owner_check(gdma_dev_t *gdma, uint32_t channel, bool enable);
void	gdma_ll_rx_enable_interrupt(gdma_dev_t *gdma, uint32_t channel, uint32_t mask,
	    bool enable);
uint32_t	gdma_ll_rx_get_interrupt_status(gdma_dev_t *gdma, uint32_t channel,
		    bool raw);
void	gdma_ll_rx_clear_interrupt_status(gdma_dev_t *gdma, uint32_t channel,
	    uint32_t mask);
void	gdma_ll_rx_set_desc_addr(gdma_dev_t *gdma, uint32_t channel, uint32_t address);
void	gdma_ll_rx_start(gdma_dev_t *gdma, uint32_t channel);

/* ---- the pads ---- */

enum { FAKE_PADS = 49, SIG_GPIO_OUT_IDX = 256, I2S1_MCLK_OUT_IDX = 21, I2S1I_SD_IN_IDX = 30,
	I2S1I_BCK_OUT_IDX = 31, I2S1I_WS_OUT_IDX = 32 };

typedef struct gpio_dev {
	int	unused;
} gpio_dev_t;
extern gpio_dev_t	GPIO;

void	gpio_ll_set_output_enable_ctrl(gpio_dev_t *gpio, uint8_t pad, bool by_peripheral,
	    bool inverted);
void	gpio_ll_set_output_signal_matrix_source(gpio_dev_t *gpio, uint32_t pad,
	    uint32_t signal, bool inverted);
void	gpio_ll_set_input_signal_matrix_source(gpio_dev_t *gpio, uint32_t signal,
	    uint32_t pad, bool inverted);

#endif /* !SMLM_FAKE_ESP32S3_MICROPHONE_H */
