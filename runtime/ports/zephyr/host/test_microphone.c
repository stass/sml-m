/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The micro:bit's microphone, from the board's table through the driver and the glue, over
 * a model of the chip's converter that fills memory by its own timer, of the wire from the
 * end of a run to the next start, and of the pad that feeds the microphone.  The model has
 * what the specification says of them: the settings are for a converter that is off, a
 * start takes the run that was handed last, a level is written only into a run that was
 * started, and a stop is the end of a run too.  A start and a stop take their time, in
 * which a run that is handed on may be taken or not and the converter may not be turned
 * off.  Time is counted in levels, and that of a start and a stop in looks.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "fake_microphone.h"
#include "load_two.h"
#include "microphone.h"
#include "pins.h"
#include "smlm_zephyr.h"

enum {
	RUN = SMLM_SAMPLES_HEARD_RUN, SETTLING = SMLM_ZEPHYR_MICROPHONE_SETTLING,
	PAD = 5, SUPPLY = 20, WIRE = 3,
	/* Where the divider rests, and no answer of a loudness. */
	MIDDLE = 7700, NOTHING = -1,
	/* The looks that a start or a stop takes. */
	STEP = 30,
	/* What a call may look for an event in all, and looks that have no end. */
	FEW = 450, TOO_LONG = 100000
};

NRF_SAADC_Type fake_microphone;
static struct {
	bool	is_output, is_high, is_strong;
} supply;
static bool		wire_on, is_analog;
static int		stuck = -1;	/* the event that never comes */
static uint32_t		looks, rings, locks;
static void		(*handler)(const void *);
static bool		is_enabled;

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
	exit(1);
}

/* -------------------------------------------------------------- the pads and the wire */

void
nrf_gpio_cfg_default(uint32_t pad)
{
	CHECK(pad == PAD);
	is_analog = true;
}

void
nrf_gpio_pin_write(uint32_t pad, uint32_t value)
{
	CHECK(pad == SUPPLY);
	supply.is_high = value != 0;
}

void
nrf_gpio_cfg(uint32_t pad, int direction, int input, int pull, int drive, int sense)
{
	CHECK(pad == SUPPLY && direction == NRF_GPIO_PIN_DIR_OUTPUT &&
	    input == NRF_GPIO_PIN_INPUT_DISCONNECT && pull == NRF_GPIO_PIN_NOPULL &&
	    sense == NRF_GPIO_PIN_NOSENSE);
	supply.is_output = true;
	supply.is_strong = drive == NRF_GPIO_PIN_H0H1;
}

static bool
is_lit(void)
{
	return (supply.is_output && supply.is_high);
}

int
nrfx_gppi_conn_alloc(uint32_t event, uint32_t task, nrfx_gppi_handle_t *handle)
{
	CHECK(event == 100 + NRF_SAADC_EVENT_END && task == 200 + NRF_SAADC_TASK_START);
	*handle = WIRE;
	return (0);
}

void
nrfx_gppi_conn_enable(nrfx_gppi_handle_t handle)
{
	CHECK(handle == WIRE);
	wire_on = true;
}

void
nrfx_gppi_conn_disable(nrfx_gppi_handle_t handle)
{
	CHECK(handle == WIRE);
	wire_on = false;
}

void
fake_connect(uint32_t number, void (*isr)(const void *))
{
	CHECK(number == 7);
	handler = isr;
}

void
irq_enable(uint32_t number)
{
	CHECK(number == 7 && handler != NULL);
	is_enabled = true;
}

uint32_t
irq_lock(void)
{
	return (locks++);
}

void
irq_unlock(uint32_t before)
{
	locks = before;
}

void
k_panic(void)
{
	abort();
}

/* --------------------------------------------------------------------- the converter */

static void
must_be_off(const NRF_SAADC_Type *c)
{
	CHECK(c == &fake_microphone && !c->enabled);
}

void
nrf_saadc_enable(NRF_SAADC_Type *c)
{
	must_be_off(c);
	c->enabled = true;
}

void
nrf_saadc_disable(NRF_SAADC_Type *c)
{
	CHECK(c->enabled && (!c->runs || stuck == NRF_SAADC_EVENT_STOPPED));
	c->enabled = c->runs = false;
	c->room = NULL;
	c->starts_in = c->stops_in = 0;
}

void
nrf_saadc_resolution_set(NRF_SAADC_Type *c, int resolution)
{
	must_be_off(c);
	c->resolution = resolution;
}

