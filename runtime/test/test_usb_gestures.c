/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The gestures of a board that is a USB keyboard, media keys, a mouse or a gamepad,
 * against a computer that the test plays.  The computer knows what it was promised
 * by each answer and what it has fetched, and nothing of the unit's own state.  For
 * every set of kinds the walk goes through every state that the two can reach
 * together, by every step from each, so in every order and to any depth.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gestures.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

/* ----------------------------------------------------------- the computer */

typedef struct body {
	uint8_t		bytes[SMLM_USB_BODY_MOST];
} body_t;

static const body_t empty;

/*
 * What the computer knows of a kind.  promised: a report was accepted whose turn has
 * not come.  nothing_first: the next report of the kind has nothing down, since the
 * last one was a press, the computer has just set the board up, or a gamepad's holder
 * ended or the computer slept.  passed: the kinds that were handed over while a report
 * of this one was due; one that is handed over twice keeps this one waiting.
 */
typedef struct view {
	body_t		promise;
	body_t		shown;		/* the last report fetched */
	bool		promised;
	bool		nothing_first;
	uint8_t		passed;
} view_t;

/* The bytes of each kind's report, its number among them. */
static const uint8_t report_bytes[SMLM_USB_KINDS] = {
	[SMLM_USB_KEYBOARD] = 3,
	[SMLM_USB_MEDIA_KEYS] = 2,
	[SMLM_USB_MOUSE] = 5,
	[SMLM_USB_GAMEPAD] = 7,
};

typedef struct computer {
	view_t		kinds[SMLM_USB_KINDS];
	uint8_t		endpoint[SMLM_USB_REPORT_MOST];
	uint8_t		bytes;		/* of the report there, or 0 */
	uint8_t		attached;
	bool		set_up;
	bool		asleep;
} computer_t;

typedef struct state {
	smlm_usb_gestures_t usb;
	computer_t	computer;
} state_t;

/* Whether the kind's report has something down that a release has to follow. */
static bool
presses(uint32_t kind, const body_t *body)
{
	if (kind == SMLM_USB_GAMEPAD)
		return (false);
	if (kind == SMLM_USB_MOUSE)
		return (body->bytes[0] != 0);
	return (memcmp(body, &empty, sizeof(empty)) != 0);
}

static bool
is_attached(const computer_t *computer, uint32_t kind)
{
	return ((computer->attached & SMLM_USB_SET(kind)) != 0);
}

static bool
is_due(const view_t *view)
{
	return (view->promised || view->nothing_first);
}

/* The kind that is at the endpoint, or SMLM_USB_KINDS. */
static uint32_t
at_endpoint(const computer_t *computer)
{
	return (computer->bytes == 0 ? SMLM_USB_KINDS :
	    computer->endpoint[0] - 1u);
}

/* What the kind has to answer, as far as the computer can tell. */
static smlm_usb_answer_t
expected_answer(const computer_t *computer, uint32_t kind)
{
	const view_t *view = &computer->kinds[kind];

	if (!computer->set_up || computer->asleep ||
	    !is_attached(computer, kind))
		return (SMLM_USB_AWAY);
	if (view->nothing_first)
		return (SMLM_USB_BUSY);
	if (kind != SMLM_USB_GAMEPAD &&
	    (view->promised || at_endpoint(computer) == kind))
		return (SMLM_USB_BUSY);
	return (SMLM_USB_TAKEN);
}

/* --------------------------------------------------------------- the steps */

/* What a program does with a kind, and the report's body that it comes to. */
typedef struct offer {
	uint32_t	kind;
	uint32_t	which;		/* a held set, or the case of offer() */
	uint32_t	key;
	body_t		body;
} offer_t;

static const offer_t offers[] = {
	{ SMLM_USB_KEYBOARD, 0x02, 0x04, { { 0x02, 0x04 } } },
	{ SMLM_USB_KEYBOARD, 0x00, 0x65, { { 0x00, 0x65 } } },
	{ SMLM_USB_MEDIA_KEYS, 0, SMLM_USB_MUTE, { { 0x04 } } },
	{ SMLM_USB_MOUSE, 0, SMLM_USB_BUTTON_RIGHT, { { 0x02 } } },
	{ SMLM_USB_MOUSE, 1, 0, { { 0, 5, 0xfb, 1 } } },
	{ SMLM_USB_GAMEPAD, 0, 0, { { 127, 0x81, 0, 0, 1, 0x80 } } },
	{ SMLM_USB_GAMEPAD, 0, 0, { { 0, 0, 3, 4, 0, 0 } } },
	{ SMLM_USB_GAMEPAD, 0, 0, { { 0 } } },
};

