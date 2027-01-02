/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * How late the radio's controller is for its events, and the converter for a read, in
 * the watch's firmware on a Dongle: on_dongle.h.  The link puts each __wrap_ function
 * here in place of the one that it names, which it calls; the controller is built as for
 * the watch.
 *
 *   lll_preempt_calc   the controller asks it at the end of each preparation of an event of
 *                      the radio whether that came too late, and leaves it out where it did.  It
 *                      goes by the event's begin, which lies nine ticks of the slow clock
 *                      ahead of the radio's: a preparation that ends up to seven behind
 *                      it is in time
 *   radio_is_ready     the controller asks it when it has the next packet ready between
 *                      two of an event, and asserts where the radio was faster: a timer,
 *                      whose count the radio has kept at each packet's end, says how much
 *                      of the 150 microseconds between two is gone.  It keeps no clock on
 *                      that the watch has off: the fast crystal runs from boot on
 *   smlm_analog_count  a read, which looks for its conversion once
 *   z_impl_k_poll_signal_raise
 *                      the converter's driver tells the end of a conversion by it
 *   smlm_zephyr_fault_record
 *                      Zephyr's fatal error, which a failed assertion is too
 *
 * What a load start has measured is said by the start behind it, whose program has a
 * console, so it lies beside the first stage's record.  A failed assertion ends its start:
 * what that one had measured is kept, and said as failed.  A line can stand in the middle
 * of one of the firmware's report, which is said again.
 */

#include <string.h>

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include <mdk/nrf.h>

#include "analog.h"
#include "board.h"
#include "on_dongle.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_ready.h"

struct ull_hdr;

/* Of the controller, whose headers are its own. */
uint32_t	ticker_ticks_now_get(void);

uint32_t	__real_lll_preempt_calc(struct ull_hdr *ull, uint8_t ticker,
		    uint32_t at);
uint32_t	__wrap_lll_preempt_calc(struct ull_hdr *ull, uint8_t ticker,
		    uint32_t at);
uint32_t	__real_radio_is_ready(void);
uint32_t	__wrap_radio_is_ready(void);
uint32_t	__real_smlm_analog_count(uint32_t input,
		    smlm_analog_scale_t scale);
uint32_t	__wrap_smlm_analog_count(uint32_t input,
		    smlm_analog_scale_t scale);
int		__real_z_impl_k_poll_signal_raise(struct k_poll_signal *signal,
		    int result);
int		__wrap_z_impl_k_poll_signal_raise(struct k_poll_signal *signal,
		    int result);
void		__real_smlm_zephyr_fault_record(const smlm_zephyr_fault_t *fault);
void		__wrap_smlm_zephyr_fault_record(const smlm_zephyr_fault_t *fault);

enum {
	/* Parts by how far ahead of its begin an event is ready, the last with all above. */
	PARTS = 12,
	PART_TICKS = 4,
	COUNTER_BITS = 24,
	COUNTER = (1 << COUNTER_BITS) - 1,
	HALF_COUNTER = 1 << (COUNTER_BITS - 1),
	/* One of the chip's channels for events, the controller's with a coded rate alone. */
	CHANNEL = 19,
	/* The timer's counts that are kept. */
	NOW = 0,
	PACKET_END = 1,
	TO_MICROSECONDS = 4,	/* the timer's prescaler: 16 MHz over 2 to the 4th */
	CYCLES_PER_US = 64,
	LINE_BYTES = 256,
	MOST_DIGITS = 10,	/* of a word in decimal, the lowest base here */
	MEASURES_AT = 0x100,
	MEASURES_MARK = 0x5EA50E50,
};

/* Of the controller in one start. */
typedef struct {
	uint32_t	events;
	uint32_t	late;		/* those that it calls too late */
	uint32_t	behind;		/* those ready behind their begin */
	uint32_t	most_behind;	/* ticks of the slow clock */
	uint32_t	least_ahead;
	uint32_t	ahead[PARTS];
	uint32_t	turns;		/* between two packets of an event */
	uint32_t	missed;		/* those for which the radio was faster */
	uint32_t	most_turn_us;
} smlm_times_t;

typedef struct {
	uint32_t	mark;
	uint32_t	file;
	smlm_times_t	load;		/* the last load start */
	smlm_times_t	run;		/* the last start behind a load */
	smlm_times_t	failed;		/* the last start that a fault ended */
	uint32_t	faults;
	uint32_t	reason;		/* of the last one, with where it was */
	uint32_t	pc;
	uint32_t	lr;
} smlm_measures_t;