void
nrf_saadc_oversample_set(NRF_SAADC_Type *c, int oversample)
{
	must_be_off(c);
	c->oversample = oversample;
}

void
nrf_saadc_continuous_mode_enable(NRF_SAADC_Type *c, uint16_t clocks)
{
	must_be_off(c);
	CHECK(clocks >= 80 && clocks <= 2047);
	c->clocks = clocks;
}

void
nrf_saadc_channel_init(NRF_SAADC_Type *c, uint8_t channel,
    const nrf_saadc_channel_config_t *config)
{
	must_be_off(c);
	CHECK(channel == 0);
	c->channel = *config;
}

void
nrf_saadc_channel_input_set(NRF_SAADC_Type *c, uint8_t channel, nrf_saadc_input_t input,
    nrf_saadc_input_t negative)
{
	must_be_off(c);
	CHECK(channel == 0 && negative == NRF_SAADC_INPUT_DISABLED);
	c->input = input - NRF_SAADC_INPUT_AIN0;
}

void
nrf_saadc_buffer_init(NRF_SAADC_Type *c, nrf_saadc_value_t *room, uint32_t count)
{
	/* Under a start nobody knows which run the converter took. */
	if (c->starts_in > 0)
		c->room = NULL;
	c->handed = room;
	c->handed_count = count;
}

void
nrf_saadc_int_enable(NRF_SAADC_Type *c, uint32_t mask)
{
	CHECK(mask == NRF_SAADC_INT_END);
	c->tells = true;
}

void
nrf_saadc_int_disable(NRF_SAADC_Type *c, uint32_t mask)
{
	CHECK(mask == NRF_SAADC_INT_END);
	c->tells = false;
}

static void
tell(NRF_SAADC_Type *c, nrf_saadc_event_t event)
{
	if ((int)event != stuck)
		c->events[event] = true;
}

void
nrf_saadc_event_clear(NRF_SAADC_Type *c, nrf_saadc_event_t event)
{
	c->events[event] = false;
}

/* A start is done: the run that was handed is the converter's. */
static void
started(NRF_SAADC_Type *c)
{
	c->starts_in = 0;
	tell(c, NRF_SAADC_EVENT_STARTED);
}

static void
stopped(NRF_SAADC_Type *c)
{
	c->runs = false;
	c->room = NULL;
	tell(c, NRF_SAADC_EVENT_END);
	tell(c, NRF_SAADC_EVENT_STOPPED);
}

bool
nrf_saadc_event_check(NRF_SAADC_Type *c, nrf_saadc_event_t event)
{
	CHECK(++looks < TOO_LONG);
	if (c->starts_in > 0 && --c->starts_in == 0)
		started(c);
	if (c->stops_in > 0 && --c->stops_in == 0)
		stopped(c);
	return (c->events[event]);
}

void
nrf_saadc_task_trigger(NRF_SAADC_Type *c, nrf_saadc_task_t task)
{
	CHECK(c->enabled);
	switch (task) {
	case NRF_SAADC_TASK_START:
		c->room = c->handed;
		c->count = c->handed_count;
		c->filled = 0;
		c->starts_in = STEP;
		break;
	case NRF_SAADC_TASK_SAMPLE:
		CHECK(c->room != NULL && c->starts_in == 0);
		c->runs = true;
		break;
	case NRF_SAADC_TASK_STOP:
		CHECK(!wire_on);
		c->stops_in = STEP;
		break;
	}
}

uint32_t
nrf_saadc_event_address_get(NRF_SAADC_Type *c, nrf_saadc_event_t event)
{
	CHECK(c == &fake_microphone);
	return (100 + event);
}

uint32_t
nrf_saadc_task_address_get(NRF_SAADC_Type *c, nrf_saadc_task_t task)
{
	CHECK(c == &fake_microphone);
	return (200 + task);
}

/* Whether the chip would run the handler at once. */
static bool
is_asked_for(void)
{
	return (fake_microphone.tells && fake_microphone.events[NRF_SAADC_EVENT_END]);
}

/* The handler runs, with the lock open, and leaves no run behind that is not a run. */
static void
interrupt(void)
{
	CHECK(locks == 0);
	looks = 0;
	handler(NULL);
	CHECK(looks <= FEW && !is_asked_for());
}