static smlm_usb_answer_t
make_offer(smlm_usb_gestures_t *usb, const offer_t *offer)
{
	const uint8_t *body = offer->body.bytes;
	const smlm_usb_gamepad_t gamepad = {
		(int8_t)body[0], (int8_t)body[1], (int8_t)body[2],
		(int8_t)body[3], (uint16_t)(body[4] | body[5] << 8)
	};

	switch (offer->kind) {
	case SMLM_USB_KEYBOARD:
		return (smlm_usb_tap_key(usb, offer->which, offer->key));
	case SMLM_USB_MEDIA_KEYS:
		return (smlm_usb_tap_media_key(usb, offer->key));
	case SMLM_USB_MOUSE:
		return (offer->which == 0 ? smlm_usb_click(usb, offer->key) :
		    smlm_usb_move(usb, 5, -5, 1));
	default:
		return (smlm_usb_set_gamepad(usb, &gamepad));
	}
}

/* The steps: the offers, the end of each kind's holder, and these. */
enum {
	HAND = COUNT(offers) + SMLM_USB_KINDS,
	FETCHED,
	GONE,
	SET_UP,
	SLEEPS,
	WAKES,
	STEPS
};

static const char *
step_offer(state_t *state, const offer_t *offer)
{
	view_t *view = &state->computer.kinds[offer->kind];
	const smlm_usb_answer_t answer = make_offer(&state->usb, offer);

	if (answer != expected_answer(&state->computer, offer->kind))
		return ("an offer is answered wrong");
	if (answer == SMLM_USB_TAKEN) {
		view->promise = offer->body;
		view->promised = true;
	}
	return (NULL);
}

static const char *
step_hand(state_t *state)
{
	computer_t *computer = &state->computer;
	uint8_t report[SMLM_USB_REPORT_MOST] = { 0 };
	const uint32_t bytes = smlm_usb_hand(&state->usb, report);
	body_t body;
	view_t *view;

	if (bytes == 0) {
		if (!computer->set_up || computer->bytes != 0)
			return (NULL);
		for (uint32_t kind = 0; kind < SMLM_USB_KINDS; kind++)
			if (is_due(&computer->kinds[kind]))
				return ("a report that is due stays away");
		return (NULL);
	}
	if (!computer->set_up)
		return ("a report for no computer");
	if (computer->bytes != 0)
		return ("a report goes over one that was not fetched");
	if (report[0] == 0 || report[0] > SMLM_USB_KINDS ||
	    !is_attached(computer, report[0] - 1u))
		return ("a report of a kind that is not attached");
	if (bytes != report_bytes[report[0] - 1])
		return ("a report of another length");
	view = &computer->kinds[report[0] - 1u];
	memcpy(&body, &report[1], sizeof(body));
	if (view->nothing_first) {
		if (memcmp(&body, &empty, sizeof(body)) != 0)
			return ("something is down where nothing has to be");
	} else {
		if (!view->promised)
			return ("a report that nobody asked for");
		if (memcmp(&body, &view->promise, sizeof(body)) != 0)
			return ("another report than the one accepted");
		view->promised = false;
		view->promise = empty;
	}
	view->passed = 0;
	for (uint32_t kind = 0; kind < SMLM_USB_KINDS; kind++) {
		view_t *other = &computer->kinds[kind];

		if (other == view || !is_due(other))
			continue;
		if (other->passed & SMLM_USB_SET(report[0] - 1u))
			return ("a kind goes twice while another waits");
		other->passed |= (uint8_t)SMLM_USB_SET(report[0] - 1u);
	}
	memcpy(computer->endpoint, report, sizeof(report));
	computer->bytes = (uint8_t)bytes;
	return (NULL);
}

/* The computer takes the report; the port may see it only as the computer sleeps. */
static const char *
step_fetched(state_t *state)
{
	computer_t *computer = &state->computer;
	view_t *view;

	smlm_usb_fetched(&state->usb);
	if (computer->bytes == 0)
		return (NULL);
	view = &computer->kinds[at_endpoint(computer)];
	memcpy(&view->shown, &computer->endpoint[1], sizeof(view->shown));
	if (presses(at_endpoint(computer), &view->shown))
		view->nothing_first = true;
	if (memcmp(&view->shown, &empty, sizeof(empty)) == 0)
		view->nothing_first = false;
	memset(computer->endpoint, 0, sizeof(computer->endpoint));
	computer->bytes = 0;
	return (NULL);
}