#define	MEASURES						\
	((volatile smlm_measures_t *)((uintptr_t)SMLM_REHEARSAL + MEASURES_AT))

BUILD_ASSERT(sizeof(smlm_rehearsal_t) <= MEASURES_AT);
BUILD_ASSERT(!IS_ENABLED(CONFIG_BT_CTLR_PHY_CODED), "the channel is the controller's");

/* Of the converter in this start.  A read asks and waits on the engine thread. */
static struct {
	volatile bool		asked;
	volatile bool		ended;
	volatile uint32_t	ended_at;
	uint32_t		reads;
	uint32_t		missed;
	uint32_t		least_left;	/* cycles, of a read's time */
	uint32_t		most_taken;	/* cycles, of a conversion with its asking */
} converter = { .least_left = UINT32_MAX };

/* ---- the radio's controller --------------------------------------------- */

static volatile smlm_times_t	*of_this_start;

/* Those of this start, which begin with nothing at its first event. */
static volatile smlm_times_t *
times(void)
{
	if (of_this_start == NULL) {
		of_this_start = smlm_radio_console_takes() ? &MEASURES->load :
		    &MEASURES->run;
		*of_this_start = (smlm_times_t){ .least_ahead = COUNTER };
	}
	return (of_this_start);
}

uint32_t
__wrap_lll_preempt_calc(struct ull_hdr *ull, uint8_t ticker, uint32_t at)
{
	const uint32_t behind = (ticker_ticks_now_get() - at) & COUNTER;
	const uint32_t overhead = __real_lll_preempt_calc(ull, ticker, at);
	volatile smlm_times_t *const of = times();

	of->events++;
	if (overhead != 0)
		of->late++;
	if ((behind & HALF_COUNTER) != 0) {
		of->least_ahead = MIN(of->least_ahead, COUNTER + 1 - behind);
		of->ahead[MIN((COUNTER + 1 - behind) / PART_TICKS, PARTS - 1)]++;
	} else {
		of->behind++;
		of->most_behind = MAX(of->most_behind, behind);
	}
	return (overhead);
}

uint32_t
__wrap_radio_is_ready(void)
{
	const uint32_t ready = __real_radio_is_ready();
	volatile smlm_times_t *const of = times();
	uint32_t us;

	NRF_TIMER3->TASKS_CAPTURE[NOW] = 1;
	us = NRF_TIMER3->CC[NOW] - NRF_TIMER3->CC[PACKET_END];
	of->turns++;
	if (ready != 0)
		of->missed++;
	if (us > of->most_turn_us)
		of->most_turn_us = us;
	return (ready);
}

/* ---- the converter ------------------------------------------------------ */

int
__wrap_z_impl_k_poll_signal_raise(struct k_poll_signal *signal, int result)
{
	if (converter.asked && !converter.ended) {
		converter.ended_at = DWT->CYCCNT;
		converter.ended = true;
	}
	return (__real_z_impl_k_poll_signal_raise(signal, result));
}

uint32_t
__wrap_smlm_analog_count(uint32_t input, smlm_analog_scale_t scale)
{
	uint32_t begun, count, left;

	/*
	 * The battery's pad is at nothing here: pulled up it reads the full scale, so a
	 * count of zero is a conversion that the read did not see.
	 */
	NRF_P0->PIN_CNF[SMLM_ZEPHYR_BATTERY] =
	    GPIO_PIN_CNF_INPUT_Disconnect << GPIO_PIN_CNF_INPUT_Pos |
	    GPIO_PIN_CNF_PULL_Pullup << GPIO_PIN_CNF_PULL_Pos;
	converter.ended = false;
	converter.asked = true;
	begun = DWT->CYCCNT;
	count = __real_smlm_analog_count(input, scale);
	left = DWT->CYCCNT;
	converter.asked = false;
	converter.reads++;
	if (!converter.ended || count == 0) {
		converter.missed++;
		return (count);
	}
	left -= converter.ended_at;
	converter.least_left = MIN(converter.least_left, left);
	converter.most_taken = MAX(converter.most_taken,
	    converter.ended_at - begun);
	return (count);
}

/* ---- the record and the console ----------------------------------------- */

void
__wrap_smlm_zephyr_fault_record(const smlm_zephyr_fault_t *fault)
{
	volatile smlm_measures_t *const all = MEASURES;
	uint32_t word;

	all->faults++;
	if (of_this_start != NULL)
		all->failed = *of_this_start;
	all->reason = fault->reason;
	for (word = 0; word < fault->count; word++) {
		if (strcmp(fault->words[word].name, "fault pc") == 0)
			all->pc = fault->words[word].value;
		if (strcmp(fault->words[word].name, "fault lr") == 0)
			all->lr = fault->words[word].value;
	}
	__real_smlm_zephyr_fault_record(fault);
}