/* Takes so many levels, that far to each side of the middle, with the handler kept out. */
static void
take(int32_t strength, uint32_t count)
{
	NRF_SAADC_Type *const c = &fake_microphone;

	for (uint32_t i = 0; i < count; i++) {
		CHECK(c->runs && c->room != NULL && c->filled < c->count);
		c->room[c->filled] = (int16_t)(MIDDLE +
		    (c->filled % 2 == 0 ? strength : -strength));
		if (c->starts_in > 0)
			started(c);
		if (++c->filled < c->count)
			continue;
		c->room = NULL;
		tell(c, NRF_SAADC_EVENT_END);
		if (wire_on)
			nrf_saadc_task_trigger(c, NRF_SAADC_TASK_START);
	}
}

/* ----------------------------------------------------- what the table's others call */

void
smlm_zephyr_pin_release(uint32_t pin)
{
	(void)pin;
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	(void)pin;
	(void)up;
	(void)down;
}

bool
smlm_zephyr_pin_high(uint32_t pin)
{
	(void)pin;
	return (false);
}

void
smlm_zephyr_pin_ask(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
}

void
smlm_zephyr_pin_forget(uint32_t pin)
{
	(void)pin;
}

void
smlm_zephyr_doorbell_ring(void)
{
	rings++;
}

const uint32_t smlm_zephyr_tick_hz = 32768;

uint64_t
smlm_zephyr_now(void)
{
	return (0);
}

/* ------------------------------------------------------------------------- the cases */

static smlm_samples_input_t	place;
static const smlm_device_t	*microphone;

static void
configure(void)
{
	static const int64_t codec = SMLM_KINDS_DEFAULT_Samples_input_codec;

	memset(&place, 0, sizeof(place));
	microphone->configure(microphone->state, microphone->ready, &place, &codec, NULL,
	    SMLM_KINDS_END_Samples_input_drop);
}

static void
listen(uint32_t what)
{
	looks = 0;
	CHECK(microphone->calls[SMLM_KINDS_OPERATION_Samples_input_listen](&place, what,
	    0, 0) == 0);
	CHECK(locks == 0 && looks <= FEW && !is_asked_for());
}

static int32_t
loudness(void)
{
	const uint64_t answer = microphone->calls
	    [SMLM_KINDS_OPERATION_Samples_input_loudness](&place, 0, 0, 0);

	return ((uint32_t)answer == 0 ? (int32_t)(answer >> 32) : NOTHING);
}

static void
end(void)
{
	looks = 0;
	microphone->reset(&place, SMLM_KINDS_END_Samples_input_drop);
	CHECK(locks == 0 && looks <= FEW);
}

/* A run that the handler hears of at once. */
static void
hear(int32_t strength)
{
	take(strength, RUN);
	CHECK(fake_microphone.tells);
	interrupt();
}

static void
listen_settled(void)
{
	listen(1);
	for (uint32_t i = 0; i < SETTLING; i++)
		hear(4000);
	CHECK(loudness() == NOTHING);
}

/* One entry, and no unit has the pad that feeds the microphone, so nothing else feeds it. */
static void
test_table(void)
{
	for (uint32_t i = 0; i < smlm_board.device_count; i++)
		if (smlm_board.devices[i].kind ==
		    &smlm_kinds_table[SMLM_KINDS_KIND_Samples_input]) {
			CHECK(microphone == NULL);
			microphone = &smlm_board.devices[i];
		}
	CHECK(microphone != NULL && strcmp(microphone->name, "MICROPHONE") == 0);
	for (uint32_t i = 0; i < smlm_board.unit_count; i++)
		for (uint32_t k = 0; k < smlm_board.units[i].pin_count; k++)
			CHECK(smlm_board.units[i].pins[k] != SUPPLY);
	CHECK(smlm_board.units[microphone->unit].pins[0] == PAD);
}

/* The light is on exactly from a listen to a rest or an end. */
static void
test_light(void)
{
	configure();
	CHECK(supply.is_output && is_analog && !is_lit());
	listen(1);
	CHECK(is_lit() && supply.is_strong);
	listen(0);
	CHECK(!is_lit() && !fake_microphone.enabled);
	listen(1);
	CHECK(is_lit());
	end();
	CHECK(!is_lit() && !fake_microphone.enabled);
}

