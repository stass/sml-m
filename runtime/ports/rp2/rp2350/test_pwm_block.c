/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's PWM outputs (pwm.c, compiled in here) under the driver that programs use,
 * with the writes that they make (pwm_block.h), over registers that are none: on a
 * Cortex-M33 of QEMU's, whose memory stands for them.
 *
 * Each access to a slice or a pad goes by a call here, which looks at what the accesses
 * before it left, and so follows what the slice gives its outputs at every step of a
 * load.  A stopped slice is followed by each of two readings, since the datasheet
 * states neither: one that takes a level when it is written, and one that takes it
 * when it wraps.  By both the pad stays low from the instant it gets the slice to the
 * new wave's first count, but under a full level.  A slice that runs takes a last count
 * only when it wraps, so no write of a load but the start meets one that does.
 *
 * So are engines in turn: one that holds a wave, and the next on another pad of the
 * slice; and one that is given up with loads due, whose arena no wrap reaches behind
 * the port's quiesce.  The memory does not count, so the test makes the wraps.
 */

#include <stdint.h>
#include <string.h>

#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/pwm.h"
#include "hardware/structs/sio.h"
#include "hardware/structs/timer.h"
#include "hardware/sync.h"

#include "board.h"
#include "semihost.h"

static pwm_hw_t		pwm;
static io_bank0_hw_t	io;
static pads_bank0_hw_t	pads;
static sio_hw_t		sio;
static timer_hw_t	timer;

static pwm_hw_t		*look_at_slices(void);
static io_bank0_hw_t	*look_at_pads(void);
static timer_hw_t	*timer_at_rest(void);

#undef pwm_hw
#undef io_bank0_hw
#undef pads_bank0_hw
#undef sio_hw
#undef timer0_hw
#define	pwm_hw		look_at_slices()
#define	io_bank0_hw	look_at_pads()
#define	pads_bank0_hw	(&pads)
#define	sio_hw		(&sio)
#define	timer0_hw	timer_at_rest()

/* The atomic views of a register lie elsewhere on the chip. */
#define	hw_set_bits(place, bits)	(*(place) |= (bits))
#define	hw_clear_bits(place, bits)	(*(place) &= ~(uint32_t)(bits))

#include "pwm.c"
#include "pin.c"
#include "clock.c"
#include "shared_alarm.c"

extern uint32_t	smlm_qualify_stack_top[];
void		smlm_qualify_reset(void);

static void
must(bool holds, const char *what)
{
	if (holds)
		return;
	smlm_semihost_write(what);
	smlm_semihost_write("\n");
	smlm_semihost_finish(1);
}

void
smlm_rp2_force_reset(void)
{
	must(false, "a reset was forced");
	for (;;)
		;
}

void
smlm_rp2_doorbell_ring(void)
{
}

void
smlm_rp2_panel_stop(void)
{
}

bool
smlm_rp2_panel_rests(void)
{
	return (true);
}

/* The timer, two of whose registers clear the bits that are written to them. */
static timer_hw_t *
timer_at_rest(void)
{
	timer.armed = 0;
	timer.intr = 0;
	return (&timer);
}

/* ---- the slices ---- */

/* When a stopped slice takes a level: as it is written, or not before it wraps. */
typedef enum { AS_WRITTEN, AT_A_WRAP, READINGS } reading_t;

/* The levels of both outputs that each slice goes by, as their register has them. */
static uint32_t taken[READINGS][SMLM_CHIP_PWM_COUNTERS];
/* Each slice as the last look found it. */
static pwm_slice_hw_t seen[SMLM_CHIP_PWM_COUNTERS];
/* The slices that have wrapped since that was forgotten, a bit for each. */
static uint32_t wrapped;
/* Whether a load is followed, and the pad that it may not raise. */
static struct {
	bool		on;
	uint32_t	pad;
} load;

static bool
carries(uint32_t pad)
{
	return ((io.io[pad].ctrl & IO_BANK0_GPIO0_CTRL_FUNCSEL_BITS) >>
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB ==
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PWM_A_0);
}

static uint32_t
level_of(uint32_t levels, uint32_t pad)
{
	return (pad % 2 == 0 ?
	    (levels & PWM_CH0_CC_A_BITS) >> PWM_CH0_CC_A_LSB :
	    (levels & PWM_CH0_CC_B_BITS) >> PWM_CH0_CC_B_LSB);
}

