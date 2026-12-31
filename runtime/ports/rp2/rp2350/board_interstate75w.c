/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the Pimoroni Interstate 75 W with an RP2350, from the lists of what it
 * has (interstate75w_contacts.h): the two lines of its I2C connector, each as an output
 * pin and as an input pin; its three buttons; and LED, the board's color LED.
 *
 * BOOT also takes the chip into its loader at a reset, so its pin is held as that of
 * every such button: an input with its pull up alone.
 *
 * Left out: GPIO 0 to 13, the lines of the socket for a panel, which the start holds
 * dark; and the radio's, GPIO 23, 24, 25 and 29, at rest from the start on.
 *
 * With SMLM_READY_PANEL, a test build, the panel is in the table too: HUB75, a strip of
 * 2,048 pixels on all the lines of its socket.
 */

#include "board.h"
#include "interstate75w_contacts.h"
#ifdef SMLM_READY_PANEL
#include "panel.h"
#endif

SMLM_RP2_BOARD_ON(RP2350);

#define	CONNECTOR	SMLM_INTERSTATE75W_CONNECTOR
#define	SERIAL_WRITERS	SMLM_INTERSTATE75W_SERIAL_WRITERS
#define	SERIAL_READERS	SMLM_INTERSTATE75W_SERIAL_READERS
#define	BUTTONS		SMLM_INTERSTATE75W_BUTTONS
#define	BOOT		SMLM_INTERSTATE75W_BOOT

#define	OWN_LED_UNIT(id, printed, pad)	SMLM_RP2_OWN_LED_UNIT(UNIT_##id, pad)
#define	OWN_LED_ENTRY(id, printed, pad)	\
	SMLM_RP2_OWN_LED_ENTRY(UNIT_##id, printed, pad)
#define	PANEL_ENTRY(id, printed, pad)	\
	SMLM_HUB75_ENTRY(UNIT_##id, printed, pad, panel)

enum {
	CONNECTOR(SMLM_PIN_NUMBER)
	CONNECTOR(SMLM_INPUT_NUMBER)
	SERIAL_WRITERS(SMLM_RP2_SERIAL_NUMBER)
	SERIAL_READERS(SMLM_RP2_SERIAL_NUMBER)
	BUTTONS(SMLM_INPUT_NUMBER)
	BOOT(SMLM_INPUT_NUMBER)
	SMLM_RP2_RECORDER_NUMBER
	UNIT_LED,
	UNIT_PANEL
};

SMLM_RP2_OWN_LED_GENERATOR;

#ifdef SMLM_READY_PANEL
SMLM_RP2350_OWN_PANEL(panel);

/*
 * A feed is a look at the panel's list that finds it well, and there is none between two
 * looks.  A list that stood still has left rows lit, so it ends in the forced reset, which
 * turns the panel dark.  The loop sleeps for a second at the most, so two looks are at most
 * a quarter of the watchdog's limit apart; and LOOK_US is far longer than a refresh.
 */
bool
smlm_rp2350_panel_feeds(uint64_t now)
{
	enum { LOOK_US = SMLM_RP2_TICK_HZ };
	static uint64_t looked;

	if (now - looked < LOOK_US)
		return (false);
	looked = now;
	if (!smlm_hub75_look(&panel_panel))
		smlm_rp2_force_reset();
	return (true);
}
#endif

static const smlm_unit_t units[] = {
	CONNECTOR(SMLM_PIN_UNIT)
	CONNECTOR(SMLM_INPUT_UNIT)
	SERIAL_WRITERS(SMLM_RP2_WRITER_UNIT)
	SERIAL_READERS(SMLM_RP2_READER_UNIT)
	BUTTONS(SMLM_INPUT_UNIT)
	BOOT(SMLM_INPUT_UNIT)
	SMLM_RP2_RECORDER_UNIT
	SMLM_INTERSTATE75W_LED(OWN_LED_UNIT)
#ifdef SMLM_READY_PANEL
	SMLM_PANEL_SOCKET_UNIT(UNIT_PANEL)
#endif
};

static const smlm_device_t devices[] = {
	CONNECTOR(SMLM_PIN_ENTRY)
	CONNECTOR(SMLM_INPUT_ENTRY)
	SERIAL_WRITERS(SMLM_RP2_WRITER_ENTRY)
	SERIAL_READERS(SMLM_RP2_READER_ENTRY)
	BUTTONS(SMLM_INPUT_ENTRY)
	BOOT(SMLM_RP2_BUTTON_ENTRY)
	SMLM_RP2_RECORDER_ENTRY
	SMLM_INTERSTATE75W_LED(OWN_LED_ENTRY)
#ifdef SMLM_READY_PANEL
	SMLM_INTERSTATE75W_PANEL(PANEL_ENTRY)
#endif
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units), .pin_count = SMLM_RP2_PIN_COUNT
};
