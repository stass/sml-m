/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The steps of the gestures.  A debt begins where a press is handed over
 * (smlm_usb_hand) or where the unit itself wants nothing down (owe).  It ends where an
 * empty report was fetched (smlm_usb_fetched).  A reset of the bus drops every debt
 * with the rest, and the next set up owes them all again.
 */

#include <stdbool.h>
#include <stdint.h>

#include "gestures.h"

/* The body of a report with nothing down. */
static const smlm_usb_body_t nothing = { 0, 0 };

static const uint8_t body_bytes[SMLM_USB_KINDS] = {
	[SMLM_USB_KEYBOARD] = SMLM_USB_KEYBOARD_BYTES,
	[SMLM_USB_MEDIA_KEYS] = SMLM_USB_MEDIA_KEYS_BYTES,
	[SMLM_USB_MOUSE] = SMLM_USB_MOUSE_BYTES,
	[SMLM_USB_GAMEPAD] = SMLM_USB_GAMEPAD_BYTES,
};

/* The first byte of a mouse's report has its buttons, and the rest the movement. */
#define	MOUSE_BUTTONS	0xffu

/* Four bytes of a report as the word that they are kept in. */
static uint32_t
word(uint32_t first, uint32_t second, uint32_t third, uint32_t fourth)
{
	return (first | second << 8 | third << 16 | fourth << 24);
}

static bool
is_empty(const smlm_usb_body_t *body)
{
	return ((body->front | body->back) == 0);
}

/*
 * Whether the computer has to be told that what the report has down is up again.  A
 * mouse's movement leaves nothing down, and a gamepad's state is its holder's to
 * change.
 */
static bool
is_press(smlm_usb_kind_t kind, const smlm_usb_body_t *body)
{
	switch (kind) {
	case SMLM_USB_MOUSE:
		return ((body->front & MOUSE_BUTTONS) != 0);
	case SMLM_USB_GAMEPAD:
		return (false);
	case SMLM_USB_KEYBOARD:
	case SMLM_USB_MEDIA_KEYS:
	case SMLM_USB_KINDS:
		break;
	}
	return (!is_empty(body));
}

/* The kind wants nothing down at the computer, in place of what waits. */
static void
owe(smlm_usb_gestures_t *usb, smlm_usb_kind_t kind)
{
	if ((usb->attached & SMLM_USB_SET(kind)) == 0)
		return;
	usb->kinds[kind].waiting = false;
	usb->kinds[kind].owes = true;
}

static uint32_t
write_report(smlm_usb_kind_t kind, const smlm_usb_body_t *body,
    uint8_t report[static SMLM_USB_REPORT_MOST])
{
	const uint32_t count = body_bytes[kind];

	report[0] = (uint8_t)SMLM_USB_REPORT_NUMBER(kind);
	for (uint32_t i = 0; i < count; i++)
		report[1 + i] = (uint8_t)((i < 4 ? body->front : body->back) >>
		    8 * (i % 4));
	return (1 + count);
}

/* The program's side. */

smlm_usb_answer_t
smlm_usb_answer(const smlm_usb_gestures_t *usb, smlm_usb_kind_t kind)
{
	const smlm_usb_gesture_t *gesture = &usb->kinds[kind];

	if (!usb->set_up || usb->asleep ||
	    (usb->attached & SMLM_USB_SET(kind)) == 0)
		return (SMLM_USB_AWAY);
	if (gesture->owes)
		return (SMLM_USB_BUSY);
	/* A gamepad's newer state takes the place of the older. */
	if (kind == SMLM_USB_GAMEPAD)
		return (SMLM_USB_TAKEN);
	if (gesture->waiting || (usb->handed && usb->at_endpoint == kind))
		return (SMLM_USB_BUSY);
	return (SMLM_USB_TAKEN);
}

/* Accepts the report as the kind's next, where declared says that there is one. */
static smlm_usb_answer_t
offer(smlm_usb_gestures_t *usb, smlm_usb_kind_t kind, bool declared,
    const smlm_usb_body_t *body)
{
	const smlm_usb_answer_t answer = smlm_usb_answer(usb, kind);

	if (answer == SMLM_USB_TAKEN && declared) {
		usb->kinds[kind].wanted = *body;
		usb->kinds[kind].waiting = true;
	}
	return (answer);
}

smlm_usb_answer_t
smlm_usb_tap_key(smlm_usb_gestures_t *usb, uint32_t held, uint32_t key)
{
	const smlm_usb_body_t body = { word(held, key, 0, 0), 0 };

	return (offer(usb, SMLM_USB_KEYBOARD, held <= SMLM_USB_HELD_ALL &&
	    key >= SMLM_USB_KEY_FIRST && key <= SMLM_USB_KEY_LAST, &body));
}

smlm_usb_answer_t
smlm_usb_tap_media_key(smlm_usb_gestures_t *usb, uint32_t key)
{
	const bool declared = key < SMLM_USB_MEDIA_KEY_COUNT;
	const smlm_usb_body_t body = { declared ? 1u << key : 0, 0 };

	return (offer(usb, SMLM_USB_MEDIA_KEYS, declared, &body));
}

smlm_usb_answer_t
smlm_usb_click(smlm_usb_gestures_t *usb, uint32_t button)
{
	const bool declared = button < SMLM_USB_BUTTON_COUNT;
	const smlm_usb_body_t body = { declared ? 1u << button : 0, 0 };

	return (offer(usb, SMLM_USB_MOUSE, declared, &body));
}

/* The distance as a report's signed byte. */
static uint8_t
cut(int32_t distance)
{
	if (distance > SMLM_USB_FAR)
		distance = SMLM_USB_FAR;
	if (distance < -SMLM_USB_FAR)
		distance = -SMLM_USB_FAR;
	return ((uint8_t)distance);
}

