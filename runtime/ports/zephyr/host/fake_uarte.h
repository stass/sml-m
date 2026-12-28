/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of Nordic's serial controller, of its timers, of what joins them and of its
 * pads as the port's glue calls, for its test on a host, over the model of
 * uarte_model.h.  The names are those of Nordic's functions, so that the glue is
 * compiled unchanged; nothing here is Nordic's code.
 */

#ifndef SMLM_FAKE_UARTE_H
#define	SMLM_FAKE_UARTE_H

#include "fake_kernel.h"

/* The three devices that the glue has: the controller and its two timers. */
enum { FAKE_UARTE, FAKE_COUNTER, FAKE_SILENCE, FAKE_DEVICES };
enum { FAKE_TIMER_0 = 10, FAKE_TIMER_1, FAKE_PADS = 42 };

#define	DT_PHANDLE(node, property)		FAKE_UARTE
#define	DT_PHANDLE_BY_IDX(node, property, n)	(FAKE_COUNTER + (n))
#define	DT_REG_ADDR(node)			(&fake_devices[node])
#define	DT_NODELABEL(label)			FAKE_NODE_##label
#define	FAKE_NODE_timer0			FAKE_TIMER_0
#define	FAKE_NODE_timer1			FAKE_TIMER_1
#define	DT_SAME_NODE(node, other)		((int)(node) == (int)(other))
#define	DT_IRQN(node)				(node)
#define	DT_IRQ(node, cell)			1
#define	DT_NODE_HAS_STATUS(node, status)	1
#define	BUILD_ASSERT(condition, text)		static_assert(condition, text)
#define	MIN(a, b)				((a) < (b) ? (a) : (b))

typedef void	fake_isr_t(const void *unused);

#define	IRQ_CONNECT(number, priority, isr, argument, flags)	\
	fake_connect((number), (isr))
void		fake_connect(uint32_t number, fake_isr_t *isr);
void		irq_enable(uint32_t number);
uint32_t	irq_lock(void);
void		irq_unlock(uint32_t before);
void		k_busy_wait(uint32_t us);
[[noreturn]] void	k_panic(void);

/* Any of the three, as its registers are here. */
typedef struct fake_device {
	bool		events[8];
	uint32_t	interrupts;	/* a bit for each event */
	uint32_t	shorts;
	uint32_t	registers[8];	/* a timer's counts */
} fake_device_t;
extern fake_device_t	fake_devices[FAKE_TIMER_1 + 1];

typedef fake_device_t	NRF_UARTE_Type;
typedef fake_device_t	NRF_TIMER_Type;

typedef enum { NRF_UARTE_TASK_STARTRX, NRF_UARTE_TASK_STOPRX, NRF_UARTE_TASK_FLUSHRX,
	NRF_UARTE_TASK_STARTTX, NRF_UARTE_TASK_STOPTX } nrf_uarte_task_t;
typedef enum { NRF_UARTE_EVENT_RXDRDY, NRF_UARTE_EVENT_ENDRX, NRF_UARTE_EVENT_RXTO,
	NRF_UARTE_EVENT_ERROR, NRF_UARTE_EVENT_ENDTX, NRF_UARTE_EVENT_TXSTOPPED }
	nrf_uarte_event_t;
enum {
	NRF_UARTE_INT_ENDRX_MASK = 1u << NRF_UARTE_EVENT_ENDRX,
	NRF_UARTE_INT_RXTO_MASK = 1u << NRF_UARTE_EVENT_RXTO,
	NRF_UARTE_INT_ERROR_MASK = 1u << NRF_UARTE_EVENT_ERROR,
	NRF_UARTE_INT_TXSTOPPED_MASK = 1u << NRF_UARTE_EVENT_TXSTOPPED,
	NRF_UARTE_SHORT_ENDRX_STARTRX = 1
};
#define	NRF_UARTE_PSEL_DISCONNECTED	0xFFFFFFFFu

#define	FAKE_RATE(speed)	NRF_UARTE_BAUDRATE_##speed = (speed),
typedef enum {
	FAKE_RATE(1200) FAKE_RATE(2400) FAKE_RATE(4800) FAKE_RATE(9600)
	FAKE_RATE(14400) FAKE_RATE(19200) FAKE_RATE(28800) FAKE_RATE(31250)
	FAKE_RATE(38400) FAKE_RATE(56000) FAKE_RATE(57600) FAKE_RATE(76800)
	FAKE_RATE(115200) FAKE_RATE(230400) FAKE_RATE(250000) FAKE_RATE(460800)
	FAKE_RATE(921600) FAKE_RATE(1000000)
} nrf_uarte_baudrate_t;

void		nrf_uarte_enable(NRF_UARTE_Type *uarte);
void		nrf_uarte_disable(NRF_UARTE_Type *uarte);
void		nrf_uarte_baudrate_set(NRF_UARTE_Type *uarte, nrf_uarte_baudrate_t rate);
void		nrf_uarte_tx_pin_set(NRF_UARTE_Type *uarte, uint32_t pad);
void		nrf_uarte_rx_pin_set(NRF_UARTE_Type *uarte, uint32_t pad);
uint32_t	nrf_uarte_tx_pin_get(const NRF_UARTE_Type *uarte);
uint32_t	nrf_uarte_rx_pin_get(const NRF_UARTE_Type *uarte);
void		nrf_uarte_txrx_pins_disconnect(NRF_UARTE_Type *uarte);
void		nrf_uarte_rx_buffer_set(NRF_UARTE_Type *uarte, uint8_t *bytes,
		    size_t count);
