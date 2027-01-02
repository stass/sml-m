/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The board of the test of messages between two boards (test_message_pad.h). */

#include <hal/nrf_gpio.h>
#ifdef CONFIG_SOC_SERIES_NRF54L
#include <hal/nrf_timer.h>
#endif
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>

#include "smlm_zephyr.h"
#include "test_message_pad.h"

static const struct device *const console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET(DT_ALIAS(sw0), gpios);

/* ---- the light ---- */

#ifdef CONFIG_BOARD_BBC_MICROBIT_V2
enum { ROWS = 5, COLUMNS = 5 };

/* From the top, and from the left. */
static const uint8_t rows[ROWS] = { 21, 22, 15, 24, 19 };
static const uint8_t columns[COLUMNS] = { 28, 11, 31, 32 + 5, 30 };

/* The leftmost LED is the highest of five bits. */
static const uint8_t pictures[][ROWS] = {
	[SMLM_TEST_DARK] = { 0 },
	[SMLM_TEST_SENT] = { 0x00, 0x0A, 0x0E, 0x04, 0x00 },
	[SMLM_TEST_HEARD] = { 0x0A, 0x1F, 0x1F, 0x0E, 0x04 },
};

static void
light_ready(void)
{
	for (uint32_t i = 0; i < ROWS; i++)
		nrf_gpio_cfg(rows[i], NRF_GPIO_PIN_DIR_OUTPUT,
		    NRF_GPIO_PIN_INPUT_DISCONNECT, NRF_GPIO_PIN_NOPULL,
		    NRF_GPIO_PIN_S0H1, NRF_GPIO_PIN_NOSENSE);
	for (uint32_t i = 0; i < COLUMNS; i++)
		nrf_gpio_cfg_output(columns[i]);
}

/* An LED is lit while its row is high and its column low. */
void
smlm_test_show(smlm_test_light_t light)
{
	static uint32_t row;

	nrf_gpio_pin_clear(rows[row]);
	row = (row + 1) % ROWS;
	for (uint32_t i = 0; i < COLUMNS; i++)
		nrf_gpio_pin_write(columns[i],
		    (pictures[light][row] >> (COLUMNS - 1 - i) & 1) == 0);
	nrf_gpio_pin_set(rows[row]);
}
#else
static const struct gpio_dt_spec sent = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static const struct gpio_dt_spec heard = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);

static void
light_ready(void)
{
	(void)gpio_pin_configure_dt(&sent, GPIO_OUTPUT_INACTIVE);
	(void)gpio_pin_configure_dt(&heard, GPIO_OUTPUT_INACTIVE);
}

void
smlm_test_show(smlm_test_light_t light)
{
	(void)gpio_pin_set_dt(&sent, light == SMLM_TEST_SENT);
	(void)gpio_pin_set_dt(&heard, light == SMLM_TEST_HEARD);
}
#endif

/* ---- the button and the ticks ---- */

/*
 * The processor's own counter, which stands still on the nRF54L15: a timer of the
 * chip's there, whose clock is its fastest.
 */
#ifdef CONFIG_SOC_SERIES_NRF54L
#define	TICKS		NRF_TIMER20
#define	TICKS_IN_US	16

static void
ticks_ready(void)
{
	nrf_timer_mode_set(TICKS, NRF_TIMER_MODE_TIMER);
	nrf_timer_bit_width_set(TICKS, NRF_TIMER_BIT_WIDTH_32);
	nrf_timer_prescaler_set(TICKS, 0);
	nrf_timer_task_trigger(TICKS, NRF_TIMER_TASK_START);
}

uint32_t
smlm_test_ticks(void)
{
	nrf_timer_task_trigger(TICKS, NRF_TIMER_TASK_CAPTURE0);
	return (nrf_timer_cc_get(TICKS, NRF_TIMER_CC_CHANNEL0));
}
#else
#define	TICKS_IN_US	64

static void
ticks_ready(void)
{
	CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	DWT->CYCCNT = 0;
	DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

uint32_t
smlm_test_ticks(void)
{
	return (DWT->CYCCNT);
}
#endif

uint32_t
smlm_test_ticks_in_us(void)
{
	return (TICKS_IN_US);
}

void
smlm_test_pad_ready(void)
{
	(void)gpio_pin_configure_dt(&button, GPIO_INPUT);
	light_ready();
	ticks_ready();
}

bool
smlm_test_button_down(void)
{
	return (gpio_pin_get_dt(&button) > 0);
}

/* ---- the console ---- */

enum {
	KEPT = 2048,
	AT_ONCE = 6,		/* bytes, half a millisecond at 115,200 baud */
};

static char said[KEPT];
static uint32_t put, gone;
static bool at_once;

/* What finds no room is dropped, so a console that nobody reads holds nobody up. */
void
smlm_zephyr_put(char byte)
{
	if (at_once)
		uart_poll_out(console, (unsigned char)byte);
	else if (put - gone < KEPT)
		said[put++ % KEPT] = byte;
}

void
smlm_test_say_some(void)
{
	for (uint32_t i = 0; i < AT_ONCE && gone != put; i++)
		uart_poll_out(console, (unsigned char)said[gone++ % KEPT]);
}

void
smlm_test_say_at_once(void)
{
	while (gone != put)
		uart_poll_out(console, (unsigned char)said[gone++ % KEPT]);
	at_once = true;
}

int32_t
smlm_test_typed(void)
{
	unsigned char byte;

	return (uart_poll_in(console, &byte) == 0 ? byte : -1);
}