/* Whether the slice gives its output on the pad a high level, by the reading. */
static bool
is_high(reading_t reading, uint32_t pad)
{
	const uint32_t number = SMLM_CHIP_PWM_COUNTER_OF(pad);

	return (pwm.slice[number].ctr < level_of(taken[reading][number], pad));
}

/* Whether a slice that ran at the last look runs still, and with other words. */
static bool
changed_as_it_runs(uint32_t number)
{
	const pwm_slice_hw_t *const now = &pwm.slice[number];
	const pwm_slice_hw_t *const before = &seen[number];

	return ((now->csr & before->csr & PWM_CH0_CSR_EN_BITS) != 0 &&
	    (now->div != before->div || now->top != before->top ||
	    now->ctr != before->ctr || now->cc != before->cc));
}

/* What the writes before this one have made of the slices. */
static pwm_hw_t *
look_at_slices(void)
{
	/* A flag goes by a write of its bit. */
	wrapped &= ~pwm.intr;
	pwm.intr = 0;
	pwm.ints = wrapped & pwm.inte;
	for (uint32_t i = 0; i < SMLM_CHIP_PWM_COUNTERS; i++)
		if ((pwm.slice[i].csr & PWM_CH0_CSR_EN_BITS) == 0)
			taken[AS_WRITTEN][i] = pwm.slice[i].cc;
	must(!load.on || !changed_as_it_runs(SMLM_CHIP_PWM_COUNTER_OF(load.pad)),
	    "a load writes to a slice that runs");
	for (uint32_t i = 0; i < SMLM_CHIP_PWM_COUNTERS; i++)
		seen[i] = pwm.slice[i];
	if (load.on && carries(load.pad)) {
		const pwm_slice_hw_t *const slice =
		    &pwm.slice[SMLM_CHIP_PWM_COUNTER_OF(load.pad)];
		const bool full = level_of(slice->cc, load.pad) > slice->top;

		for (reading_t reading = 0; reading < READINGS; reading++)
			must(full || !is_high(reading, load.pad),
			    "a write of a load raises the pad");
	}
	return (&pwm);
}

static io_bank0_hw_t *
look_at_pads(void)
{
	(void)look_at_slices();
	return (&io);
}

/* A slice's next count is its first. */
static void
wrap(uint32_t number)
{
	pwm_slice_hw_t *const slice = &pwm.slice[number];

	(void)look_at_slices();
	must((slice->csr & PWM_CH0_CSR_EN_BITS) != 0, "a slice stands");
	for (reading_t reading = 0; reading < READINGS; reading++)
		taken[reading][number] = slice->cc;
	slice->ctr = 0;
	wrapped |= 1u << number;
	(void)look_at_slices();
}

/* ---- engines ---- */

enum { HOLD = SMLM_KINDS_END_Pwm_output_hold, PERIOD = 100000, HIGH = 25000 };

/* The pads of slice 0, one of slice 1, the LED's and those of a larger package. */
#define	OUTPUTS(ROW)	\
	ROW(GP0, "GP0", 0)	\
	ROW(GP1, "GP1", 1)	\
	ROW(GP16, "GP16", 16)	\
	ROW(GP2, "GP2", 2)	\
	ROW(LED, "LED", 25)
enum { OUTPUTS(SMLM_PWM_NUMBER) SMLM_PWM_UNIT_GP32, SMLM_PWM_UNIT_GP40 };
static const smlm_device_t entries[] = {
	OUTPUTS(SMLM_RP2_PWM_ENTRY)
#ifdef SMLM_RP2350B
	SMLM_RP2_PWM_ENTRY(GP32, "GP32", 32)
	SMLM_RP2_PWM_ENTRY(GP40, "GP40", 40)
#endif
};
enum { ENTRIES = sizeof(entries) / sizeof(entries[0]) };

/* An engine's memory: the place of each output. */
typedef struct arena {
	alignas(8) uint8_t	places[ENTRIES][sizeof(smlm_rp2_output_t)];
} arena_t;

static uint32_t
pad_of(uint32_t output)
{
	return (smlm_number_of(entries[output].state));
}

static uint32_t
slice_of(uint32_t output)
{
	return (SMLM_CHIP_PWM_COUNTER_OF(pad_of(output)));
}

static void
configure(arena_t *arena, uint32_t output)
{
	memset(arena->places[output], 0, sizeof(arena->places[output]));
	entries[output].configure(entries[output].state, NULL,
	    arena->places[output], NULL, NULL, HOLD);
}

