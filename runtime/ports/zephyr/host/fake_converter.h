/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of an nRF52's converter as the glue of its analog inputs calls, for its test on a
 * host (test_voltages.c), which has the converter.  The names are those of Nordic's
 * functions and Zephyr's, so that the glue is compiled unchanged; nothing here is their
 * code.
 */

#ifndef SMLM_FAKE_CONVERTER_H
#define	SMLM_FAKE_CONVERTER_H

#include <stdbool.h>
#include <stdint.h>

#define	DT_NODELABEL(label)			0
#define	DT_REG_ADDR(node)			(&fake_converter)
#define	DT_NODE_HAS_STATUS(node, status)	1
#define	BUILD_ASSERT(condition, text)		static_assert(condition, text)

typedef int16_t	nrf_saadc_value_t;
typedef enum { NRF_SAADC_TASK_START, NRF_SAADC_TASK_SAMPLE, NRF_SAADC_TASK_STOP } nrf_saadc_task_t;
typedef enum { NRF_SAADC_EVENT_STARTED, NRF_SAADC_EVENT_END, NRF_SAADC_EVENT_STOPPED } nrf_saadc_event_t;
typedef enum { NRF_SAADC_INPUT_DISABLED, NRF_SAADC_INPUT_AIN0 } nrf_saadc_input_t;
/* A gain of 1 over the number. */
typedef enum { NRF_SAADC_GAIN1_4 = 4, NRF_SAADC_GAIN1_6 = 6 } nrf_saadc_gain_t;
typedef enum { NRF_SAADC_REFERENCE_INTERNAL, NRF_SAADC_REFERENCE_VDD4 } nrf_saadc_reference_t;
enum { NRF_SAADC_RESISTOR_DISABLED, NRF_SAADC_ACQTIME_10US, NRF_SAADC_MODE_SINGLE_ENDED,
	NRF_SAADC_BURST_DISABLED, NRF_SAADC_RESOLUTION_12BIT, NRF_SAADC_OVERSAMPLE_DISABLED };

typedef struct nrf_saadc_channel_config {
	int			resistor_p, resistor_n;
	nrf_saadc_gain_t	gain;
	nrf_saadc_reference_t	reference;
	int			acq_time, mode, burst;
} nrf_saadc_channel_config_t;

enum { FAKE_STEPS = 3 };	/* a start, a sample and a stop, as the tasks and events have them */

typedef struct NRF_SAADC_Type {
	bool		enabled, started, was_stopped;
	bool		has_resolution, has_oversample, is_single;
	nrf_saadc_channel_config_t	channel;
	uint32_t	input;
	volatile nrf_saadc_value_t	*room;
	bool		events[FAKE_STEPS];
	uint32_t	left[FAKE_STEPS];	/* the looks until the event; 0 is not asked for */
} NRF_SAADC_Type;

extern NRF_SAADC_Type	fake_converter;

void	nrf_saadc_enable(NRF_SAADC_Type *converter);
void	nrf_saadc_disable(NRF_SAADC_Type *converter);
void	nrf_saadc_resolution_set(NRF_SAADC_Type *converter, int resolution);
void	nrf_saadc_oversample_set(NRF_SAADC_Type *converter, int oversample);
void	nrf_saadc_continuous_mode_disable(NRF_SAADC_Type *converter);
void	nrf_saadc_channel_init(NRF_SAADC_Type *converter, uint8_t channel,
	    const nrf_saadc_channel_config_t *config);
void	nrf_saadc_channel_input_set(NRF_SAADC_Type *converter, uint8_t channel,
	    nrf_saadc_input_t input, nrf_saadc_input_t negative);
void	nrf_saadc_buffer_init(NRF_SAADC_Type *converter, nrf_saadc_value_t *room,
	    uint32_t count);
void	nrf_saadc_event_clear(NRF_SAADC_Type *converter, nrf_saadc_event_t event);
bool	nrf_saadc_event_check(NRF_SAADC_Type *converter, nrf_saadc_event_t event);
void	nrf_saadc_task_trigger(NRF_SAADC_Type *converter, nrf_saadc_task_t task);

#endif /* !SMLM_FAKE_CONVERTER_H */
