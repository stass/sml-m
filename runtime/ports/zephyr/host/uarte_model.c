/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The model of uarte_model.h. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fake_uarte.h"
#include "smlm_zephyr.h"
#include "uarte_model.h"

enum { HELD_MOST = 4, WIRES = 8, NOW = 7 };

fake_device_t fake_devices[FAKE_TIMER_1 + 1];

/* What an address names here: the task or the event of a device. */
#define	ADDRESS(device, number)	((uint32_t)(device) * 16 + (uint32_t)(number))

static struct {
	bool		on;
	uint32_t	baud;
	uint32_t	pads[2];	/* of the transmitter and the receiver */
	uint32_t	errors;
	bool		counts_damaged;

	/* The receiver: what its registers say, and the transfer that it is at. */
	uint8_t		*next;
	size_t		next_count;
	uint8_t		*to;
	size_t		left;
	bool		receives;
	uint32_t	stops_in;	/* bytes' time until a stop is made, or 0 */
	bool		has_unwritten;
	uint8_t		unwritten;
	uint8_t		held[HELD_MOST];
	uint32_t	held_count;
	bool		empties_late;
	bool		empties;	/* and says so with the next byte's time */

	/* The transmitter. */
	const uint8_t	*from;
	size_t		from_count;
	bool		sends;
	bool		stops_sending;
} chip;

static struct {
	uint32_t	event;
	uint32_t	task;
	bool		on;
} wires[WIRES];
static uint32_t wire_count;

static struct {
	bool	driven;
	bool	high;
	bool	pulled_up;
} pads[FAKE_PADS];

static bool counter_runs, silence_runs;
static uint32_t silence_us;

static fake_isr_t *isrs[FAKE_DEVICES];
static bool enabled[FAKE_DEVICES];
static uint32_t masked, interrupts;
static bool handling;
static void (*amid)(void);
static uint32_t turns;

static void	do_task(uint32_t address);

static void
expect(bool condition, const char *what)
{
	if (condition)
		return;
	fprintf(stderr, "the controller: %s\n", what);
	exit(EXIT_FAILURE);
}

static void
serve(void)
{
	bool found = true;

	if (masked > 0 || handling)
		return;
	handling = true;
	while (found) {
		found = false;
		for (uint32_t i = 0; i < FAKE_DEVICES; i++) {
			uint32_t asked = 0;

			for (uint32_t event = 0; event < 8; event++)
				if (fake_devices[i].events[event])
					asked |= fake_devices[i].interrupts & 1u << event;
			if (asked == 0 || !enabled[i])
				continue;
			interrupts++;
			isrs[i](NULL);
			found = true;
		}
	}
	handling = false;
}

/* An event, and the tasks that the chip's wires join to it. */
static void
raise(uint32_t device, uint32_t event)
{
	fake_devices[device].events[event] = true;
	for (uint32_t i = 0; i < wire_count; i++)
		if (wires[i].on && wires[i].event == ADDRESS(device, event))
			do_task(wires[i].task);
}

/* ---- the receiver ---- */

static void
begin_reception(void)
{
	chip.to = chip.next;
	chip.left = chip.next_count;
}

static void
write_byte(uint8_t byte)
{
	expect(chip.left > 0, "a byte has its place");
	*chip.to++ = byte;
	if (--chip.left > 0)
		return;
	raise(FAKE_UARTE, NRF_UARTE_EVENT_ENDRX);
	if ((fake_devices[FAKE_UARTE].shorts & NRF_UARTE_SHORT_ENDRX_STARTRX) != 0)
		begin_reception();
}

/* What was counted before is written now. */
static void
settle(void)
{
	if (!chip.has_unwritten)
		return;
	chip.has_unwritten = false;
	write_byte(chip.unwritten);
}

static void
made_stop(void)
{
	chip.receives = false;
	if (chip.left > 0) {
		chip.left = 0;
		raise(FAKE_UARTE, NRF_UARTE_EVENT_ENDRX);
	}
	raise(FAKE_UARTE, NRF_UARTE_EVENT_RXTO);
}

