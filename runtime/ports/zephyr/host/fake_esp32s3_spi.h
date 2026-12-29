/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of the ESP32-S3's SPI controller, of its DMA controller, of its pads and of the
 * kernel as the port's glue of an SPI bus calls, for its test on a host (spi_model.h).
 * The names are those of the vendor's functions and Zephyr's, so that the glue is compiled
 * unchanged; nothing here is their code.
 */

#ifndef SMLM_FAKE_ESP32S3_SPI_H
#define	SMLM_FAKE_ESP32S3_SPI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- the devicetree, the kernel and the interrupts ---- */

enum { FAKE_SOURCE = 21, FAKE_NODE_spi2 = 2, FAKE_NODE_dma = 3 };
#define	DT_PATH(name)			0
#define	DT_PHANDLE(node, property)	FAKE_NODE_spi2
#define	DT_NODELABEL(label)		FAKE_NODE_##label
#define	DT_REG_ADDR(node)		(node)
#define	DT_IRQN(node)			FAKE_SOURCE
#define	DT_NODE_HAS_STATUS(node, status)	1
#define	BUILD_ASSERT(condition, text)	static_assert(condition, text)
#define	DIV_ROUND_UP(n, by)		(((n) + (by) - 1) / (by))
#define	SYS_INIT(function, level, priority)			\
	int	fake_spi_init(void) { return (function()); }	\
	static_assert(true, "the semicolon behind it")
int		fake_spi_init(void);

enum { ESP_INTR_FLAG_LEVEL1 = 2 };
int		esp_intr_alloc(int source, int flags, void (*handler)(void *), void *arg,
		    void *handle);

[[noreturn]] void	k_panic(void);
uint32_t	irq_lock(void);
void		irq_unlock(uint32_t before);
void		k_busy_wait(uint32_t us);
void		barrier_dmem_fence_full(void);

/* ---- the controller ---- */

typedef enum { SPI1_HOST, SPI2_HOST } spi_host_device_t;
typedef enum { SPI_LL_INTR_IN_FULL = 1 << 4, SPI_LL_INTR_OUT_EMPTY = 1 << 5 } spi_ll_intr_t;
typedef uint32_t	spi_ll_clock_val_t;

/* What the glue wrote since the last reset, and what the last update took of it. */
typedef struct spi_dev {
	union {
		struct {
			uint32_t	clkcnt_l : 6, clkcnt_h : 6, clkcnt_n : 6,
					clkdiv_pre : 4, : 9, clk_equ_sysclk : 1;
		};
		uint32_t	val;
	}		clock;
	/* An error of the queues ends a transfer, which the reset turns on. */
	struct {
		uint32_t	mst_wfull_err_end_en;
	}		user1;
	struct {
		uint32_t	mst_rempty_err_end_en;
	}		user2;
	uint32_t	mode;
	uint32_t	bits;		/* of the transfer */
	uint32_t	told, errors;	/* interrupts that stand */
	bool		bus_clock, active, master, both_ways;
	bool		has_select;	/* one of its own */
	bool		rests_high;	/* its data out */
	bool		interrupts;	/* the end of a transfer does */
	uint32_t	error_interrupts;	/* these errors do */
	bool		zeroed;		/* its own 64 bytes, since the last transfer */
	bool		out, in;	/* the ways of the transfer */
	bool		out_by_dma, in_by_dma;
	bool		stale;		/* its queues hold what an earlier transfer left */
	bool		updated;	/* behind the last setting */
	bool		fed;		/* the DMA was at work before that */
} spi_dev_t;
extern spi_dev_t	GPSPI2;

