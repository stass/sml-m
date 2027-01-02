/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of an nRF52's converter, its pads and its wires from an event to a task as the glue
 * of a microphone calls, for its test on a host (test_microphone.c), which has them.  The
 * names are those of Nordic's functions and Zephyr's, so that the glue is compiled
 * unchanged; nothing here is their code.
 */

#ifndef SMLM_FAKE_MICROPHONE_H
#define	SMLM_FAKE_MICROPHONE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define	DT_NODELABEL(label)			0
#define	DT_REG_ADDR(node)			(&fake_microphone)
#define	DT_IRQN(node)				7
#define	DT_IRQ(node, cell)			1
#define	DT_NODE_HAS_STATUS(node, status)	1
#define	BUILD_ASSERT(condition, text)		static_assert(condition, text)
#define	ARG_UNUSED(argument)			((void)(argument))

#define	IRQ_CONNECT(number, priority, isr, which, flags)	\
	fake_connect((number), (isr))
void		fake_connect(uint32_t number, void (*isr)(const void *));
void		irq_enable(uint32_t number);
uint32_t	irq_lock(void);
void		irq_unlock(uint32_t before);
[[noreturn]] void	k_panic(void);
#define	SYS_INIT(function, level, priority)				\
	int	fake_microphone_init(void) { return (function()); }	\
	static_assert(true, "the semicolon behind it")
int		fake_microphone_init(void);

enum { NRF_GPIO_PIN_DIR_OUTPUT, NRF_GPIO_PIN_INPUT_DISCONNECT, NRF_GPIO_PIN_NOPULL,
	NRF_GPIO_PIN_H0H1, NRF_GPIO_PIN_NOSENSE };
void	nrf_gpio_cfg_default(uint32_t pad);
void	nrf_gpio_pin_write(uint32_t pad, uint32_t value);
void	nrf_gpio_cfg(uint32_t pad, int direction, int input, int pull, int drive, int sense);

typedef uint32_t	nrfx_gppi_handle_t;
int	nrfx_gppi_conn_alloc(uint32_t event, uint32_t task, nrfx_gppi_handle_t *handle);
void	nrfx_gppi_conn_enable(nrfx_gppi_handle_t handle);
void	nrfx_gppi_conn_disable(nrfx_gppi_handle_t handle);

typedef int16_t	nrf_saadc_value_t;
typedef enum { NRF_SAADC_TASK_START, NRF_SAADC_TASK_SAMPLE, NRF_SAADC_TASK_STOP } nrf_saadc_task_t;
typedef enum { NRF_SAADC_EVENT_STARTED, NRF_SAADC_EVENT_END, NRF_SAADC_EVENT_STOPPED,
	FAKE_EVENTS } nrf_saadc_event_t;
typedef enum { NRF_SAADC_INPUT_DISABLED, NRF_SAADC_INPUT_AIN0 } nrf_saadc_input_t;
enum { NRF_SAADC_RESISTOR_DISABLED, NRF_SAADC_GAIN4, NRF_SAADC_REFERENCE_VDD4,
	NRF_SAADC_ACQTIME_3US, NRF_SAADC_MODE_SINGLE_ENDED, NRF_SAADC_BURST_DISABLED,
	NRF_SAADC_RESOLUTION_14BIT, NRF_SAADC_OVERSAMPLE_8X, NRF_SAADC_INT_END };

typedef struct nrf_saadc_channel_config {
	int	resistor_p, resistor_n, gain, reference, acq_time, mode, burst;
} nrf_saadc_channel_config_t;

typedef struct NRF_SAADC_Type {
	bool		enabled, runs;
	int		resolution, oversample;
	uint16_t	clocks;		/* of its timer, to a sample */
	nrf_saadc_channel_config_t	channel;
	uint32_t	input;
	bool		tells;		/* an interrupt for the end of a run */
	bool		events[FAKE_EVENTS];
	uint32_t	starts_in, stops_in;	/* looks, of a step that is under way */
	/* What it was handed, which a start takes, and what it fills. */
	nrf_saadc_value_t	*handed, *room;
	uint32_t	handed_count, count, filled;
} NRF_SAADC_Type;

extern NRF_SAADC_Type	fake_microphone;

void	nrf_saadc_enable(NRF_SAADC_Type *converter);
void	nrf_saadc_disable(NRF_SAADC_Type *converter);
void	nrf_saadc_resolution_set(NRF_SAADC_Type *converter, int resolution);
void	nrf_saadc_oversample_set(NRF_SAADC_Type *converter, int oversample);
void	nrf_saadc_continuous_mode_enable(NRF_SAADC_Type *converter, uint16_t clocks);
void	nrf_saadc_channel_init(NRF_SAADC_Type *converter, uint8_t channel,
	    const nrf_saadc_channel_config_t *config);
void	nrf_saadc_channel_input_set(NRF_SAADC_Type *converter, uint8_t channel,
	    nrf_saadc_input_t input, nrf_saadc_input_t negative);
void	nrf_saadc_buffer_init(NRF_SAADC_Type *converter, nrf_saadc_value_t *room,
	    uint32_t count);
void	nrf_saadc_int_enable(NRF_SAADC_Type *converter, uint32_t mask);
void	nrf_saadc_int_disable(NRF_SAADC_Type *converter, uint32_t mask);
void	nrf_saadc_event_clear(NRF_SAADC_Type *converter, nrf_saadc_event_t event);
bool	nrf_saadc_event_check(NRF_SAADC_Type *converter, nrf_saadc_event_t event);
void	nrf_saadc_task_trigger(NRF_SAADC_Type *converter, nrf_saadc_task_t task);
uint32_t	nrf_saadc_event_address_get(NRF_SAADC_Type *converter, nrf_saadc_event_t event);
uint32_t	nrf_saadc_task_address_get(NRF_SAADC_Type *converter, nrf_saadc_task_t task);

#endif /* !SMLM_FAKE_MICROPHONE_H */