/* A byte's time goes by. */
static void
tick(void)
{
	const uint32_t us = 10000000u / chip.baud;
	const uint32_t silent_at = fake_devices[FAKE_SILENCE].registers[0];

	settle();
	if (silence_runs) {
		silence_us += us;
		if (silence_us >= silent_at && silence_us - us < silent_at)
			raise(FAKE_SILENCE, NRF_TIMER_EVENT_COMPARE0);
	}
	if (chip.empties) {
		chip.empties = false;
		raise(FAKE_UARTE, NRF_UARTE_EVENT_ENDRX);
	}
	if (chip.stops_in > 0 && --chip.stops_in == 0)
		made_stop();
}

/* A byte that a receiver has while it stops is held, and only the first is counted. */
static void
hold(uint8_t byte)
{
	if (chip.held_count == HELD_MOST) {
		raise(FAKE_UARTE, NRF_UARTE_EVENT_ERROR);
		return;
	}
	chip.held[chip.held_count++] = byte;
	if (chip.held_count == 1)
		raise(FAKE_UARTE, NRF_UARTE_EVENT_RXDRDY);
}

static void
empty(void)
{
	expect(!chip.receives, "a receiver that has stopped is emptied");
	expect(chip.next_count > HELD_MOST, "room for all that is held");
	begin_reception();
	for (uint32_t i = 0; i < chip.held_count; i++) {
		if (i > 0)
			raise(FAKE_UARTE, NRF_UARTE_EVENT_RXDRDY);
		write_byte(chip.held[i]);
	}
	chip.held_count = 0;
	chip.left = 0;
	if (chip.empties_late)
		chip.empties = true;
	else
		raise(FAKE_UARTE, NRF_UARTE_EVENT_ENDRX);
}

void
uarte_model_arrive(uint8_t byte)
{
	if (chip.on)
		tick();
	serve();
	if (chip.on && chip.stops_in > 0) {
		hold(byte);
	} else if (chip.on && chip.receives) {
		chip.has_unwritten = true;
		chip.unwritten = byte;
		raise(FAKE_UARTE, NRF_UARTE_EVENT_RXDRDY);
	}
	serve();
}

void
uarte_model_arrive_as_silent(uint8_t byte)
{
	masked++;
	uarte_model_arrive(byte);
	raise(FAKE_SILENCE, NRF_TIMER_EVENT_COMPARE0);
	masked--;
	serve();
}

void
uarte_model_say_stopped(void)
{
	raise(FAKE_UARTE, NRF_UARTE_EVENT_RXTO);
	serve();
}

void
uarte_model_damage(void)
{
	tick();
	serve();
	if (chip.receives) {
		if (chip.counts_damaged)
			raise(FAKE_UARTE, NRF_UARTE_EVENT_RXDRDY);
		chip.errors |= 4;
		raise(FAKE_UARTE, NRF_UARTE_EVENT_ERROR);
	}
	serve();
}

void
uarte_model_pass(uint32_t bytes)
{
	for (uint32_t i = 0; i < bytes && chip.on; i++) {
		tick();
		serve();
	}
}

/* ---- the transmitter ---- */

bool
uarte_model_leave(uint8_t *byte)
{
	if (!chip.sends)
		return (false);
	*byte = *chip.from++;
	if (--chip.from_count == 0 || chip.stops_sending) {
		chip.sends = false;
		raise(FAKE_UARTE, NRF_UARTE_EVENT_ENDTX);
	}
	serve();
	return (true);
}

/* ---- the tasks ---- */