static void
set(arena_t *arena, uint32_t output, uint32_t period, uint32_t high)
{
	must((uint32_t)entries[output].calls[SMLM_KINDS_OPERATION_Pwm_output_set](
	    arena->places[output], period, high, 0) == 0, "a wave is refused");
}

/* The slice has the wave, runs, and begins it at its next count. */
static void
must_begin(uint32_t output, uint32_t period, uint32_t high)
{
	const pwm_slice_hw_t *const slice = &pwm.slice[slice_of(output)];
	smlm_rp2_wave_t wave;

	must(smlm_rp2_wave_of(period, high, &wave), "no such wave");
	must(slice->csr == PWM_CH0_CSR_EN_BITS && slice->top == wave.counts - 1u &&
	    slice->div == (uint32_t)wave.divider << PWM_CH0_DIV_INT_LSB &&
	    level_of(slice->cc, pad_of(output)) == wave.level &&
	    slice->ctr == slice->top, "the slice has not the wave");
	must(carries(pad_of(output)), "the pad has not the slice");
	wrap(slice_of(output));
	for (reading_t reading = 0; reading < READINGS; reading++)
		must(is_high(reading, pad_of(output)) == (wave.level != 0),
		    "the wave's first count");
}

/*
 * The wrap that an output's load waits for, and the handler behind it, which comes
 * count counts later.
 */
static void
follow_load(uint32_t output, uint32_t count)
{
	wrap(slice_of(output));
	pwm.slice[slice_of(output)].ctr = count;
	(void)look_at_slices();
	load.pad = pad_of(output);
	load.on = true;
	smlm_rp2_pwm_irq();
	(void)look_at_slices();
	load.on = false;
	must((pwm.inte >> slice_of(output) & 1u) == 0, "a load is still due");
}

static void
give_up(arena_t *arena, uint32_t output)
{
	entries[output].reset(arena->places[output], HOLD);
	smlm_rp2_quiesce();
}

/* ---- the cases ---- */

/*
 * Loads on a pad that the slice has not and on one that it has, from a short period to
 * a long one and back, and behind an end; with the least high time, the longest that
 * has a low count, and a full one; on both outputs of a slice.
 */
static void
test_loads(void)
{
	static const uint32_t tried[] = { SMLM_PWM_UNIT_GP0, SMLM_PWM_UNIT_LED };
	static const struct {
		uint32_t	period, high;
	} waves[] = {
		{ PERIOD, 7 }, { 20 * PERIOD, 10 * PERIOD }, { PERIOD, PERIOD - 7 },
		{ 1000, 500 }, { 200 * PERIOD, 15 * PERIOD }, { 2 * PERIOD, HIGH },
	};
	static arena_t arena;
	smlm_rp2_wave_t wave;

	must(smlm_rp2_wave_of(PERIOD, 7, &wave) && wave.level == 1 &&
	    smlm_rp2_wave_of(PERIOD, PERIOD - 7, &wave) &&
	    wave.level == wave.counts - 1, "the ends of a high time");
	for (uint32_t i = 0; i < sizeof(tried) / sizeof(tried[0]); i++) {
		const uint32_t output = tried[i];

		configure(&arena, output);
		for (uint32_t j = 0; j < sizeof(waves) / sizeof(waves[0]); j++) {
			set(&arena, output, waves[j].period, waves[j].high);
			follow_load(output, j % 2);
			must_begin(output, waves[j].period, waves[j].high);
		}
		/* The same wave again behind an end, which the slice still makes. */
		entries[output].reset(arena.places[output],
		    SMLM_KINDS_END_Pwm_output_release);
		must(!carries(pad_of(output)), "a released pad has the slice");
		set(&arena, output, 2 * PERIOD, HIGH);
		follow_load(output, 0);
		must_begin(output, 2 * PERIOD, HIGH);
		entries[output].reset(arena.places[output],
		    SMLM_KINDS_END_Pwm_output_low);
		set(&arena, output, PERIOD, PERIOD);
		follow_load(output, 0);
		must_begin(output, PERIOD, PERIOD);
		entries[output].reset(arena.places[output],
		    SMLM_KINDS_END_Pwm_output_high);
		set(&arena, output, PERIOD, 0);
		follow_load(output, 0);
		must_begin(output, PERIOD, 0);
		give_up(&arena, output);
	}
}

