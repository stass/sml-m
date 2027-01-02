/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of an nRF52's PWM units and of the kernel as the glue of waves and that of lists
 * call, for their tests on a host (test_waves.c, test_lists.c), each of which has its units.
 * The names are those of Nordic's functions and Zephyr's, so that the glue is compiled
 * unchanged; nothing here is their code.
 */

#ifndef SMLM_FAKE_WAVES_H
#define	SMLM_FAKE_WAVES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The devicetree: three units, all reserved, whose interrupts have their numbers. */
enum { FAKE_UNITS = 3 };
#define	DT_PATH(name)				0
#define	DT_FOREACH_PROP_ELEM(node, property, each)	\
	each(node, property, 0) each(node, property, 1) each(node, property, 2)
#define	DT_PHANDLE_BY_IDX(node, property, n)	n
#define	DT_REG_ADDR(unit)			(&fake_units[unit])
#define	DT_IRQN(unit)				(unit)
#define	DT_IRQ(unit, cell)			1
#define	DT_NODE_HAS_STATUS(node, status)	1
#define	BUILD_ASSERT(condition, text)		static_assert(condition, text)
#define	ARRAY_SIZE(array)			(sizeof(array) / sizeof((array)[0]))

typedef void	fake_isr_t(const void *which);

#define	IRQ_CONNECT(number, priority, isr, which, flags)	\
	fake_connect((number), (isr), (which))
void		fake_connect(uint32_t number, fake_isr_t *isr, const void *which);
void		irq_enable(uint32_t number);
void		irq_disable(uint32_t number);
bool		irq_is_enabled(uint32_t number);
uint32_t	irq_lock(void);
void		irq_unlock(uint32_t before);
#define	SYS_INIT(function, level, priority)			\
	int	fake_waves_init(void) { return (function()); }	\
	static_assert(true, "the semicolon behind it")
int		fake_waves_init(void);

enum { NRF_PWM_CHANNEL_COUNT = 4 };
#define	NRF_PWM_PIN_NOT_CONNECTED	0xffffffffu
typedef uint16_t	nrf_pwm_values_common_t;
typedef struct nrf_pwm_sequence {
	struct {
		const nrf_pwm_values_common_t	*p_common;
	}		values;
	uint16_t	length;
	uint32_t	repeats, end_delay;
} nrf_pwm_sequence_t;
typedef uint32_t	nrf_pwm_clk_t;	/* the steps of a count, as a power of two */
enum { NRF_PWM_MODE_UP, NRF_PWM_LOAD_COMMON, NRF_PWM_STEP_AUTO,
	NRF_PWM_CLK_16MHz = 0,
	NRF_PWM_INT_STOPPED_MASK = 2, NRF_PWM_INT_SEQEND0_MASK = 4,
	NRF_PWM_INT_SEQEND1_MASK = 8,
	NRF_PWM_SHORT_SEQEND0_STOP_MASK = 1, NRF_PWM_SHORT_SEQEND1_STOP_MASK = 2,
	NRF_PWM_SHORT_LOOPSDONE_SEQSTART0_MASK = 4 };
typedef enum {
	NRF_PWM_TASK_SEQSTART0, NRF_PWM_TASK_SEQSTART1, NRF_PWM_TASK_STOP
} nrf_pwm_task_t;
typedef enum {
	NRF_PWM_EVENT_STOPPED, NRF_PWM_EVENT_SEQEND0, NRF_PWM_EVENT_SEQEND1
} nrf_pwm_event_t;

/* The waves' test keeps its units in these; that of lists has one for each in its model. */
typedef struct NRF_PWM_Type {
	bool		enabled;
	bool		runs, stops;
	bool		stopped;	/* its one event */
	uint32_t	interrupts;
	uint32_t	pad;
	uint32_t	divider, top;
	const volatile uint16_t	*next;
	bool		asked;		/* to read the next value */
	uint16_t	value;		/* of the running period */
	uint64_t	began;
} NRF_PWM_Type;

extern NRF_PWM_Type	fake_units[FAKE_UNITS];

void	nrf_pwm_enable(NRF_PWM_Type *pwm);
void	nrf_pwm_disable(NRF_PWM_Type *pwm);
void	nrf_pwm_pins_set(NRF_PWM_Type *pwm, const uint32_t pads[NRF_PWM_CHANNEL_COUNT]);
void	nrf_pwm_pin_set(NRF_PWM_Type *pwm, uint8_t channel, uint32_t pad);
void	nrf_pwm_configure(NRF_PWM_Type *pwm, nrf_pwm_clk_t clock, uint32_t mode,
	    uint16_t top);
void	nrf_pwm_decoder_set(NRF_PWM_Type *pwm, uint32_t load, uint32_t step);
void	nrf_pwm_loop_set(NRF_PWM_Type *pwm, uint16_t times);
void	nrf_pwm_sequence_set(NRF_PWM_Type *pwm, uint8_t which,
	    const nrf_pwm_sequence_t *sequence);
void	nrf_pwm_shorts_set(NRF_PWM_Type *pwm, uint32_t mask);
void	nrf_pwm_int_set(NRF_PWM_Type *pwm, uint32_t mask);
void	nrf_pwm_int_disable(NRF_PWM_Type *pwm, uint32_t mask);
void	nrf_pwm_event_clear(NRF_PWM_Type *pwm, nrf_pwm_event_t event);
bool	nrf_pwm_event_check(const NRF_PWM_Type *pwm, nrf_pwm_event_t event);
void	nrf_pwm_task_trigger(NRF_PWM_Type *pwm, nrf_pwm_task_t task);

#endif /* !SMLM_FAKE_WAVES_H */
