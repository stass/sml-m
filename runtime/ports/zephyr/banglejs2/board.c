/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the Bangle.js 2 under Zephyr.  A part has the name that its maker's
 * programmers give it, or CircuitPython's.
 *
 * The button joins its pad to ground, and a pad joins to ground while the watch
 * charges; both have the pull up alone.  The watchdog is fed only while the button's
 * pad is an input with its pull up, so its entry admits nothing else, it is no output,
 * and an end leaves the pad as it is.
 *
 * The motor and the backlight are off behind every end, so neither admits the ends that
 * would leave it on.  The motor's pad is an output throughout, driven low where another
 * board's would be let go: a pad that floats could run it, and the firmware runs it too,
 * to answer a hold of the button.  The backlight is a level or a wave, both by the PWM
 * channel that the devicetree gives its pad, which holds it low while it makes no wave.
 *
 * The battery is seen through the divider before the converter's input.  The chip's
 * temperature is no pad's, nor is the radio.
 *
 * Left out, and so out of a program's reach: the pads of the screen, the flash beside
 * the chip, the sensors, the debugger, the antenna, the reset and the crystal.
 *
 * Seeds: SMLM_ZEPHYR_SEED_PAD_BESIDE has the charging sign at a wrong pad, and
 * SMLM_ZEPHYR_SEED_MOTOR_RUNS_ON forgets the motor at an end.
 */

#include "analog.h"
#include "board.h"
#include "board_radio.h"
#include "input.h"
#include "pins.h"
#include "pwm.h"
#include "temperature.h"

#define	LIGHTS(ROW)	ROW(BACKLIGHT, "BACKLIGHT", SMLM_BANGLEJS2_BACKLIGHT)
#define	MOTORS(ROW)	ROW(VIBRATE, "VIBRATE", SMLM_BANGLEJS2_MOTOR)
#define	OUTPUTS(ROW)	LIGHTS(ROW)	MOTORS(ROW)
#ifdef SMLM_ZEPHYR_SEED_PAD_BESIDE
#define	SIGN	(SMLM_ZEPHYR_CHARGING + 2)
#else
#define	SIGN	SMLM_ZEPHYR_CHARGING
#endif
#define	INPUTS(ROW)	\
	ROW(BTN, "BTN", SMLM_BANGLEJS2_BUTTON)	\
	ROW(CHARGING, "CHARGING", SIGN)
#define	ANALOG(ROW)	ROW(BATTERY, "BATTERY", 0)

const uint32_t smlm_analog_full_scale = SMLM_ZEPHYR_ANALOG_FULL_MV * 1000;

/* ---- the ends that leave a part off ------------------------------------- */

static const uint8_t level_off[] = {
	SMLM_KINDS_END_Pin_output_low, SMLM_KINDS_END_Pin_output_release,
};

static const uint8_t wave_off[] = {
	SMLM_KINDS_END_Pwm_output_low, SMLM_KINDS_END_Pwm_output_release,
};

static void
motor_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	(void)state;
	(void)ready;
	(void)storage;
	(void)parameters;
	(void)strings;
	(void)end;
	smlm_pin_drive(SMLM_BANGLEJS2_MOTOR, false);
}

static void
motor_reset(void *state, uint32_t end)
{
	(void)state;
	(void)end;
#ifndef SMLM_ZEPHYR_SEED_MOTOR_RUNS_ON
	smlm_pin_drive(SMLM_BANGLEJS2_MOTOR, false);
#endif
}

/* ---- the table ---------------------------------------------------------- */

#define	LEVEL_ENTRY(id, printed, pin, begin, ended)			\
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Pin_output],	\
	    .calls = smlm_pin_calls, .reset = (ended),			\
	    .state = SMLM_NUMBER_STATE(SMLM_PIN_CHECKED(pin)),		\
	    .configure = (begin), .name = (printed), .ends = level_off,	\
	    .end_count = SMLM_PIN_COUNT(level_off),			\
	    .unit = SMLM_PIN_UNIT_##id, .places = 1 },
#define	LIGHT_ENTRY(id, printed, pin)					\
	LEVEL_ENTRY(id, printed, pin, smlm_pin_configure, smlm_pin_reset)
#define	MOTOR_ENTRY(id, printed, pin)					\
	LEVEL_ENTRY(id, printed, pin, motor_configure, motor_reset)

#define	WAVE_ENTRY(id, printed, pad)					\
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Pwm_output],	\
	    .calls = smlm_pwm_calls, .reset = smlm_pwm_reset,		\
	    .state = SMLM_NUMBER_STATE(SMLM_PIN_CHECKED(pad)),		\
	    .configure = smlm_pwm_configure, .name = (printed),		\
	    .ends = wave_off, .end_count = SMLM_PIN_COUNT(wave_off),	\
	    .unit = SMLM_PWM_UNIT_##id, .places = 1 },

#define	PULLED_UP_ENTRY(id, printed, pin)				\
	SMLM_INPUT_ENTRY_OF(SMLM_INPUT_UNIT_##id, printed, pin,		\
	    smlm_input_pull_up, &smlm_input_ready[pin])

#define	ANALOG_UNIT(id, printed, input)					\
	[SMLM_ANALOG_UNIT_##id] = {					\
	    .pins = (const uint16_t[]){ SMLM_ZEPHYR_ANALOG_PAD_OF(input) }, \
	    .pin_count = 1 },

enum {
	OUTPUTS(SMLM_PIN_NUMBER)
	LIGHTS(SMLM_PWM_NUMBER)
	INPUTS(SMLM_INPUT_NUMBER)
	ANALOG(SMLM_ANALOG_NUMBER)
	THERMOMETER,
	RADIO
};

static const smlm_unit_t units[] = {
	OUTPUTS(SMLM_PIN_UNIT)
	LIGHTS(SMLM_ZEPHYR_PWM_UNIT)
	INPUTS(SMLM_INPUT_UNIT)
	ANALOG(ANALOG_UNIT)
	[THERMOMETER] = { .pin_count = 0 },
	[RADIO] = SMLM_ZEPHYR_RADIO_UNIT,
};

static const smlm_device_t devices[] = {
	LIGHTS(LIGHT_ENTRY)
	MOTORS(MOTOR_ENTRY)
	LIGHTS(WAVE_ENTRY)
	INPUTS(PULLED_UP_ENTRY)
	ANALOG(SMLM_ANALOG_ENTRY)
	SMLM_TEMPERATURE_ENTRY(THERMOMETER, SMLM_ZEPHYR_TEMPERATURE_PLACE)
	SMLM_ZEPHYR_RADIO_ENTRIES(RADIO)
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units),
	.pin_count = SMLM_ZEPHYR_FIRST_COUNTER + SMLM_ZEPHYR_PWM_OUTPUTS
};