/*
 * An engine holds a wave on its output first and is given up, and the next one makes a
 * wave on its output next, of the same slice: the first pad is at rest from that
 * output's configuration on, and no pad but the next output's has the slice.
 */
static void
in_turn(uint32_t first, uint32_t next)
{
	static arena_t given_up, arena;
	const uint32_t pad = pad_of(first);

	configure(&given_up, first);
	set(&given_up, first, PERIOD, HIGH);
	follow_load(first, 0);
	give_up(&given_up, first);
	must(carries(pad), "a held wave has ended");
	configure(&arena, next);
	must(!carries(pad) && pads.io[pad] == SMLM_CHIP_PAD_REST,
	    "the first engine's pad has the slice behind the next one's configuration");
	set(&arena, next, 2 * PERIOD, HIGH);
	follow_load(next, 0);
	must_begin(next, 2 * PERIOD, HIGH);
	for (uint32_t i = 0; i < SMLM_CHIP_PADS; i++)
		must(i == pad_of(next) || !carries(i) ||
		    SMLM_CHIP_PWM_COUNTER_OF(i) != slice_of(next),
		    "another pad has the slice");
	give_up(&arena, next);
}

/*
 * An engine is given up with two loads due.  Nothing is asked of a slice behind the
 * port's quiesce, and behind the next engine's load of a third slice the first two and
 * the memory that the first engine had are as they were.
 */
static void
test_given_up(void)
{
	static arena_t given_up, arena;
	static const uint32_t left[] = { SMLM_PWM_UNIT_GP0, SMLM_PWM_UNIT_GP2 };
	enum { LEFT = sizeof(left) / sizeof(left[0]), NEXT = SMLM_PWM_UNIT_LED,
		WORDS = sizeof(given_up) / sizeof(uint32_t),
		ANOTHERS = 0x01010101 };
	uint32_t *const words = (uint32_t *)&given_up;
	uint32_t tops[LEFT];

	for (uint32_t i = 0; i < LEFT; i++) {
		configure(&given_up, left[i]);
		set(&given_up, left[i], PERIOD, HIGH);
	}
	must(pwm.inte != 0, "no load is due");
	for (uint32_t i = 0; i < LEFT; i++)
		entries[left[i]].reset(given_up.places[left[i]], HOLD);
	smlm_rp2_quiesce();
	must(pwm.inte == 0, "a slice is asked for its wrap behind the quiesce");
	/* Of each place, a pad, a load that is due and a wave. */
	for (uint32_t i = 0; i < WORDS; i++)
		words[i] = ANOTHERS;
	configure(&arena, NEXT);
	set(&arena, NEXT, PERIOD, HIGH);
	for (uint32_t i = 0; i < LEFT; i++) {
		wrap(slice_of(left[i]));
		tops[i] = pwm.slice[slice_of(left[i])].top;
	}
	follow_load(NEXT, 0);
	must_begin(NEXT, PERIOD, HIGH);
	for (uint32_t i = 0; i < LEFT; i++)
		must(pwm.slice[slice_of(left[i])].top == tops[i] &&
		    pwm.slice[slice_of(left[i])].ctr == 0 &&
		    !carries(pad_of(left[i])),
		    "a word that leads into a given-up arena was followed");
	for (uint32_t i = 0; i < WORDS; i++)
		must(words[i] == ANOTHERS, "a given-up arena was written");
	give_up(&arena, NEXT);
}

[[noreturn]] void
smlm_qualify_reset(void)
{
	test_given_up();
	test_loads();
	in_turn(SMLM_PWM_UNIT_GP0, SMLM_PWM_UNIT_GP16);
	in_turn(SMLM_PWM_UNIT_GP16, SMLM_PWM_UNIT_GP0);
	in_turn(SMLM_PWM_UNIT_GP0, SMLM_PWM_UNIT_GP1);
#ifdef SMLM_RP2350B
	in_turn(SMLM_PWM_UNIT_GP32, SMLM_PWM_UNIT_GP40);
#endif
	smlm_semihost_finish(0);
}

[[noreturn]] static void
faulted(void)
{
	smlm_semihost_finish(2);
}

[[gnu::section(".vectors"), gnu::used]]
static const smlm_core_vector_t vectors[] = {
	(smlm_core_vector_t)(uintptr_t)smlm_qualify_stack_top,
	smlm_qualify_reset, faulted, faulted, faulted, faulted, faulted, faulted
};
