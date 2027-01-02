/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The devices of the runners: one for each need of the image, bound to it, so
 * an app runs with as many as it asks for, but for those of Bluetooth and the kept
 * values, which the image's requests bind and check as on a board (runner_bluetooth.h,
 * runner_store.h).  Their
 * driver keeps little and has no clock.  A strip has four pixels, and its frame is
 * on the wire until a call is refused for it.  The strip at RUNNER_PANEL is a panel,
 * which has as many pixels as its line states and is never busy.  A button is pressed
 * or let go behind each of its first five reads or as runner_hands() states, and an
 * operation without a result or an argument asks a probe for its signal.  It prints
 * each call,
 *
 *	S G called DEVICE OPERATION ARGUMENTS = ANSWERS
 *
 * for the device in that place among those of the process in slot S, of
 * generation G, with a number for each argument and for each part of the
 * answer, a number of a signed type with its sign; the devices that lend memory
 * have lines of their own (runner_streams.h).  An output, of a level or of waves, that
 * goes to its end is the line
 *
 *	S 0 left DEVICE END
 *
 * with the name of the end policy that the project file states, which is no act of
 * a process.  The waves that such an output makes are those of a counter of 8 ns,
 * or, in a runner of a port's arithmetic (runner_waves.h of the port), that port's.
 * The loudspeaker, the microphone and the radio for messages have a clock and headers of
 * their own (runner_sound.h, runner_microphone.h, runner_radio.h).
 * The kinds are a release's and those that the differential test of apps declares.
 */

#ifndef SMLM_RUNNER_DEVICES_H
#define SMLM_RUNNER_DEVICES_H

#include <stdbool.h>
#include <stdint.h>

#include "admission.h"
#include "peers.h"
#include "smlmicro.h"

/* Where a project file puts the panel of color LEDs. */
#define	RUNNER_PANEL	"HUB75"

enum { RUNNER_DEVICES = 64, RUNNER_BLUETOOTH_ENTRIES = 2,
	RUNNER_STORE_ENTRIES = 2,
	RUNNER_REQUESTED_ENTRIES = RUNNER_BLUETOOTH_ENTRIES +
	    RUNNER_STORE_ENTRIES,
	RUNNER_PADS = 5 };

typedef struct {
	uint32_t	slot;		/* of the holder */
	uint32_t	place;		/* among the holder's devices */
	uint32_t	serial;		/* the readings so far */
	uint32_t	pixels;		/* of a strip */
	bool		is_panel;	/* a strip that is never busy */
	bool		out;		/* a strip's frame is on the wire, a row
					 * is measured, or memory is lent */
	uint8_t		held[64];	/* what is lent, or the room */
	bool		converts;	/* an SPI part sent a converter's byte */
	bool		tells_screen;	/* a pin that is the color screen's line */
	uint32_t	held_count;
	uint32_t	dropped;	/* bytes lost, or outcomes not taken */
	smlm_ready_t	*ready;
} runner_device_state_t;

typedef struct {
	/*
	 * The bound ones, those that a request may name, and the pads of the SPI
	 * parts and of a line of pulses.
	 */
	smlm_device_t		devices[RUNNER_DEVICES + RUNNER_REQUESTED_ENTRIES +
				    RUNNER_PADS];
	uint32_t		entries[RUNNER_REQUESTED_ENTRIES];
	smlm_board_t		board;
	char			names[RUNNER_DEVICES][12];
	runner_device_state_t	states[RUNNER_DEVICES];
	smlm_ready_t		ready[RUNNER_DEVICES];
	smlm_binding_t		bindings[RUNNER_DEVICES];
	char			fields[RUNNER_DEVICES][64];
	smlm_policy_t		policy;
	uint32_t		need_count;	/* of the image, settings too */
} runner_devices_t;

/*
 * Fills d with a device for each need of the image, and cfg's tables, which it
 * keeps.  False where the image has a need of no kind here, too many, one of
 * a long name, a second line of pulses, or two color screens or two other parts on
 * an SPI bus: the pads here are those of one of each.
 */
bool	runner_devices_of(const smlm_sections_t *sections, runner_devices_t *d,
	    smlm_config_t *cfg);

/*
 * States the hands on the buttons and potentiometers, for a run that plays a program:
 * PLACE:COUNT,COUNT,... for a button at a place among its process's devices,
 * and a slash between two of them.  The counts are of its reads by turns, let
 * go and held, and behind the last it changes once more and stays so.  A
 * button without a hand changes behind each of its first five reads.  For an
 * analog input they are no counts but its readings in turn, from 0 to 65535, of which
 * the last stays; without a hand it goes over its whole way and begins again.  The text
 * is kept.  False where it is not of this form.
 */
bool	runner_hands(const char *text);

/*
 * The generation of the process in the slot, for the lines of what it asks the devices: that
 * of the slots that the record of an app names here at each turn, and 0 in a runner that
 * names none and runs each process once.
 */
uint32_t	runner_generation(uint32_t slot);
void	runner_name_slots(const smlm_process_slot_t *slots);

#endif /* !SMLM_RUNNER_DEVICES_H */