void		nrf_uarte_tx_buffer_set(NRF_UARTE_Type *uarte, const uint8_t *bytes,
		    size_t count);
uint32_t	nrf_uarte_errorsrc_get_and_clear(NRF_UARTE_Type *uarte);
void		nrf_uarte_task_trigger(NRF_UARTE_Type *uarte, nrf_uarte_task_t task);
bool		nrf_uarte_event_check(const NRF_UARTE_Type *uarte,
		    nrf_uarte_event_t event);
void		nrf_uarte_event_clear(NRF_UARTE_Type *uarte, nrf_uarte_event_t event);
void		nrf_uarte_int_enable(NRF_UARTE_Type *uarte, uint32_t mask);
void		nrf_uarte_int_disable(NRF_UARTE_Type *uarte, uint32_t mask);
void		nrf_uarte_shorts_enable(NRF_UARTE_Type *uarte, uint32_t mask);
void		nrf_uarte_shorts_disable(NRF_UARTE_Type *uarte, uint32_t mask);
uint32_t	nrf_uarte_event_address_get(const NRF_UARTE_Type *uarte,
		    nrf_uarte_event_t event);
uint32_t	nrf_uarte_task_address_get(const NRF_UARTE_Type *uarte,
		    nrf_uarte_task_t task);

typedef enum { NRF_TIMER_TASK_START, NRF_TIMER_TASK_COUNT, NRF_TIMER_TASK_CLEAR,
	NRF_TIMER_TASK_SHUTDOWN, NRF_TIMER_TASK_CAPTURE0, NRF_TIMER_TASK_CAPTURE1,
	NRF_TIMER_TASK_CAPTURE2 } nrf_timer_task_t;
typedef enum { NRF_TIMER_EVENT_COMPARE0, NRF_TIMER_EVENT_COMPARE1 }
	nrf_timer_event_t;
typedef enum { NRF_TIMER_CC_CHANNEL0, NRF_TIMER_CC_CHANNEL1, NRF_TIMER_CC_CHANNEL2 }
	nrf_timer_cc_channel_t;
enum { NRF_TIMER_INT_COMPARE0_MASK = 1, NRF_TIMER_INT_COMPARE1_MASK = 2,
	NRF_TIMER_MODE_TIMER = 0, NRF_TIMER_MODE_LOW_POWER_COUNTER = 2,
	NRF_TIMER_BIT_WIDTH_32 = 3, NRF_TIMER_FREQ_1MHz = 4 };

void		nrf_timer_mode_set(NRF_TIMER_Type *timer, uint32_t mode);
void		nrf_timer_bit_width_set(NRF_TIMER_Type *timer, uint32_t width);
void		nrf_timer_prescaler_set(NRF_TIMER_Type *timer, uint32_t factor);
void		nrf_timer_cc_set(NRF_TIMER_Type *timer, nrf_timer_cc_channel_t channel,
		    uint32_t count);
uint32_t	nrf_timer_cc_get(const NRF_TIMER_Type *timer,
		    nrf_timer_cc_channel_t channel);
void		nrf_timer_task_trigger(NRF_TIMER_Type *timer, nrf_timer_task_t task);
void		nrf_timer_event_clear(NRF_TIMER_Type *timer, nrf_timer_event_t event);
void		nrf_timer_int_enable(NRF_TIMER_Type *timer, uint32_t mask);
uint32_t	nrf_timer_event_address_get(const NRF_TIMER_Type *timer,
		    nrf_timer_event_t event);
uint32_t	nrf_timer_task_address_get(const NRF_TIMER_Type *timer,
		    nrf_timer_task_t task);

typedef uint32_t	nrfx_gppi_handle_t;
int		nrfx_gppi_conn_alloc(uint32_t event, uint32_t task,
		    nrfx_gppi_handle_t *handle);
void		nrfx_gppi_conn_enable(nrfx_gppi_handle_t handle);

enum { NRF_GPIO_PIN_DIR_INPUT, NRF_GPIO_PIN_DIR_OUTPUT };
enum { NRF_GPIO_PIN_INPUT_CONNECT, NRF_GPIO_PIN_INPUT_DISCONNECT };
enum { NRF_GPIO_PIN_NOPULL, NRF_GPIO_PIN_PULLUP = 3 };
enum { NRF_GPIO_PIN_S0S1, NRF_GPIO_PIN_H0H1 = 3, NRF_GPIO_PIN_NOSENSE = 0 };

void		nrf_gpio_cfg(uint32_t pad, uint32_t direction, uint32_t input,
		    uint32_t pull, uint32_t drive, uint32_t sense);
void		nrf_gpio_pin_set(uint32_t pad);

#endif /* !SMLM_FAKE_UARTE_H */