static void
forget(computer_t *computer, bool set_up)
{
	*computer = (computer_t){
	    .attached = computer->attached, .set_up = set_up };
	for (uint32_t kind = 0; kind < SMLM_USB_KINDS; kind++)
		computer->kinds[kind].nothing_first = set_up &&
		    is_attached(computer, kind);
}

/* From here on the gamepad has nothing down before anything else. */
static void
center(view_t *view)
{
	view->nothing_first = true;
	view->promised = false;
	view->promise = empty;
}

static void
step_sleeps(state_t *state)
{
	computer_t *computer = &state->computer;

	smlm_usb_sleeps(&state->usb);
	computer->asleep = true;
	for (uint32_t kind = 0; kind < SMLM_USB_KINDS; kind++) {
		computer->kinds[kind].promised = false;
		computer->kinds[kind].promise = empty;
	}
	if (is_attached(computer, SMLM_USB_GAMEPAD))
		center(&computer->kinds[SMLM_USB_GAMEPAD]);
}

static void
step_end(state_t *state, uint32_t kind)
{
	smlm_usb_end(&state->usb, kind);
	if (kind == SMLM_USB_GAMEPAD && is_attached(&state->computer, kind))
		center(&state->computer.kinds[kind]);
}

/* What holds in every state: what the port and a control request are told. */
static const char *
judge(const state_t *state)
{
	const computer_t *computer = &state->computer;

	if (smlm_usb_under_way(&state->usb) != (computer->bytes != 0))
		return ("the port is told wrong what is under way");
	for (uint32_t kind = 0; kind < SMLM_USB_KINDS; kind++) {
		uint8_t report[SMLM_USB_REPORT_MOST] = { 0 };
		body_t shown = computer->kinds[kind].shown;

		if (smlm_usb_answer(&state->usb, kind) !=
		    expected_answer(computer, kind))
			return ("a watch is told wrong");
		if (kind == SMLM_USB_MOUSE)
			memset(&shown.bytes[1], 0, sizeof(shown) - 1);
		if (smlm_usb_last_report(&state->usb, kind + 1, report) !=
		    (is_attached(computer, kind) ? report_bytes[kind] : 0))
			return ("the last report has another length");
		if (is_attached(computer, kind) && (report[0] != kind + 1 ||
		    memcmp(&report[1], &shown, sizeof(shown)) != 0))
			return ("the last report is told wrong");
	}
	return (NULL);
}

/* Takes the step and answers what is wrong, or null. */
static const char *
take(state_t *state, uint32_t step)
{
	const char *wrong = NULL;

	switch (step) {
	case HAND:
		wrong = step_hand(state);
		break;
	case FETCHED:
		wrong = step_fetched(state);
		break;
	case GONE:
		smlm_usb_gone(&state->usb);
		forget(&state->computer, false);
		break;
	case SET_UP:
		smlm_usb_set_up(&state->usb);
		forget(&state->computer, true);
		break;
	case SLEEPS:
		step_sleeps(state);
		break;
	case WAKES:
		smlm_usb_wakes(&state->usb);
		state->computer.asleep = false;
		break;
	default:
		if (step < COUNT(offers))
			wrong = step_offer(state, &offers[step]);
		else
			step_end(state, step - COUNT(offers));
		break;
	}
	for (uint32_t kind = 0; kind < SMLM_USB_KINDS; kind++)
		if (!is_due(&state->computer.kinds[kind]))
			state->computer.kinds[kind].passed = 0;
	return (wrong == NULL ? judge(state) : wrong);
}

/*
 * Whatever has happened, a computer that has the board set up and only goes on
 * asking has every key and button up again once it has asked as often as there are
 * kinds, and a gamepad that owes it at rest.  Then there is nothing more to send,
 * since every gesture is two reports at most.
 */
