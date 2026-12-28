/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of a Nordic chip's PWM unit and SPI controller, of its pads and of the kernel as
 * the glue of the recorder of timed pulses calls, for its tests on a host, over the model
 * of recorder_model.h.  The names are those of Nordic's functions and Zephyr's, so that
 * the glue is compiled unchanged; nothing here is their code.
 */

#ifndef SMLM_FAKE_RECORDER_H
#define	SMLM_FAKE_RECORDER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The two nodes that the glue asks for, and what the devicetree says of them. */
enum { FAKE_IRQ = 35, FAKE_pulse_player = 1, FAKE_pulse_sampler = 2 };
#define	DT_PATH(name)			0
#define	DT_PHANDLE(node, property)	FAKE_##property
#define	DT_REG_ADDR(node)		\
	((node) == FAKE_pulse_player ? (void *)&fake_player : (void *)&fake_sampler)
#define	DT_IRQN(node)			((node) == FAKE_pulse_sampler ? FAKE_IRQ : 0)
#define	DT_IRQ(node, cell)		1
#define	DT_NODE_HAS_STATUS(node, status)	1
#define	BUILD_ASSERT(condition, text)	static_assert(condition, text)
#define	ARG_UNUSED(name)		((void)(name))
#define	DIV_ROUND_UP(n, by)		(((n) + (by) - 1) / (by))
#define	MAX(one, other)			((one) > (other) ? (one) : (other))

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
	int	fake_recorder_init(void) { return (function()); }	\
	static_assert(true, "the semicolon behind it")
int		fake_recorder_init(void);

int		nrf_sys_event_request_global_constlat(void);
int		nrf_sys_event_release_global_constlat(void);

/* ----------------------------------------------------------------- the controller */

#ifdef CONFIG_SOC_SERIES_NRF54L
#define	NRF_SPIM_HAS_FREQUENCY	0
#define	NRF_PWM_HAS_IDLEOUT	1
#define	CONFIG_NRF_SYS_EVENT	1
#else
#define	NRF_SPIM_HAS_FREQUENCY	1
#define	NRF_PWM_HAS_IDLEOUT	0
#endif
typedef enum nrf_spim_frequency { NRF_SPIM_FREQ_500K = 0x08000000 } nrf_spim_frequency_t;
typedef enum { NRF_SPIM_MODE_1 = 1 } nrf_spim_mode_t;
typedef enum { NRF_SPIM_TASK_START } nrf_spim_task_t;
typedef enum { NRF_SPIM_EVENT_END } nrf_spim_event_t;
enum { NRF_SPIM_INT_END_MASK = 1, NRF_SPIM_BIT_ORDER_MSB_FIRST = 0 };
#define	NRF_SPIM_PIN_NOT_CONNECTED	0xffffffffu

typedef struct NRF_SPIM_Type {
	bool		enabled;
	bool		ended;		/* its one event */
	uint32_t	interrupts;
	uint32_t	divisor;	/* of 16 MHz */
	uint32_t	clock, in;
	uint8_t		*rx;
	size_t		rx_bytes, rx_amount;
} NRF_SPIM_Type;

extern NRF_SPIM_Type	fake_sampler;

void		nrf_spim_enable(NRF_SPIM_Type *spim);
void		nrf_spim_disable(NRF_SPIM_Type *spim);
void		nrf_spim_pins_set(NRF_SPIM_Type *spim, uint32_t clock, uint32_t out,
		    uint32_t in);
void		nrf_spim_frequency_set(NRF_SPIM_Type *spim,
		    nrf_spim_frequency_t frequency);
void		nrf_spim_prescaler_set(NRF_SPIM_Type *spim, uint32_t divisor);
void		nrf_spim_configure(NRF_SPIM_Type *spim, nrf_spim_mode_t mode,
		    uint32_t order);
void		nrf_spim_tx_buffer_set(NRF_SPIM_Type *spim, const uint8_t *bytes,
		    size_t count);
void		nrf_spim_rx_buffer_set(NRF_SPIM_Type *spim, uint8_t *bytes,
		    size_t count);