smlm_usb_answer_t
smlm_usb_move(smlm_usb_gestures_t *usb, int32_t right, int32_t down, int32_t up)
{
	const smlm_usb_body_t body = {
	    word(0, cut(right), cut(down), cut(up)), 0 };

	return (offer(usb, SMLM_USB_MOUSE, true, &body));
}

smlm_usb_answer_t
smlm_usb_set_gamepad(smlm_usb_gestures_t *usb, const smlm_usb_gamepad_t *state)
{
	const smlm_usb_body_t body = {
		word(cut(state->left_right), cut(state->left_down),
		    cut(state->right_right), cut(state->right_down)),
		state->buttons
	};

#ifdef SMLM_USB_SEED_STATE_BEFORE_THE_END
	/* The seed: a next holder's state goes before the empty one of an end. */
	usb->kinds[SMLM_USB_GAMEPAD].owes = false;
#endif
	return (offer(usb, SMLM_USB_GAMEPAD, true, &body));
}

/* The engine's side. */

void
smlm_usb_attach(smlm_usb_gestures_t *usb, smlm_usb_kind_t kind)
{
	usb->attached |= (uint8_t)SMLM_USB_SET(kind);
}

void
smlm_usb_end(smlm_usb_gestures_t *usb, smlm_usb_kind_t kind)
{
	/* A gesture has its release behind it, and goes on to it. */
	if (kind == SMLM_USB_GAMEPAD)
		owe(usb, kind);
}

/* The computer's side. */

void
smlm_usb_gone(smlm_usb_gestures_t *usb)
{
	/* The set of kinds stands until the board starts again. */
	*usb = (smlm_usb_gestures_t){ .attached = usb->attached };
}

void
smlm_usb_set_up(smlm_usb_gestures_t *usb)
{
	smlm_usb_gone(usb);
	usb->set_up = true;
#ifndef SMLM_USB_SEED_NOTHING_OWED_AT_FIRST
	/* Left out by a seeded fault: the empty report that comes first. */
	for (uint32_t kind = 0; kind < SMLM_USB_KINDS; kind++)
		owe(usb, kind);
#endif
}

void
smlm_usb_sleeps(smlm_usb_gestures_t *usb)
{
	usb->asleep = true;
#ifndef SMLM_USB_SEED_KEPT_OVER_SLEEP
	/* Left out by a seeded fault: what waits is dropped. */
	for (uint32_t kind = 0; kind < SMLM_USB_KINDS; kind++)
		usb->kinds[kind].waiting = false;
#endif
	/*
	 * Its holder is told that the computer is away, and cannot let go of what
	 * is down.
	 */
	owe(usb, SMLM_USB_GAMEPAD);
#ifdef SMLM_USB_SEED_RELEASE_DROPPED
	/* The seed: a sleep ends the debt of a key. */
	usb->kinds[SMLM_USB_KEYBOARD].owes = false;
#endif
}

void
smlm_usb_wakes(smlm_usb_gestures_t *usb)
{
	usb->asleep = false;
}

/* The endpoint's side. */

uint32_t
smlm_usb_hand(smlm_usb_gestures_t *usb,
    uint8_t report[static SMLM_USB_REPORT_MOST])
{
	if (!usb->set_up)
		return (0);
#ifndef SMLM_USB_SEED_RELEASE_BEFORE_THE_FETCH
	/* Left out by a seeded fault: a release waits until its press was fetched. */
	if (usb->handed)
		return (0);
#endif
	for (uint32_t i = 0; i < SMLM_USB_KINDS; i++) {
		const smlm_usb_kind_t kind = (usb->turn + i) % SMLM_USB_KINDS;
		smlm_usb_gesture_t *gesture = &usb->kinds[kind];
		bool owes = gesture->owes;

#ifdef SMLM_USB_SEED_RELEASE_LEFT
		/* The seed: a release goes only in front of the next gesture. */
		owes = owes && gesture->waiting;
#endif
		if (!owes && !gesture->waiting)
			continue;
		usb->under_way = owes ? nothing : gesture->wanted;
		usb->at_endpoint = (uint8_t)kind;
		usb->handed = true;
#ifdef SMLM_USB_SEED_NO_TURN
		/* The seed: a kind that has more goes before the others again. */
		usb->turn = (uint8_t)kind;
#else
		usb->turn = (uint8_t)((kind + 1) % SMLM_USB_KINDS);
#endif
		gesture->waiting = false;
		gesture->owes = owes || is_press(kind, &usb->under_way);
		return (write_report(kind, &usb->under_way, report));
	}
	return (0);
}

void
smlm_usb_fetched(smlm_usb_gestures_t *usb)
{
	smlm_usb_gesture_t *gesture = &usb->kinds[usb->at_endpoint];

	if (!usb->handed)
		return;
	usb->handed = false;
	gesture->fetched = usb->under_way;
	if (is_empty(&usb->under_way))
		gesture->owes = false;
}

bool
smlm_usb_under_way(const smlm_usb_gestures_t *usb)
{
	return (usb->handed);
}

uint32_t
smlm_usb_last_report(const smlm_usb_gestures_t *usb, uint32_t number,
    uint8_t report[static SMLM_USB_REPORT_MOST])
{
	uint32_t kind = 0;
	smlm_usb_body_t body;

	while (kind < SMLM_USB_KINDS && SMLM_USB_REPORT_NUMBER(kind) != number)
		kind++;
	if (kind == SMLM_USB_KINDS ||
	    (usb->attached & SMLM_USB_SET(kind)) == 0)
		return (0);
	body = usb->kinds[kind].fetched;
	if (kind == SMLM_USB_MOUSE)
		body.front &= MOUSE_BUTTONS;
	return (write_report(kind, &body, report));
}