static const char *
drain(state_t state)
{
	const char *wrong = NULL;

	if (!state.computer.set_up)
		return (NULL);
	for (uint32_t asked = 0; asked < 2 * SMLM_USB_KINDS; asked++) {
		computer_t *computer = &state.computer;
		uint32_t down = 0;

		wrong = step_hand(&state);
		if (wrong != NULL)
			return (wrong);
		if (asked == 0)
			for (uint32_t kind = 0; kind < SMLM_USB_KINDS; kind++)
				if (computer->kinds[kind].nothing_first)
					down |= SMLM_USB_SET(kind);
		(void)step_fetched(&state);
		for (uint32_t kind = 0; kind < SMLM_USB_KINDS; kind++)
			if (asked + 1 == SMLM_USB_KINDS &&
			    (down & SMLM_USB_SET(kind)) != 0 &&
			    memcmp(&computer->kinds[kind].shown, &empty,
			    sizeof(empty)) != 0)
				return ("a key stays down for too long");
	}
	wrong = step_hand(&state);
	if (wrong == NULL && state.computer.bytes != 0)
		wrong = "the unit never comes to rest";
	for (uint32_t kind = 0; wrong == NULL && kind < SMLM_USB_KINDS; kind++)
		if (presses(kind, &state.computer.kinds[kind].shown))
			wrong = "a key stays down";
	return (wrong);
}

/* ---------------------------------------------------------------- the walk */

/* Every byte of the state but the padding, with none of its own. */
typedef struct key {
	uint32_t	words[4 * SMLM_USB_KINDS + 2];
	uint8_t		flags[SMLM_USB_KINDS];
	uint8_t		unit[9];
	computer_t	computer;
} state_key_t;

static_assert(sizeof(computer_t) == SMLM_USB_KINDS *
    (2 * SMLM_USB_BODY_MOST + 3) + SMLM_USB_REPORT_MOST + 4);
static_assert(sizeof(state_key_t) == 4 * (4 * SMLM_USB_KINDS + 2) +
    SMLM_USB_KINDS + 9 + sizeof(computer_t));

static state_key_t
key_of(const state_t *state)
{
	const smlm_usb_gestures_t *usb = &state->usb;
	state_key_t key;

	memset(&key, 0, sizeof(key));
	for (uint32_t kind = 0; kind < SMLM_USB_KINDS; kind++) {
		const smlm_usb_gesture_t *gesture = &usb->kinds[kind];

		key.words[4 * kind] = gesture->wanted.front;
		key.words[4 * kind + 1] = gesture->wanted.back;
		key.words[4 * kind + 2] = gesture->fetched.front;
		key.words[4 * kind + 3] = gesture->fetched.back;
		key.flags[kind] = (uint8_t)(gesture->waiting |
		    gesture->owes << 1);
	}
	key.words[4 * SMLM_USB_KINDS] = usb->under_way.front;
	key.words[4 * SMLM_USB_KINDS + 1] = usb->under_way.back;
	key.unit[0] = usb->at_endpoint;
	key.unit[1] = usb->turn;
	key.unit[2] = usb->attached;
	key.unit[3] = usb->handed;
	key.unit[4] = usb->set_up;
	key.unit[5] = usb->asleep;
	key.computer = state->computer;
	return (key);
}

/* The states that were reached, in their order, and a table of their places + 1. */
typedef struct walk {
	state_t		*states;
	uint32_t	*places;
	uint32_t	 count;
	uint32_t	 room;		/* of states; places has twice as many */
} walk_t;

static uint32_t *
place_of(const walk_t *walk, const state_key_t *key)
{
	const uint8_t *bytes = (const uint8_t *)key;
	uint64_t hash = 14695981039346656037u;
	uint32_t at;

	for (size_t i = 0; i < sizeof(*key); i++)
		hash = (hash ^ bytes[i]) * 1099511628211u;
	at = (uint32_t)(hash ^ hash >> 32) & (2 * walk->room - 1);
	while (walk->places[at] != 0) {
		const state_key_t other = key_of(
		    &walk->states[walk->places[at] - 1]);

		if (memcmp(&other, key, sizeof(other)) == 0)
			break;
		at = (at + 1) & (2 * walk->room - 1);
	}
	return (&walk->places[at]);
}

static void
grow(walk_t *walk)
{
	const walk_t before = *walk;

	walk->room = before.room == 0 ? 1024 : 2 * before.room;
	walk->states = smlm_unit_alloc(walk->room * sizeof(*walk->states));
	walk->places = smlm_unit_alloc(2ul * walk->room *
	    sizeof(*walk->places));
	for (uint32_t i = 0; i < before.count; i++) {
		const state_key_t key = key_of(&before.states[i]);

		walk->states[i] = before.states[i];
		*place_of(walk, &key) = i + 1;
	}
	free(before.states);
	free(before.places);
}