uint32_t	nrf_spim_rx_amount_get(const NRF_SPIM_Type *spim);
void		nrf_spim_task_trigger(NRF_SPIM_Type *spim, nrf_spim_task_t task);
void		nrf_spim_event_clear(NRF_SPIM_Type *spim, nrf_spim_event_t event);
bool		nrf_spim_event_check(const NRF_SPIM_Type *spim, nrf_spim_event_t event);
void		nrf_spim_int_enable(NRF_SPIM_Type *spim, uint32_t mask);
void		nrf_spim_int_disable(NRF_SPIM_Type *spim, uint32_t mask);

/* ----------------------------------------------------------------------- the unit */

enum { NRF_PWM_CHANNEL_COUNT = 4 };
#define	NRF_PWM_PIN_NOT_CONNECTED	0xffffffffu
typedef struct nrf_pwm_values_wave_form {
	uint16_t	channel_0, channel_1, channel_2, counter_top;
} nrf_pwm_values_wave_form_t;
#define	NRF_PWM_VALUES_LENGTH(values)	(sizeof(values) / sizeof(uint16_t))
typedef struct nrf_pwm_sequence {
	struct {
		const nrf_pwm_values_wave_form_t	*p_wave_form;
	}		values;
	uint16_t	length;
	uint32_t	repeats, end_delay;
} nrf_pwm_sequence_t;
typedef enum { NRF_PWM_CLK_500kHz = 5 } nrf_pwm_clk_t;
enum { NRF_PWM_MODE_UP, NRF_PWM_LOAD_WAVE_FORM = 3, NRF_PWM_STEP_AUTO = 0,
	NRF_PWM_SHORT_SEQEND0_STOP_MASK = 1, NRF_PWM_TASK_SEQSTART0 = 0 };

typedef struct NRF_PWM_Type {
	bool		enabled;
	bool		stops;		/* behind its one period */
	bool		idle_high;
	uint32_t	pad;
	const nrf_pwm_values_wave_form_t	*period;
} NRF_PWM_Type;

extern NRF_PWM_Type	fake_player;

void	nrf_pwm_enable(NRF_PWM_Type *pwm);
void	nrf_pwm_disable(NRF_PWM_Type *pwm);
void	nrf_pwm_pins_set(NRF_PWM_Type *pwm, const uint32_t pads[NRF_PWM_CHANNEL_COUNT]);
void	nrf_pwm_configure(NRF_PWM_Type *pwm, nrf_pwm_clk_t clock, uint32_t mode,
	    uint16_t top);
void	nrf_pwm_decoder_set(NRF_PWM_Type *pwm, uint32_t load, uint32_t step);
void	nrf_pwm_loop_set(NRF_PWM_Type *pwm, uint16_t times);
void	nrf_pwm_sequence_set(NRF_PWM_Type *pwm, uint8_t which,
	    const nrf_pwm_sequence_t *sequence);
void	nrf_pwm_shorts_set(NRF_PWM_Type *pwm, uint32_t mask);
void	nrf_pwm_channel_idle_set(NRF_PWM_Type *pwm, uint8_t channel, bool high);
void	nrf_pwm_task_trigger(NRF_PWM_Type *pwm, uint32_t task);

/* ----------------------------------------------------------------------- the pads */

enum { NRF_GPIO_PIN_DIR_INPUT, NRF_GPIO_PIN_DIR_OUTPUT };
enum { NRF_GPIO_PIN_INPUT_CONNECT = 1, NRF_GPIO_PIN_NOPULL = 0, NRF_GPIO_PIN_PULLUP = 3,
	NRF_GPIO_PIN_S0S1 = 0, NRF_GPIO_PIN_S0D1 = 6, NRF_GPIO_PIN_NOSENSE = 0 };

void	nrf_gpio_cfg(uint32_t pad, uint32_t direction, uint32_t input, uint32_t pull,
	    uint32_t drive, uint32_t sense);
void	nrf_gpio_pin_set(uint32_t pad);
void	nrf_gpio_pin_clear(uint32_t pad);

#endif /* !SMLM_FAKE_RECORDER_H */