static void
do_uarte_task(uint32_t task)
{
	expect(chip.on, "a task of one that is on");
	switch (task) {
	case NRF_UARTE_TASK_STARTRX:
		expect(!chip.receives, "one reception at a time");
		expect(chip.pads[1] < FAKE_PADS, "a receiver has a pad");
		chip.receives = true;
		begin_reception();
		for (uint32_t i = 0; i < chip.held_count; i++) {
			raise(FAKE_UARTE, NRF_UARTE_EVENT_RXDRDY);
			write_byte(chip.held[i]);
		}
		chip.held_count = 0;
		break;
	case NRF_UARTE_TASK_STOPRX:
		expect(chip.receives && chip.stops_in == 0, "a stop of one that receives");
		expect(fake_devices[FAKE_UARTE].shorts == 0,
		    "nothing begins behind a stop");
		chip.stops_in = HELD_MOST + 1;
		break;
	case NRF_UARTE_TASK_FLUSHRX:
		empty();
		break;
	case NRF_UARTE_TASK_STARTTX:
		expect(!chip.sends, "one transfer at a time");
		expect(chip.pads[0] < FAKE_PADS && pads[chip.pads[0]].driven,
		    "a transmitter has a pad");
		expect(chip.from_count > 0, "a transfer has a byte");
		chip.sends = true;
		chip.stops_sending = false;
		break;
	default:
		if (chip.sends)
			chip.stops_sending = true;
		else
			raise(FAKE_UARTE, NRF_UARTE_EVENT_TXSTOPPED);
		break;
	}
}

static void
do_timer_task(uint32_t device, uint32_t task)
{
	uint32_t *const registers = fake_devices[device].registers;
	bool *const runs = device == FAKE_COUNTER ? &counter_runs : &silence_runs;

	switch (task) {
	case NRF_TIMER_TASK_START:
		*runs = true;
		break;
	case NRF_TIMER_TASK_SHUTDOWN:
		*runs = false;
		break;
	case NRF_TIMER_TASK_CLEAR:
		registers[NOW] = 0;
		if (device == FAKE_SILENCE)
			silence_us = 0;
		break;
	case NRF_TIMER_TASK_COUNT:
		if (*runs && ++registers[NOW] == registers[1])
			raise(device, NRF_TIMER_EVENT_COMPARE1);
		break;
	default:
		registers[task - NRF_TIMER_TASK_CAPTURE0] =
		    device == FAKE_SILENCE ? silence_us : registers[NOW];
		break;
	}
}

static void
do_task(uint32_t address)
{
	if (address / 16 == FAKE_UARTE)
		do_uarte_task(address % 16);
	else
		do_timer_task(address / 16, address % 16);
}

/* ---- the test's side ---- */

void
uarte_model_reset(bool counts_damaged)
{
	expect(!chip.on, "a controller that was let go");
	chip.counts_damaged = counts_damaged;
	chip.held_count = 0;
	chip.has_unwritten = false;
	interrupts = 0;
}

void
uarte_model_empties_late(void)
{
	chip.empties_late = true;
}

void
uarte_model_mask(bool mask)
{
	masked += mask ? 1u : -1u;
	serve();
}

void
uarte_model_amid(void (*happens)(void), uint32_t turn)
{
	amid = happens;
	turns = turn;
}

bool
uarte_model_on(void)
{
	return (chip.on);
}

bool
uarte_model_receives(void)
{
	return (chip.receives && chip.stops_in == 0);
}

uint32_t
uarte_model_baud(void)
{
	return (chip.baud);
}

uint32_t
uarte_model_interrupts(void)
{
	return (interrupts);
}

uint32_t
uarte_model_pad(bool receives)
{
	return (chip.pads[receives] < FAKE_PADS ? chip.pads[receives] : FAKE_PADS);
}

bool
uarte_model_drives(uint32_t pad)
{
	return (pads[pad].driven);
}

bool
uarte_model_pulled_up(uint32_t pad)
{
	return (pads[pad].pulled_up);
}

/* ---- the kernel ---- */

void
fake_connect(uint32_t number, fake_isr_t *isr)
{
	isrs[number] = isr;
}

void
irq_enable(uint32_t number)
{
	enabled[number] = true;
}

static void
take_turn(void)
{
	void (*const happens)(void) = amid;

	if (happens == NULL || --turns > 0)
		return;
	amid = NULL;
	happens();
}