static void
reach(walk_t *walk, const state_t *state)
{
	const state_key_t key = key_of(state);
	uint32_t *place;

	if (walk->count == walk->room)
		grow(walk);
	place = place_of(walk, &key);
	if (*place != 0)
		return;
	walk->states[walk->count++] = *state;
	*place = walk->count;
}

/* Every step from every state that a set of kinds can reach. */
static const char *
walk_through(uint32_t attached, uint32_t *states)
{
	const char *wrong = NULL;
	state_t state = { 0 };
	walk_t walk = { 0 };

	for (uint32_t kind = 0; kind < SMLM_USB_KINDS; kind++)
		if (attached & SMLM_USB_SET(kind))
			smlm_usb_attach(&state.usb, kind);
	state.computer.attached = (uint8_t)attached;
	reach(&walk, &state);
	for (uint32_t at = 0; wrong == NULL && at < walk.count; at++) {
		wrong = drain(walk.states[at]);
		for (uint32_t step = 0; wrong == NULL && step < STEPS; step++) {
			state = walk.states[at];
			wrong = take(&state, step);
			if (wrong == NULL)
				reach(&walk, &state);
		}
	}
	*states = walk.count;
	free(walk.states);
	free(walk.places);
	return (wrong);
}

static void
test_every_state(smlm_unit_t *unit)
{
	for (uint32_t set = 0; set <= SMLM_USB_EVERY_KIND; set++) {
		uint32_t states;
		const char *wrong = walk_through(set, &states);

		if (wrong != NULL) {
			smlm_unit_fail(unit, __FILE__, __LINE__, wrong);
			return;
		}
		/* Each set has its states: a walk that stood still says nothing. */
		SMLM_CHECK(unit, states >= 3 && (set == 0 || states > 10));
	}
}

/* ---------------------------------------------------------------- examples */

static uint32_t
hand(smlm_usb_gestures_t *usb, uint8_t report[static SMLM_USB_REPORT_MOST])
{
	memset(report, 0xee, SMLM_USB_REPORT_MOST);
	return (smlm_usb_hand(usb, report));
}

/* A board with one kind, whose computer has set it up and has its first report. */
static smlm_usb_gestures_t
board_with(smlm_usb_kind_t kind)
{
	smlm_usb_gestures_t usb = { 0 };
	uint8_t report[SMLM_USB_REPORT_MOST];

	smlm_usb_attach(&usb, kind);
	smlm_usb_set_up(&usb);
	(void)hand(&usb, report);
	smlm_usb_fetched(&usb);
	return (usb);
}

/* A letter is two reports, the key and its release. */
static void
test_letter(smlm_unit_t *unit)
{
	smlm_usb_gestures_t usb = board_with(SMLM_USB_KEYBOARD);
	uint8_t report[SMLM_USB_REPORT_MOST];

	SMLM_CHECK_EQ(unit, smlm_usb_tap_key(&usb, 0x02, 0x0b), SMLM_USB_TAKEN);
	SMLM_CHECK_EQ(unit, smlm_usb_tap_key(&usb, 0, 0x08), SMLM_USB_BUSY);
	SMLM_CHECK_EQ(unit, hand(&usb, report), 3);
	SMLM_CHECK(unit, memcmp(report, "\x01\x02\x0b\xee", 4) == 0);
	SMLM_CHECK_EQ(unit, hand(&usb, report), 0);
	smlm_usb_fetched(&usb);
	SMLM_CHECK_EQ(unit, smlm_usb_tap_key(&usb, 0, 0x08), SMLM_USB_BUSY);
	SMLM_CHECK_EQ(unit, hand(&usb, report), 3);
	SMLM_CHECK(unit, memcmp(report, "\x01\x00\x00\xee", 4) == 0);
	smlm_usb_fetched(&usb);
	SMLM_CHECK_EQ(unit, hand(&usb, report), 0);
	SMLM_CHECK_EQ(unit, smlm_usb_tap_key(&usb, 0, 0x08), SMLM_USB_TAKEN);
}