/* A converter that an engine before left at work is off before the place is another's. */
static void
test_left_at_work(void)
{
	configure();
	listen_settled();
	take(4000, RUN);
	configure();
	CHECK(!is_lit() && !fake_microphone.enabled);
	interrupt();
	CHECK(loudness() == NOTHING);
}

/* What a voltage that was read before left told, which is no answer to a later step. */
static void
test_told_before(void)
{
	configure();
	for (uint32_t i = 0; i < FAKE_EVENTS; i++)
		fake_microphone.events[i] = true;
	listen(1);
	end();
	CHECK(!is_lit());
}

static void
test_settings(void)
{
	const NRF_SAADC_Type *const c = &fake_microphone;

	configure();
	listen(1);
	CHECK(c->resolution == NRF_SAADC_RESOLUTION_14BIT &&
	    c->oversample == NRF_SAADC_OVERSAMPLE_4X);
	CHECK((uint32_t)c->clocks * 4 * SMLM_SAMPLES_HEARD_A_SECOND == 16000000);
	CHECK(c->input == 3 && c->channel.gain == NRF_SAADC_GAIN4 &&
	    c->channel.reference == NRF_SAADC_REFERENCE_VDD4 &&
	    c->channel.acq_time == NRF_SAADC_ACQTIME_3US &&
	    c->channel.mode == NRF_SAADC_MODE_SINGLE_ENDED &&
	    c->channel.burst == NRF_SAADC_BURST_DISABLED &&
	    c->channel.resistor_p == NRF_SAADC_RESISTOR_DISABLED &&
	    c->channel.resistor_n == NRF_SAADC_RESISTOR_DISABLED);
	end();
}

/* What a run as strong as each of these is, in decibels. */
static const struct {
	int32_t	strength, decibels;
} sounds[] = { { 10, 54 }, { 1000, 94 }, { 100, 74 }, { 3162, 104 }, { 32, 64 } };
enum { SOUNDS = sizeof(sounds) / sizeof(sounds[0]) };

/*
 * Each run is heard as it was, by a handler that is late by any part of the next one, which
 * the converter has written already.
 */
static void
test_runs(void)
{
	configure();
	listen_settled();
	for (uint32_t late = 0; late < RUN; late++) {
		const uint32_t n = late % SOUNDS;

		rings = 0;
		take(sounds[n].strength, RUN);
		take(4000, late);
		interrupt();
		CHECK(rings == 1);
		CHECK(loudness() == sounds[n].decibels);
		CHECK(fake_microphone.filled == late);
		/* The run that it came late into, which was not begun anew. */
		take(4000, RUN - late);
		interrupt();
		CHECK(loudness() == 106 && fake_microphone.filled == 0);
	}
	end();
}

/*
 * A handler that is late for longer has the run that it was called for, loses what came
 * behind it, and begins anew: every run from there on is again what was heard in it.
 */
static void
test_late(void)
{
	static const uint32_t lates[] = { RUN, RUN + 1, 2 * RUN - 1, 2 * RUN, 5 * RUN + 7 };

	configure();
	listen_settled();
	for (uint32_t i = 0; i < sizeof(lates) / sizeof(lates[0]); i++) {
		take(sounds[0].strength, RUN);
		take(4000, lates[i]);
		interrupt();
		CHECK(loudness() == sounds[0].decibels);
		CHECK(fake_microphone.room == place.runs[0] && fake_microphone.filled == 0);
		CHECK(is_lit());
		for (uint32_t n = 0; n < SOUNDS; n++) {
			hear(sounds[n].strength);
			CHECK(loudness() == sounds[n].decibels);
		}
	}
	end();
}

/*
 * An end at any moment, also with a full run that no handler has seen: nothing is written
 * into the place behind it, and the next holder hears its own.
 */
static void
test_end(void)
{
	for (uint32_t written = 0; written <= 2 * RUN; written += RUN / 8) {
		static smlm_samples_input_t left;

		configure();
		listen_settled();
		take(4000, written);
		end();
		CHECK(!fake_microphone.enabled && !fake_microphone.runs && !wire_on && !is_lit());
		left = place;
		interrupt();
		CHECK(memcmp(&left, &place, sizeof(place)) == 0);
		listen_settled();
		hear(sounds[1].strength);
		CHECK(loudness() == sounds[1].decibels);
		end();
	}
}