uint32_t
irq_lock(void)
{
	masked++;
	take_turn();
	return (masked - 1);
}

void
irq_unlock(uint32_t before)
{
	take_turn();
	masked = before;
	serve();
}

void
k_busy_wait(uint32_t us)
{
	(void)us;
	expect(masked == 0 && chip.on, "a wait that ends");
	uarte_model_pass(1);
}

void
k_panic(void)
{
	expect(false, "a call that cannot be made");
	abort();
}

/* ---- the registers ---- */

void
nrf_uarte_enable(NRF_UARTE_Type *uarte)
{
	(void)uarte;
	chip.on = true;
}

void
nrf_uarte_disable(NRF_UARTE_Type *uarte)
{
	(void)uarte;
	expect(!chip.receives && !chip.sends, "one that is at rest is turned off");
	chip.on = false;
}

void
nrf_uarte_baudrate_set(NRF_UARTE_Type *uarte, nrf_uarte_baudrate_t rate)
{
	(void)uarte;
	chip.baud = rate;
}

void
nrf_uarte_tx_pin_set(NRF_UARTE_Type *uarte, uint32_t pad)
{
	(void)uarte;
	expect(!chip.on, "its pads are chosen while it is off");
	expect(pads[pad].driven && pads[pad].high, "a line rests at its high level");
	chip.pads[0] = pad;
}

void
nrf_uarte_rx_pin_set(NRF_UARTE_Type *uarte, uint32_t pad)
{
	(void)uarte;
	expect(!chip.on, "its pads are chosen while it is off");
	expect(!pads[pad].driven && pads[pad].pulled_up, "a wire that nobody drives rests");
	chip.pads[1] = pad;
}

uint32_t
nrf_uarte_tx_pin_get(const NRF_UARTE_Type *uarte)
{
	(void)uarte;
	return (chip.pads[0]);
}

uint32_t
nrf_uarte_rx_pin_get(const NRF_UARTE_Type *uarte)
{
	(void)uarte;
	return (chip.pads[1]);
}

void
nrf_uarte_txrx_pins_disconnect(NRF_UARTE_Type *uarte)
{
	(void)uarte;
	expect(!chip.on, "its pads are chosen while it is off");
	chip.pads[0] = chip.pads[1] = NRF_UARTE_PSEL_DISCONNECTED;
}

void
nrf_uarte_rx_buffer_set(NRF_UARTE_Type *uarte, uint8_t *bytes, size_t count)
{
	(void)uarte;
	chip.next = bytes;
	chip.next_count = count;
}

void
nrf_uarte_tx_buffer_set(NRF_UARTE_Type *uarte, const uint8_t *bytes, size_t count)
{
	(void)uarte;
	expect(!chip.sends, "a transfer that is out keeps its bytes");
	chip.from = bytes;
	chip.from_count = count;
}

uint32_t
nrf_uarte_errorsrc_get_and_clear(NRF_UARTE_Type *uarte)
{
	const uint32_t errors = chip.errors;

	(void)uarte;
	chip.errors = 0;
	return (errors);
}

void
nrf_uarte_task_trigger(NRF_UARTE_Type *uarte, nrf_uarte_task_t task)
{
	(void)uarte;
	do_uarte_task(task);
	serve();
}

bool
nrf_uarte_event_check(const NRF_UARTE_Type *uarte, nrf_uarte_event_t event)
{
	return (uarte->events[event]);
}

void
nrf_uarte_event_clear(NRF_UARTE_Type *uarte, nrf_uarte_event_t event)
{
	uarte->events[event] = false;
}

void
nrf_uarte_int_enable(NRF_UARTE_Type *uarte, uint32_t mask)
{
	uarte->interrupts |= mask;
}

void
nrf_uarte_int_disable(NRF_UARTE_Type *uarte, uint32_t mask)
{
	uarte->interrupts &= ~mask;
}