/* The cable is pulled with a key down, and the board is plugged in again. */
static void
test_cable(smlm_unit_t *unit)
{
	smlm_usb_gestures_t usb = board_with(SMLM_USB_KEYBOARD);
	uint8_t report[SMLM_USB_REPORT_MOST];

	SMLM_CHECK_EQ(unit, smlm_usb_tap_key(&usb, 0, 0x04), SMLM_USB_TAKEN);
	SMLM_CHECK_EQ(unit, hand(&usb, report), 3);
	smlm_usb_fetched(&usb);
	smlm_usb_end(&usb, SMLM_USB_KEYBOARD);
	smlm_usb_gone(&usb);
	SMLM_CHECK_EQ(unit, hand(&usb, report), 0);
	SMLM_CHECK_EQ(unit, smlm_usb_tap_key(&usb, 0, 0x05), SMLM_USB_AWAY);
	smlm_usb_set_up(&usb);
	SMLM_CHECK_EQ(unit, smlm_usb_tap_key(&usb, 0, 0x05), SMLM_USB_BUSY);
	SMLM_CHECK_EQ(unit, hand(&usb, report), 3);
	SMLM_CHECK(unit, memcmp(report, "\x01\x00\x00", 3) == 0);
}

/* What a kind does not declare is taken and sends nothing. */
static void
test_undeclared(smlm_unit_t *unit)
{
	static const struct { uint32_t held, key; } keys[] = {
		{ 0, 0 }, { 0, 1 }, { 2, 3 }, { 0, 0x66 }, { 0, 0xe0 },
		{ 0, 0x104 }, { 0x100, 4 }, { UINT32_MAX, 4 },
		{ 0, UINT32_MAX },
	};
	smlm_usb_gestures_t usb = board_with(SMLM_USB_KEYBOARD);
	uint8_t report[SMLM_USB_REPORT_MOST];

	for (uint32_t i = 0; i < COUNT(keys); i++) {
		SMLM_CHECK_EQ(unit, smlm_usb_tap_key(&usb, keys[i].held,
		    keys[i].key), SMLM_USB_TAKEN);
		SMLM_CHECK_EQ(unit, hand(&usb, report), 0);
	}
	usb = board_with(SMLM_USB_MEDIA_KEYS);
	SMLM_CHECK_EQ(unit, smlm_usb_tap_media_key(&usb,
	    SMLM_USB_MEDIA_KEY_COUNT), SMLM_USB_TAKEN);
	SMLM_CHECK_EQ(unit, smlm_usb_tap_media_key(&usb, UINT32_MAX),
	    SMLM_USB_TAKEN);
	SMLM_CHECK_EQ(unit, hand(&usb, report), 0);
	usb = board_with(SMLM_USB_MOUSE);
	SMLM_CHECK_EQ(unit, smlm_usb_click(&usb, SMLM_USB_BUTTON_COUNT),
	    SMLM_USB_TAKEN);
	SMLM_CHECK_EQ(unit, smlm_usb_click(&usb, UINT32_MAX), SMLM_USB_TAKEN);
	SMLM_CHECK_EQ(unit, hand(&usb, report), 0);
}

/* A computer may ask for the report of any number. */
static void
test_report_of_no_kind(smlm_unit_t *unit)
{
	static const uint32_t numbers[] = { 0, 2, 5, 200, 255, UINT32_MAX };
	smlm_usb_gestures_t usb = board_with(SMLM_USB_KEYBOARD);
	uint8_t report[SMLM_USB_REPORT_MOST];

	for (uint32_t i = 0; i < COUNT(numbers); i++)
		SMLM_CHECK_EQ(unit, smlm_usb_last_report(&usb, numbers[i],
		    report), 0);
	SMLM_CHECK_EQ(unit, smlm_usb_last_report(&usb, 1, report), 3);
}

/* A movement past what a report can say goes as far as it can. */
static void
test_far(smlm_unit_t *unit)
{
	smlm_usb_gestures_t usb = board_with(SMLM_USB_MOUSE);
	uint8_t report[SMLM_USB_REPORT_MOST];

	SMLM_CHECK_EQ(unit, smlm_usb_move(&usb, INT32_MAX, INT32_MIN, 128),
	    SMLM_USB_TAKEN);
	SMLM_CHECK_EQ(unit, hand(&usb, report), 5);
	SMLM_CHECK(unit, memcmp(report, "\x03\x00\x7f\x81\x7f", 5) == 0);
	smlm_usb_fetched(&usb);
	/* It leaves nothing down, so nothing follows it. */
	SMLM_CHECK_EQ(unit, hand(&usb, report), 0);
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_every_state),
		SMLM_UNIT_CASE(test_letter),
		SMLM_UNIT_CASE(test_cable),
		SMLM_UNIT_CASE(test_undeclared),
		SMLM_UNIT_CASE(test_report_of_no_kind),
		SMLM_UNIT_CASE(test_far),
	};

	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