void	spi_ll_enable_bus_clock(spi_host_device_t host, bool enable);
void	spi_ll_reset_register(spi_host_device_t host);
void	spi_ll_enable_clock(spi_host_device_t host, bool enable);
void	spi_ll_master_init(spi_dev_t *spi);
void	spi_ll_master_select_cs(spi_dev_t *spi, int select);
void	spi_ll_set_half_duplex(spi_dev_t *spi, bool half);
void	spi_ll_set_data_pin_idle_level(spi_dev_t *spi, bool level);
void	spi_ll_master_set_clock_by_reg(spi_dev_t *spi, const spi_ll_clock_val_t *value);
void	spi_ll_master_set_mode(spi_dev_t *spi, uint8_t mode);
void	spi_ll_apply_config(spi_dev_t *spi);
void	spi_ll_enable_int(spi_dev_t *spi);
void	spi_ll_set_int_stat(spi_dev_t *spi);
void	spi_ll_clear_int_stat(spi_dev_t *spi);
bool	spi_ll_usr_is_done(spi_dev_t *spi);
void	spi_ll_enable_intr(spi_dev_t *spi, spi_ll_intr_t which);
void	spi_ll_disable_intr(spi_dev_t *spi, spi_ll_intr_t which);
void	spi_ll_write_buffer(spi_dev_t *spi, const uint8_t *bytes, size_t bits);
void	spi_ll_clear_intr(spi_dev_t *spi, spi_ll_intr_t which);
bool	spi_ll_get_intr(spi_dev_t *spi, spi_ll_intr_t which);
void	spi_ll_dma_tx_fifo_reset(spi_dev_t *spi);
void	spi_ll_dma_rx_fifo_reset(spi_dev_t *spi);
void	spi_ll_cpu_tx_fifo_reset(spi_dev_t *spi);
void	spi_ll_dma_tx_enable(spi_dev_t *spi, bool enable);
void	spi_ll_dma_rx_enable(spi_dev_t *spi, bool enable);
void	spi_ll_enable_mosi(spi_dev_t *spi, int enable);
void	spi_ll_enable_miso(spi_dev_t *spi, int enable);
void	spi_ll_set_mosi_bitlen(spi_dev_t *spi, size_t bits);
void	spi_ll_user_start(spi_dev_t *spi);

/* ---- the DMA controller ---- */

enum { SOC_GDMA_TRIG_PERIPH_SPI2 = 0, GDMA_LL_EVENT_RX_SUC_EOF = 1 << 1,
	DMA_DESCRIPTOR_BUFFER_OWNER_DMA = 1 };

typedef struct dma_descriptor {
	struct {
		uint32_t	size : 12, length : 12, : 4, err_eof : 1, : 1, suc_eof : 1,
				owner : 1;
	}			 dw0;
	void			*buffer;
	struct dma_descriptor	*next;
} dma_descriptor_t;

/* A way of the one channel: the piece that it was started with, on its peripheral. */
typedef struct fake_way {
	uint32_t	address;
	bool		connected, clean, started;
} fake_way_t;
typedef struct gdma_dev {
	fake_way_t	out, in;
	uint32_t	told;		/* of the way in */
	bool		bus_clock, active;
} gdma_dev_t;
extern gdma_dev_t	GDMA;

void	gdma_ll_enable_bus_clock(int group, bool enable);
void	gdma_ll_reset_register(int group);
void	gdma_ll_force_enable_reg_clock(gdma_dev_t *gdma, bool enable);
void	gdma_ll_tx_connect_to_periph(gdma_dev_t *gdma, uint32_t channel, int peripheral);
void	gdma_ll_rx_connect_to_periph(gdma_dev_t *gdma, uint32_t channel, int peripheral);
void	gdma_ll_tx_reset_channel(gdma_dev_t *gdma, uint32_t channel);
void	gdma_ll_rx_reset_channel(gdma_dev_t *gdma, uint32_t channel);
void	gdma_ll_tx_set_desc_addr(gdma_dev_t *gdma, uint32_t channel, uint32_t address);
void	gdma_ll_rx_set_desc_addr(gdma_dev_t *gdma, uint32_t channel, uint32_t address);
void	gdma_ll_tx_start(gdma_dev_t *gdma, uint32_t channel);
void	gdma_ll_rx_start(gdma_dev_t *gdma, uint32_t channel);
uint32_t	gdma_ll_rx_get_interrupt_status(gdma_dev_t *gdma, uint32_t channel,
		    bool raw);
void	gdma_ll_rx_clear_interrupt_status(gdma_dev_t *gdma, uint32_t channel,
	    uint32_t mask);

/* ---- the pads ---- */

enum { FAKE_PADS = 49, SIG_GPIO_OUT_IDX = 256, FSPICLK_OUT_IDX = 101, FSPIQ_IN_IDX = 102,
	FSPID_OUT_IDX = 103 };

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

#endif /* !SMLM_FAKE_ESP32S3_SPI_H */
