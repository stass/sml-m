/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What the devicetree of the Bangle.js 2's firmware must be for the board's table. */

#include <zephyr/devicetree.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/dt-bindings/adc/nrf-saadc.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include <nrfx_saadc.h>

#include "board.h"
#include "channel_pad.h"

/*
 * A tick is one of the counter that counts while the chip sleeps: a faster
 * kernel would name times that the counter cannot tell apart.
 */
BUILD_ASSERT(CONFIG_SYS_CLOCK_TICKS_PER_SEC ==
    DT_PROP(DT_NODELABEL(rtc1), clock_frequency), "the kernel's tick");

BUILD_ASSERT(DT_PROP_LEN(DT_PATH(zephyr_user), ports) == 1 &&
    DT_PROP(DT_PHANDLE_BY_IDX(DT_PATH(zephyr_user), ports, 0), port) == 0 &&
    SMLM_ZEPHYR_PADS == 32, "the devicetree's port");

/* The channel holds the backlight's pad low, which is dark, while it makes no wave. */
BUILD_ASSERT(DT_PROP_LEN(DT_PATH(zephyr_user), pwms) ==
    SMLM_ZEPHYR_PWM_OUTPUTS, "the devicetree's PWM channels");
BUILD_ASSERT(CHANNEL_IS(0, SMLM_BANGLEJS2_BACKLIGHT) &&
    !DT_PROP(CHANNEL_GROUP(0), nordic_invert), "the backlight's PWM channel");

/* The converter's channel is the board's table's input, at its scale and time. */
#define	BATTERY							\
	DT_CHILD_BY_UNIT_ADDR_INT(DT_IO_CHANNELS_CTLR_BY_IDX(		\
	DT_PATH(zephyr_user), 0), DT_IO_CHANNELS_INPUT_BY_IDX(		\
	DT_PATH(zephyr_user), 0))
BUILD_ASSERT(DT_PROP_LEN(DT_PATH(zephyr_user), io_channels) ==
    SMLM_ZEPHYR_ANALOG_INPUTS, "the devicetree's analog inputs");
BUILD_ASSERT(DT_PROP(BATTERY, zephyr_input_positive) == NRF_SAADC_AIN1 &&
    SMLM_ZEPHYR_ANALOG_PAD_OF(0) == 3, "the battery's input");
BUILD_ASSERT(DT_STRING_TOKEN(BATTERY, zephyr_reference) == ADC_REF_INTERNAL &&
    DT_STRING_TOKEN(BATTERY, zephyr_gain) == ADC_GAIN_1_2 &&
    SMLM_ZEPHYR_ANALOG_FULL_MV ==
    SMLM_ZEPHYR_ANALOG_DIVIDER * 2 * NRFX_SAADC_REF_INTERNAL_VALUE &&
    DT_PROP(BATTERY, zephyr_resolution) == SMLM_ZEPHYR_ANALOG_BITS,
    "the battery's scale");
BUILD_ASSERT(DT_PROP(BATTERY, zephyr_acquisition_time) ==
    ADC_ACQ_TIME(ADC_ACQ_TIME_MICROSECONDS, 40), "the battery's time");