static uint64_t
take_block(smlm_lent_t *lent)
{
	const smlm_scope_t *const take_of =
	    &microphone->scopes[SMLM_KINDS_OPERATION_Samples_input_take];
	const uint64_t answer = take_of->open(&place, 0, 0, 0, lent);

	if (answer == 0)
		take_of->close(&place, lent->length);
	return (answer);
}

static void
record(uint32_t milliseconds)
{
	CHECK(microphone->calls[SMLM_KINDS_OPERATION_Samples_input_record](&place,
	    milliseconds, 0, 0) == 0);
	for (uint32_t i = 0; i < SETTLING; i++)
		hear(1000);
}

/*
 * A recording ends in the handler of its last run, also of one that is late: the converter
 * is off and the light out behind it.  Runs that the converter took for itself are told.
 */
static void
test_recorded(void)
{
	static const uint32_t lates[] = { 0, RUN / 2, RUN, 3 * RUN };
	smlm_lent_t lent;

	configure();
	for (uint32_t i = 0; i < sizeof(lates) / sizeof(lates[0]); i++) {
		record(20);
		hear(1000);
		hear(1000);
		CHECK(is_lit() && (uint32_t)take_block(&lent) ==
		    SMLM_KINDS_ERROR_Samples_input_take_Empty);
		take(1000, RUN);
		take(1000, lates[i]);
		interrupt();
		CHECK(!is_lit() && !fake_microphone.enabled && !wire_on);
		CHECK(take_block(&lent) == 0 &&
		    smlm_speech_samples(lent.bytes, lent.length) == 161);
		CHECK((uint32_t)take_block(&lent) == SMLM_KINDS_ERROR_Samples_input_take_Over);
	}
	record(40);
	take(1000, RUN);
	take(1000, RUN);
	interrupt();
	CHECK(is_lit() && take_block(&lent) == ((uint64_t)RUN << 32 |
	    SMLM_KINDS_ERROR_Samples_input_take_Lost));
	for (uint32_t i = 0; i < 3; i++)
		hear(1000);
	CHECK(!is_lit() && take_block(&lent) == 0 &&
	    smlm_speech_samples(lent.bytes, lent.length) == 193);
	/* What is lost is the end of it. */
	record(16);
	take(1000, RUN);
	take(1000, RUN);
	interrupt();
	CHECK(!is_lit() && !fake_microphone.enabled);
	CHECK((uint32_t)take_block(&lent) == SMLM_KINDS_ERROR_Samples_input_take_Lost);
	CHECK((uint32_t)take_block(&lent) == SMLM_KINDS_ERROR_Samples_input_take_Over);
	end();
}

/* A chip that stands still holds no call for good, and its light is out at the end. */
static void
test_stuck(void)
{
	for (stuck = NRF_SAADC_EVENT_STARTED; stuck < FAKE_EVENTS; stuck++) {
		configure();
		listen(1);
		take(4000, RUN);
		interrupt();
		end();
		CHECK(!is_lit() && !fake_microphone.enabled);
	}
	stuck = -1;
}

/* The converter is the microphone's alone, and nothing else is refused beside it. */
static void
test_holders(void)
{
	static const char *const contacts[] = { "P0", "P1", "P2", "P3", "P4", "P10" };
	const uint32_t input = SMLM_KINDS_KIND_Samples_input;
	smlm_unit_t unit = { 0 };
	char line[256];

	for (uint32_t i = 0; i < sizeof(contacts) / sizeof(contacts[0]); i++) {
		CHECK(smlm_load_two(&unit, input, "MICROPHONE", SMLM_KINDS_KIND_Analog_input,
		    contacts[i], line, sizeof(line)) == SMLM_ERR_CATALOG);
		CHECK(strstr(line, "MICROPHONE") != NULL && strstr(line, contacts[i]) != NULL);
		CHECK(smlm_load_two(&unit, input, "MICROPHONE", SMLM_KINDS_KIND_Pin_output,
		    contacts[i], line, sizeof(line)) == SMLM_OK);
	}
	CHECK(smlm_load_two(&unit, input, "MICROPHONE", SMLM_KINDS_KIND_Pwm_output, "SPEAKER",
	    line, sizeof(line)) == SMLM_OK);
}

int
main(void)
{
	CHECK(fake_microphone_init() == 0 && is_enabled);
	test_table();
	test_light();
	test_left_at_work();
	test_told_before();
	test_settings();
	test_runs();
	test_late();
	test_end();
	test_recorded();
	test_stuck();
	test_holders();
	return (0);
}
