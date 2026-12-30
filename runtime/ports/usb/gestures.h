/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The gestures of a board that is a USB keyboard, media keys, a mouse or a gamepad,
 * from their acceptance to the report with nothing down, on every port.  A port adds
 * how a report is put at its endpoint and how it learns that the computer has
 * fetched it.
 *
 * A gesture of the first three kinds is whole: a key's tap or a click is accepted with
 * its release, which no program sends and none can leave out.  From the moment that a
 * press is handed to the port, the kind owes a report with nothing down.  Only the
 * computer's fetching of such a report pays the debt, whatever becomes of the
 * program, of its holder or of the computer meanwhile, and the kind accepts nothing
 * before.  A computer that sets the board up anew is owed that report by every kind,
 * since what it still holds down from before is not known here.
 *
 * A gamepad has a state in place of gestures, and the newest takes the place of one
 * that was not yet handed over.  Its holder's end and the computer's sleep leave it
 * owing the state with nothing down, which no newer state replaces.
 *
 * The unit has one endpoint and so one report under way at a time.  It is one state
 * for all kinds, without an address in it, and every function here is a step from one
 * of its states to the next: none waits, calls the port or reads a clock.  The port
 * keeps them from interrupting each other.
 */

#ifndef SMLM_USB_GESTURES_H
#define	SMLM_USB_GESTURES_H

#include <stdbool.h>
#include <stdint.h>

#include "reports.h"

/*
 * What a program's operation is answered.  TAKEN: the computer gets it, unless it
 * sleeps or goes before the gesture's turn.  The other two keep nothing of it.  BUSY:
 * the kind has not done with what came before.  AWAY: no computer has the board set
 * up, or it sleeps, or it was not told of the kind.
 */
typedef enum smlm_usb_answer {
	SMLM_USB_TAKEN,
	SMLM_USB_BUSY,
	SMLM_USB_AWAY
} smlm_usb_answer_t;

/* A gamepad's state: two sticks, each axis from -SMLM_USB_FAR to that, and a bit for
   each button that is down. */
typedef struct smlm_usb_gamepad {
	int8_t		left_right;	/* the left stick, to the right */
	int8_t		left_down;
	int8_t		right_right;
	int8_t		right_down;
	uint16_t	buttons;
} smlm_usb_gamepad_t;

/* The bytes of a report behind its number, four in front and two, the first of each
   the low byte of its word. */
typedef struct smlm_usb_body {
	uint32_t	front;
	uint32_t	back;
} smlm_usb_body_t;

/*
 * The state of one kind: the report that waits to be handed over, where waiting is
 * set, and the one that the computer fetched last.  owes: a report with nothing down
 * is to be handed over, or was and is not yet fetched.
 */
typedef struct smlm_usb_gesture {
	smlm_usb_body_t	wanted;
	smlm_usb_body_t	fetched;
	bool		waiting;
	bool		owes;
} smlm_usb_gesture_t;

/*
 * The unit.  Cleared, it is a board that no computer has set up, with no kind.
 * Where handed is set, the endpoint holds the report under_way of the kind
 * at_endpoint.
 */
typedef struct smlm_usb_gestures {
	smlm_usb_gesture_t kinds[SMLM_USB_KINDS];
	smlm_usb_body_t	under_way;
	uint8_t		at_endpoint;
	uint8_t		turn;		/* the kind that is looked at first */
	uint8_t		attached;	/* a set of kinds */
	bool		handed;
	bool		set_up;
	bool		asleep;
} smlm_usb_gestures_t;

/*
 * The program's side.  A key, a held set, a media key or a button that its kind does not
 * declare is taken and sends nothing.  A movement is cut to SMLM_USB_FAR in each
 * direction.
 */
smlm_usb_answer_t	smlm_usb_tap_key(smlm_usb_gestures_t *usb,
			    uint32_t held, uint32_t key);
smlm_usb_answer_t	smlm_usb_tap_media_key(smlm_usb_gestures_t *usb,
			    uint32_t key);
smlm_usb_answer_t	smlm_usb_click(smlm_usb_gestures_t *usb,
			    uint32_t button);
smlm_usb_answer_t	smlm_usb_move(smlm_usb_gestures_t *usb,
			    int32_t right, int32_t down, int32_t up);
smlm_usb_answer_t	smlm_usb_set_gamepad(smlm_usb_gestures_t *usb,
			    const smlm_usb_gamepad_t *state);

/*
 * The engine's side.  A kind is attached as an engine configures the device that an app
 * holds, before the board attaches to the bus.  The end of its holder lets a gesture
 * run out, and leaves the next holder BUSY until nothing of the last one is down.
 */
void	smlm_usb_attach(smlm_usb_gestures_t *usb, smlm_usb_kind_t kind);
void	smlm_usb_end(smlm_usb_gestures_t *usb, smlm_usb_kind_t kind);

/*
 * The computer's side.  gone: a reset of the bus, a cable that is pulled or a
 * configuration given up.  set_up: a configuration chosen, also one chosen again.
 * With either the endpoint holds no report any more, which the port sees to before it
 * calls.  A cable that the port cannot see is a computer that sleeps, until another
 * resets the bus.
 *
 * What was not handed over when the computer falls asleep or goes is dropped.
 */
void	smlm_usb_gone(smlm_usb_gestures_t *usb);
void	smlm_usb_set_up(smlm_usb_gestures_t *usb);
void	smlm_usb_sleeps(smlm_usb_gestures_t *usb);
void	smlm_usb_wakes(smlm_usb_gestures_t *usb);

/*
 * The endpoint's side.  hand writes the report to put at the endpoint and answers its
 * bytes, or 0 where there is none or one is still there.  The port calls it behind
 * every other step.  fetched says that the computer has the report that is at the
 * endpoint, once for each.
 */
uint32_t	smlm_usb_hand(smlm_usb_gestures_t *usb,
		    uint8_t report[static SMLM_USB_REPORT_MOST]);
void		smlm_usb_fetched(smlm_usb_gestures_t *usb);

/* Whether a report is at the endpoint, so that the port has to look for its end. */
bool	smlm_usb_under_way(const smlm_usb_gestures_t *usb);

/* What an operation of the kind would be answered now.  A holder's watch is signaled
   once this is TAKEN again. */
smlm_usb_answer_t	smlm_usb_answer(const smlm_usb_gestures_t *usb,
			    smlm_usb_kind_t kind);

/*
 * The report of a number that the computer fetched last, for one that asks for it by
 * a control request; a mouse's without its movement, which would be made twice.  The
 * number is the computer's, whatever it is.  It answers the bytes of the report, or 0
 * where no kind that is attached has the number.
 */
uint32_t	smlm_usb_last_report(const smlm_usb_gestures_t *usb,
		    uint32_t number,
		    uint8_t report[static SMLM_USB_REPORT_MOST]);

#endif /* !SMLM_USB_GESTURES_H */
