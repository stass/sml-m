/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of Nordic's SPI controller, of its pads and of the kernel as the port's glue of
 * an SPI bus calls, for its test on a host: one controller, and the wire that the test
 * plays (spim_model.h).  The names are those of Nordic's functions and Zephyr's, so that
 * the glue is compiled unchanged; nothing here is their code.
 */

#ifndef SMLM_FAKE_SPIM_H
#define	SMLM_FAKE_SPIM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The one node that the glue asks for, and what the devicetree says of it. */
enum { FAKE_IRQ = 35 };
#define	DT_PATH(name)			0
#define	DT_PHANDLE(node, property)	0
#define	DT_REG_ADDR(node)		(&fake_spim)
#define	DT_IRQN(node)			FAKE_IRQ
#define	DT_IRQ(node, cell)		1
#define	DT_NODE_HAS_STATUS(node, status)	1
#define	BUILD_ASSERT(condition, text)	static_assert(condition, text)
#define	ARG_UNUSED(name)		((void)(name))
#define	DIV_ROUND_UP(n, by)		(((n) + (by) - 1) / (by))

typedef void	fake_isr_t(const void *which);

#define	IRQ_CONNECT(number, priority, isr, which, flags)	\
	fake_connect((number), (isr))
void		fake_connect(uint32_t number, fake_isr_t *isr);
void		irq_enable(uint32_t number);
uint32_t	irq_lock(void);
void		irq_unlock(uint32_t before);
void		k_busy_wait(uint32_t us);
typedef uint32_t	IRQn_Type;
void		NVIC_SetPendingIRQ(IRQn_Type number);
#define	SYS_INIT(function, level, priority)			\
	int	fake_spi_init(void) { return (function()); }	\
	static_assert(true, "the semicolon behind it")
int		fake_spi_init(void);

int		nrf_sys_event_request_global_constlat(void);
int		nrf_sys_event_release_global_constlat(void);

/* The nRF52's controller has a register of frequencies, the nRF54L's a divisor. */
#ifdef CONFIG_SOC_SERIES_NRF54L
#define	NRF_SPIM_HAS_FREQUENCY	0
#define	CONFIG_NRF_SYS_EVENT	1
#else
#define	NRF_SPIM_HAS_FREQUENCY	1
#endif
typedef enum nrf_spim_frequency : uint32_t {
	NRF_SPIM_FREQ_125K = 0x02000000,
	NRF_SPIM_FREQ_8M = 0x80000000
} nrf_spim_frequency_t;
typedef enum { NRF_SPIM_MODE_0, NRF_SPIM_MODE_1, NRF_SPIM_MODE_2, NRF_SPIM_MODE_3 }
	nrf_spim_mode_t;
typedef enum { NRF_SPIM_TASK_START } nrf_spim_task_t;
typedef enum { NRF_SPIM_EVENT_STARTED, NRF_SPIM_EVENT_END, FAKE_SPIM_EVENTS }
	nrf_spim_event_t;
enum { NRF_SPIM_INT_END_MASK = 1u << NRF_SPIM_EVENT_END };
enum { NRF_SPIM_BIT_ORDER_MSB_FIRST, NRF_SPIM_CSN_POL_LOW = 0 };
#define	NRF_SPIM_PIN_NOT_CONNECTED	0xffffffffu

/* A register without a name stands at its place, behind the others. */
enum { FAKE_HELP = 0xc84 };
typedef struct NRF_SPIM_Type {
	bool		enabled;
	bool		events[FAKE_SPIM_EVENTS];
	uint32_t	interrupts;
	uint32_t	divisor;	/* of 16 MHz */
	uint32_t	mode;
	uint32_t	order;
	uint32_t	sent_for_none;
	uint32_t	first_wait;	/* before the first clock, in periods of 16 MHz */
	uint32_t	sampled_behind;	/* the clock's edge, in the same */
	uint32_t	clock, out, in;
	const uint8_t	*tx;
	uint8_t		*rx;
	size_t		tx_bytes, rx_bytes;
	size_t		tx_amount, rx_amount;
	alignas(4) uint8_t	unnamed[FAKE_HELP];
} NRF_SPIM_Type;
static_assert(sizeof(NRF_SPIM_Type) > FAKE_HELP + 4, "room at the register's place");

extern NRF_SPIM_Type	fake_spim;

void		nrf_spim_enable(NRF_SPIM_Type *spim);
void		nrf_spim_disable(NRF_SPIM_Type *spim);
void		nrf_spim_pins_set(NRF_SPIM_Type *spim, uint32_t clock, uint32_t out,
		    uint32_t in);
void		nrf_spim_csn_configure(NRF_SPIM_Type *spim, uint32_t pin,
		    uint32_t polarity, uint32_t duration);
void		nrf_spim_frequency_set(NRF_SPIM_Type *spim,
		    nrf_spim_frequency_t frequency);
void		nrf_spim_prescaler_set(NRF_SPIM_Type *spim, uint32_t divisor);
void		nrf_spim_iftiming_set(NRF_SPIM_Type *spim, uint32_t delay);
void		nrf_spim_configure(NRF_SPIM_Type *spim, nrf_spim_mode_t mode,
		    uint32_t order);
void		nrf_spim_orc_set(NRF_SPIM_Type *spim, uint8_t byte);
void		nrf_spim_tx_buffer_set(NRF_SPIM_Type *spim, const uint8_t *bytes,
		    size_t count);
void		nrf_spim_rx_buffer_set(NRF_SPIM_Type *spim, uint8_t *bytes,
		    size_t count);
uint32_t	nrf_spim_tx_amount_get(const NRF_SPIM_Type *spim);
uint32_t	nrf_spim_rx_amount_get(const NRF_SPIM_Type *spim);
void		nrf_spim_task_trigger(NRF_SPIM_Type *spim, nrf_spim_task_t task);
void		nrf_spim_event_clear(NRF_SPIM_Type *spim, nrf_spim_event_t event);
bool		nrf_spim_event_check(const NRF_SPIM_Type *spim, nrf_spim_event_t event);
void		nrf_spim_int_enable(NRF_SPIM_Type *spim, uint32_t mask);
void		nrf_spim_int_disable(NRF_SPIM_Type *spim, uint32_t mask);

enum { NRF_GPIO_PIN_DIR_INPUT, NRF_GPIO_PIN_DIR_OUTPUT };
enum { NRF_GPIO_PIN_INPUT_DISCONNECT = 0, NRF_GPIO_PIN_INPUT_CONNECT = 1,
	NRF_GPIO_PIN_NOPULL = 0, NRF_GPIO_PIN_PULLUP = 3, NRF_GPIO_PIN_S0S1 = 0,
	NRF_GPIO_PIN_NOSENSE = 0 };

void		nrf_gpio_cfg(uint32_t pad, uint32_t direction, uint32_t input,
		    uint32_t pull, uint32_t drive, uint32_t sense);
void		nrf_gpio_pin_set(uint32_t pad);
void		nrf_gpio_pin_clear(uint32_t pad);

#endif /* !SMLM_FAKE_SPIM_H */