/*
 * The line that is said.  It is put together here, since Zephyr's own formatter, which
 * nothing of the watch's firmware needs, takes more flash than all of the measures.
 */
static struct {
	char		text[LINE_BYTES];
	uint32_t	bytes;
} line;

static void
put(char c)
{
	if (line.bytes < LINE_BYTES)
		line.text[line.bytes++] = c;
}

static void
put_text(const char *text)
{
	while (*text != '\0')
		put(*text++);
}

static void
put_number(uint32_t value, uint32_t base)
{
	char digits[MOST_DIGITS];
	uint32_t count = 0;

	do {
		digits[count++] = "0123456789abcdef"[value % base];
		value /= base;
	} while (value != 0);
	while (count != 0)
		put(digits[--count]);
}

static void
put_decimal(const char *name, uint32_t value)
{
	put_text(name);
	put_number(value, 10);
}

static void
put_hex(const char *name, uint32_t value)
{
	put_text(name);
	put_number(value, 16);
}

static void
put_times(const char *name, const volatile smlm_times_t *of)
{
	uint32_t n;

	put_text(name);
	put_decimal(" events=", of->events);
	put_decimal(" late=", of->late);
	put_decimal(" turns=", of->turns);
	put_decimal(" missed=", of->missed);
	put_decimal(" turn_us=", of->most_turn_us);
	put_decimal(" behind=", of->behind);
	put_decimal(" most=", of->most_behind);
	put_decimal(" least=", of->least_ahead);
	for (n = 0; n < PARTS; n++)
		put_decimal(n == 0 ? " ahead=" : ",", of->ahead[n]);
}

/* The converter's reads in this start, the watchdog's resets and the last fault. */
static void
put_reads_and_faults(const volatile smlm_measures_t *all)
{
	put_hex("file=", all->file);
	put_hex(" cache=", SMLM_REHEARSAL->cache);
	put_decimal(" reads=", converter.reads);
	put_decimal(" missed=", converter.missed);
	put_decimal(" left_us=", converter.reads == converter.missed ? 0 :
	    converter.least_left / CYCLES_PER_US);
	put_decimal(" taken_us=", converter.most_taken / CYCLES_PER_US);
	put_decimal(" watchdog=", SMLM_REHEARSAL->watchdog_resets);
	put_decimal(" faults=", all->faults);
	put_decimal(" reason=", all->reason);
	put_hex(" pc=", all->pc);
	put_hex(" lr=", all->lr);
}

void
smlm_on_dongle_say(void)
{
	static uint32_t next;
	const volatile smlm_measures_t *const all = MEASURES;
	const uint32_t opening = smlm_zephyr_usb_opening();

	line.bytes = 0;
	put_text("\nmeasured ");
	switch (next++ % 4) {
	case 0:
		put_times("load", &all->load);
		break;
	case 1:
		put_times("run", &all->run);
		break;
	case 2:
		put_times("failed", &all->failed);
		break;
	default:
		put_reads_and_faults(all);
		break;
	}
	put('\n');
	if (opening != 0)
		(void)smlm_zephyr_usb_offer(opening, (const uint8_t *)line.text,
		    line.bytes);
}

static int
begin_measures(void)
{
	volatile smlm_measures_t *const all = MEASURES;

	if (all->mark != MEASURES_MARK || all->file != SMLM_REHEARSAL_FILE) {
		*all = (smlm_measures_t){ 0 };
		all->file = SMLM_REHEARSAL_FILE;
		all->mark = MEASURES_MARK;
	}
	CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
	NRF_TIMER3->BITMODE = TIMER_BITMODE_BITMODE_32Bit << TIMER_BITMODE_BITMODE_Pos;
	NRF_TIMER3->PRESCALER = TO_MICROSECONDS;
	NRF_TIMER3->TASKS_START = 1;
	NRF_PPI->CH[CHANNEL].EEP = (uint32_t)&NRF_RADIO->EVENTS_END;
	NRF_PPI->CH[CHANNEL].TEP = (uint32_t)&NRF_TIMER3->TASKS_CAPTURE[PACKET_END];
	NRF_PPI->CHENSET = 1u << CHANNEL;
	return (0);
}

SYS_INIT(begin_measures, EARLY, 0);