void
nrf_uarte_shorts_enable(NRF_UARTE_Type *uarte, uint32_t mask)
{
	uarte->shorts |= mask;
}

void
nrf_uarte_shorts_disable(NRF_UARTE_Type *uarte, uint32_t mask)
{
	uarte->shorts &= ~mask;
}

uint32_t
nrf_uarte_event_address_get(const NRF_UARTE_Type *uarte, nrf_uarte_event_t event)
{
	return (ADDRESS(uarte - fake_devices, event));
}

uint32_t
nrf_uarte_task_address_get(const NRF_UARTE_Type *uarte, nrf_uarte_task_t task)
{
	return (ADDRESS(uarte - fake_devices, task));
}

void
nrf_timer_mode_set(NRF_TIMER_Type *timer, uint32_t mode)
{
	expect(mode == (timer == &fake_devices[FAKE_COUNTER] ?
	    NRF_TIMER_MODE_LOW_POWER_COUNTER : NRF_TIMER_MODE_TIMER),
	    "one timer counts bytes and one the time");
}

void
nrf_timer_bit_width_set(NRF_TIMER_Type *timer, uint32_t width)
{
	(void)timer;
	expect(width == NRF_TIMER_BIT_WIDTH_32, "32 bits");
}

void
nrf_timer_prescaler_set(NRF_TIMER_Type *timer, uint32_t factor)
{
	(void)timer;
	expect(factor == NRF_TIMER_FREQ_1MHz, "microseconds");
}

void
nrf_timer_cc_set(NRF_TIMER_Type *timer, nrf_timer_cc_channel_t channel, uint32_t count)
{
	timer->registers[channel] = count;
}

uint32_t
nrf_timer_cc_get(const NRF_TIMER_Type *timer, nrf_timer_cc_channel_t channel)
{
	return (timer->registers[channel]);
}

void
nrf_timer_task_trigger(NRF_TIMER_Type *timer, nrf_timer_task_t task)
{
	do_timer_task((uint32_t)(timer - fake_devices), task);
}

void
nrf_timer_event_clear(NRF_TIMER_Type *timer, nrf_timer_event_t event)
{
	timer->events[event] = false;
}

void
nrf_timer_int_enable(NRF_TIMER_Type *timer, uint32_t mask)
{
	timer->interrupts |= mask;
}

uint32_t
nrf_timer_event_address_get(const NRF_TIMER_Type *timer, nrf_timer_event_t event)
{
	return (ADDRESS(timer - fake_devices, event));
}

uint32_t
nrf_timer_task_address_get(const NRF_TIMER_Type *timer, nrf_timer_task_t task)
{
	return (ADDRESS(timer - fake_devices, task));
}

int
nrfx_gppi_conn_alloc(uint32_t event, uint32_t task, nrfx_gppi_handle_t *handle)
{
	expect(wire_count < WIRES, "a wire for each pair");
	wires[wire_count].event = event;
	wires[wire_count].task = task;
	*handle = wire_count++;
	return (0);
}

void
nrfx_gppi_conn_enable(nrfx_gppi_handle_t handle)
{
	wires[handle].on = true;
}

/* ---- the pads ---- */

void
nrf_gpio_cfg(uint32_t pad, uint32_t direction, uint32_t input, uint32_t pull,
    uint32_t drive, uint32_t sense)
{
	const bool driven = direction == NRF_GPIO_PIN_DIR_OUTPUT;

	expect(pad < FAKE_PADS && sense == NRF_GPIO_PIN_NOSENSE, "a pad of the chip");
	expect(!driven || (pads[pad].high && input == NRF_GPIO_PIN_INPUT_DISCONNECT &&
	    drive == NRF_GPIO_PIN_H0H1), "a pad that sends is high, and strong");
	pads[pad].driven = driven;
	pads[pad].pulled_up = pull == NRF_GPIO_PIN_PULLUP;
}

void
nrf_gpio_pin_set(uint32_t pad)
{
	pads[pad].high = true;
}
