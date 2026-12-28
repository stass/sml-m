/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's block of a HUB75 panel (hub75_block.c, compiled in here) over two DMA
 * channels that are none: on a Cortex-M33 of QEMU's, whose memory stands for the
 * registers, the channels are carried out here by the datasheet's rules, some steps at
 * each access of the block's to them.  A channel moves a word in two halves, of which the
 * write lands some steps after the read; a write to a channel's fourth register triggers
 * it; an ended channel triggers the one it leads to, and so does an aborted one that is
 * still on.
 *
 * It shows what the list makes the channels do, and that nothing moves after a stop, at
 * whatever step that comes; and, under the panel's driver and with the port's clock.c
 * compiled in here too, that the port's quiesce stops the list of an engine that is given
 * up, and that no channel reads the panel's place once the port is quiet, when its memory
 * may be another engine's.  The state machine's program and the time that a channel waits
 * for it are not in it.
 */

#include <stdint.h>
#include <string.h>

#include "hardware/regs/dreq.h"
#include "hardware/structs/dma.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/pio.h"
#include "hardware/structs/pwm.h"
#include "hardware/structs/sio.h"
#include "hardware/structs/timer.h"

#include "hub75.h"
#include "semihost.h"

enum { FIRST = SMLM_HUB75_CHANNEL, CHANNELS = 2, LISTS = 2,
	PLANE = SMLM_HUB75_PLANE_WORDS / 2 };

/* A channel, whose registers the processor and the other channel write. */
typedef struct channel {
	uint32_t	from, to, count, reload, control;
	bool		active;
	uint32_t	lands_in;	/* steps until the write; 0 for none */
	uint32_t	landing, value;
} channel_t;

/* All that is written; from the start of the machine's memory. */
typedef struct state {
	dma_hw_t		dma;
	dma_debug_hw_t		debug;
	pio_hw_t		pio;
	io_bank0_hw_t		io;
	pads_bank0_hw_t		pads;
	sio_hw_t		sio;
	pwm_hw_t		pwm;
	timer_hw_t		timer;
	channel_t		channels[CHANNELS];
	uint32_t		aborting, raised;
	bool			inside;		/* the channels are at work */
	/* The test's. */
	uint32_t		flight;		/* the steps of a write */
	uint32_t		sent;		/* words to the state machine */
	uint32_t		sending;	/* the list that they must be of, if any */
	uint32_t		next;		/* and the one after it */
	uint32_t		writes;		/* of either channel */
	bool			handed_on;	/* the panel's place */
	smlm_hub75_list_t	lists[LISTS];
	uint32_t		words[LISTS][SMLM_HUB75_TRANSFERS + PLANE];
} state_t;

#define	S	((state_t *)0x30000000u)

static dma_hw_t	*look(void);
static timer_hw_t	*timer(void);

#undef dma_hw
#undef dma_debug_hw
#undef pio1_hw
#undef io_bank0_hw
#undef pads_bank0_hw
#undef sio_hw
#undef pwm_hw
#undef timer0_hw
#define	dma_hw		look()
#define	dma_debug_hw	(&S->debug)
#define	pio1_hw		(&S->pio)
#define	io_bank0_hw	(&S->io)
#define	pads_bank0_hw	(&S->pads)
#define	sio_hw		(&S->sio)
#define	pwm_hw		(&S->pwm)
#define	timer0_hw	timer()

/* The atomic views of a register lie elsewhere on the chip. */
#define	hw_set_bits(place, bits)	(*(place) |= (bits))
#define	hw_clear_bits(place, bits)	(*(place) &= ~(uint32_t)(bits))
#define	hw_xor_bits(place, bits)	(*(place) ^= (bits))

#include "hub75_block.c"
#include "clock.c"
#include "shared_alarm.c"
#include "panel.h"

/* What the load reserves for the panel, in the machine's larger memory. */
static smlm_hub75_place_t reserved;

/* A bit that the chip's words here never have: without it one was written. */
#define	UNWRITTEN	(1u << 31)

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
	must(false, "the stop did not end within its bound");
	for (;;)
		;
}

/* Starts a channel that is on and at rest. */
static void
trigger(uint32_t i)
{
	channel_t *const c = &S->channels[i];

	if ((c->control & CONTROL(EN)) == 0 || c->active)
		return;
	c->active = true;
	c->count = (S->aborting >> i & 1) != 0 ? 0 : c->reload;
}

static void
set_control(uint32_t i, uint32_t value)
{
	S->channels[i].control =
	    value & ~(NO_ERRORS | CONTROL(AHB_ERROR) | CONTROL(BUSY));
}

/* A word for the state machine: the next one of the list that is sent. */
static void
take_word(uint32_t value)
{
	const uint32_t place = S->sent / PLANE, word = S->sent % PLANE;

	if (S->sending == LISTS)
		return;
	must(value == S->words[S->sending][place + word], "a word of another place");
	if (++S->sent == SMLM_HUB75_TRANSFERS * PLANE) {
		S->sent = 0;
		S->sending = S->next;
	}
}

static void
land(uint32_t to, uint32_t value)
{
	const uint32_t registers = address(&S->dma.ch[FIRST]);
	const uint32_t bytes = sizeof(dma_channel_hw_t);
	const uint32_t i = (to - registers) / bytes;
	channel_t *const c = &S->channels[i % CHANNELS];

	S->writes++;
	if (to == address(&S->pio.txf[0])) {
		take_word(value);
		return;
	}
	must(to >= registers && i < CHANNELS && (to - registers) % bytes < 16,
	    "a channel writes where it must not");
	switch ((to - registers) % bytes / sizeof(uint32_t)) {
	case 0:
		c->from = value;
		return;
	case 1:
		c->to = value;
		return;
	case 2:
		c->count = c->reload = value;
		return;
	default:
		set_control(i, value);
		trigger(i);
	}
}

/* A channel with nothing left to do, by itself or by its abort. */
static void
end(uint32_t i)
{
	channel_t *const c = &S->channels[i];
	const uint32_t next = (c->control >> DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB & 0xf) -
	    FIRST;
	const bool was_on = (c->control & CONTROL(EN)) != 0;

	c->active = false;
	S->aborting &= ~(1u << i);
	if (!was_on)
		return;
	if ((c->control & CONTROL(IRQ_QUIET)) == 0)
		S->raised |= 1u << (FIRST + i);
	must(next < CHANNELS, "a channel leads to one that is not the panel's");
	if (next != i)
		trigger(next);
}

static void
read_word(channel_t *c)
{
	const uint32_t ring = c->control >> DMA_CH0_CTRL_TRIG_RING_SIZE_LSB & 0xf;
	const uint32_t mask = ring == 0 ? ~0u : (1u << ring) - 1;

	must((c->control & DMA_CH0_CTRL_TRIG_DATA_SIZE_BITS) == WORDS &&
	    c->from % 4 == 0 && c->to % 4 == 0, "a transfer that is not of words");
	must(ring == 0 || (c->control & CONTROL(RING_SEL)) != 0, "a ring of reads");
	must(!S->handed_on || c->from - address(&reserved) >= sizeof(reserved),
	    "a channel reads memory that was handed on");
	c->value = *(const volatile uint32_t *)(uintptr_t)c->from;
	c->landing = c->to;
	c->lands_in = S->flight;
	c->count--;
	if ((c->control & CONTROL(INCR_READ)) != 0)
		c->from += 4;
	if ((c->control & CONTROL(INCR_WRITE)) != 0)
		c->to = (c->to & ~mask) | ((c->to + 4) & mask);
}

static void
step(void)
{
	for (uint32_t i = 0; i < CHANNELS; i++) {
		channel_t *const c = &S->channels[i];

		if (c->lands_in != 0 && --c->lands_in == 0)
			land(c->landing, c->value);
		if (c->lands_in != 0)
			continue;
		if ((S->aborting >> i & 1) != 0) {
			end(i);
			continue;
		}
		if (!c->active)
			continue;
		if (c->count == 0)
			end(i);
		else if ((c->control & CONTROL(EN)) != 0)
			read_word(c);
	}
}

/* Puts the channels' registers where the block reads them. */
static void
publish(void)
{
	for (uint32_t i = 0; i < CHANNELS; i++) {
		const channel_t *const c = &S->channels[i];
		dma_channel_hw_t *const r = &S->dma.ch[FIRST + i];
		const uint32_t control = c->control |
		    (c->active || c->lands_in != 0 ? CONTROL(BUSY) : 0);

		r->read_addr = c->from;
		r->write_addr = c->to;
		r->transfer_count = c->count;
		r->ctrl_trig = r->al1_ctrl = control;
	}
	*(volatile uint32_t *)&S->dma.abort = S->aborting << FIRST | UNWRITTEN;
	S->dma.intr = S->raised | UNWRITTEN;
}

/* Takes what the processor wrote since the last look. */
static void
take_writes(void)
{
	const uint32_t aborts = *(volatile uint32_t *)&S->dma.abort;
	const uint32_t taken = S->dma.intr;

	for (uint32_t i = 0; i < CHANNELS; i++) {
		channel_t *const c = &S->channels[i];
		dma_channel_hw_t *const r = &S->dma.ch[FIRST + i];
		const uint32_t control = c->control |
		    (c->active || c->lands_in != 0 ? CONTROL(BUSY) : 0);

		if (r->read_addr != c->from)
			c->from = r->read_addr;
		if (r->write_addr != c->to)
			c->to = r->write_addr;
		if (r->transfer_count != c->count)
			c->count = c->reload = r->transfer_count;
		if (r->al1_ctrl != control) {
			set_control(i, r->al1_ctrl);
		} else if (r->ctrl_trig != control) {
			must(!S->channels[0].active && !S->channels[1].active,
			    "started while it sends");
			set_control(i, r->ctrl_trig);
			trigger(i);
		}
	}
	if ((aborts & UNWRITTEN) == 0) {
		S->aborting |= aborts >> FIRST;
		for (uint32_t i = 0; i < CHANNELS; i++)
			if ((S->aborting >> i & 1) != 0)
				S->channels[i].count = 0;
	}
	if ((taken & UNWRITTEN) == 0)
		S->raised &= ~taken;
}

static void
run(uint32_t steps)
{
	take_writes();
	while (steps-- != 0)
		step();
	publish();
}

static dma_hw_t *
look(void)
{
	run(1);
	return (&S->dma);
}

/* No alarm is ever armed, so what is written to these two is taken back at once. */
static timer_hw_t *
timer(void)
{
	S->timer.armed = 0;
	S->timer.intr = 0;
	return (&S->timer);
}

/* All at rest, and two lists that lead to themselves, each with words of its own. */
static void
begin(uint32_t flight)
{
	volatile uint32_t *const all = (volatile uint32_t *)S;

	for (uint32_t i = 0; i < sizeof(state_t) / sizeof(all[0]); i++)
		all[i] = 0;
	publish();
	S->flight = flight;
	for (uint32_t l = 0; l < LISTS; l++) {
		for (uint32_t i = 0; i < SMLM_HUB75_TRANSFERS + PLANE; i++)
			S->words[l][i] = (l + 1) << 16 | i;
		for (uint32_t place = 0; place < SMLM_HUB75_TRANSFERS; place++)
			smlm_hub75_block_plane(&S->lists[l], place,
			    (const uint16_t *)&S->words[l][place]);
		smlm_hub75_block_link(&S->lists[l], &S->lists[l]);
	}
}

/* Goes on until a list ends, whose end must come, and to the first words after it. */
static void
run_past_end(uint32_t after)
{
	uint32_t steps = 0;

	while ((S->raised & 1u << FIRST) == 0) {
		run(1);
		must(++steps < 4 * S->flight * SMLM_HUB75_TRANSFERS * PLANE,
		    "no list ends");
	}
	run(after);
}

static smlm_hub75_end_t
run_to_end(uint32_t list, uint32_t after)
{
	run_past_end(after);
	return (smlm_hub75_block_ended(&S->lists[list]));
}

/* Round and round one list, over to the other, and round that. */
static void
test_list(void)
{
	smlm_hub75_list_t *const first = &S->lists[0], *const second = &S->lists[1];

	begin(1);
	smlm_hub75_block_start(first);
	must(smlm_hub75_block_ended(first) == SMLM_HUB75_NO_END, "an end at once");
	must(run_to_end(0, 20) == SMLM_HUB75_END_IN, "not in the list that it sends");
	must(smlm_hub75_block_ended(first) == SMLM_HUB75_NO_END, "an end twice");
	must(run_to_end(1, 20) == SMLM_HUB75_END, "in the list that it does not send");
	smlm_hub75_block_link(second, second);
	smlm_hub75_block_link(first, second);
	S->next = 1;
	must(run_to_end(1, 20) == SMLM_HUB75_END_IN, "not in the list handed over");
	must(S->sending == 1, "still in the old list");
	/* Two ends that are read as one. */
	(void)run_to_end(1, 3 * SMLM_HUB75_TRANSFERS * PLANE);
	must(smlm_hub75_block_ended(second) == SMLM_HUB75_NO_END, "two ends of two");
}

/* What the reading channel's place says, at each boundary of a list. */
static void
test_places(void)
{
	const smlm_hub75_list_t *const list = &S->lists[0];
	const uint32_t first = address(list->planes), link = address(&list->link);
	const struct {
		uint32_t		place;
		smlm_hub75_end_t	end;
	} cases[] = {
		{ first - 4, SMLM_HUB75_END },
		/* Where the channel goes on from a link, and what may precede it. */
		{ first, SMLM_HUB75_END },
		{ first + 4, SMLM_HUB75_END_IN },
		{ link, SMLM_HUB75_END_IN },
		/* Past the link, whose word may lead to another list. */
		{ link + sizeof(list->link), SMLM_HUB75_END },
		{ address(S->lists[1].planes) + 4, SMLM_HUB75_END },
	};

	begin(1);
	for (uint32_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		S->channels[1].from = cases[i].place;
		S->raised = 1u << FIRST;
		publish();
		must(smlm_hub75_block_ended(list) == cases[i].end,
		    "a place is taken for another");
	}
}

/* The pads: the enable line high by the processor but where the words have it. */
static void
must_be_dark(bool sends)
{
	const uint32_t others = sends ? IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PIO1_0 :
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0;

	must(S->io.io[SMLM_PANEL_DARK].ctrl ==
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0 &&
	    S->pads.io[SMLM_PANEL_DARK] == SMLM_CHIP_PAD_REST, "not held dark");
	for (uint32_t pad = 0; pad < SMLM_PANEL_DARK; pad++)
		must(S->io.io[pad].ctrl == others, "the block has other pads");
}

static void
must_be_at_rest(const char *what)
{
	const uint32_t writes = S->writes;

	run(200);
	must(S->writes == writes && !S->channels[0].active &&
	    !S->channels[1].active, what);
}

/* A stop after steps of list: nothing of the DMA moves, and none is reported. */
static void
stop_after(const smlm_hub75_list_t *list, uint32_t flight, uint32_t steps)
{
	S->flight = flight;
	S->sent = S->sending = S->next = 0;
	smlm_hub75_block_start(list);
	must_be_dark(true);
	run(steps);
	smlm_hub75_block_light();
	must(S->io.io[SMLM_PANEL_DARK].ctrl ==
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PIO1_0, "the words have no light");
	(void)smlm_hub75_block_stop();
	must_be_dark(false);
	must_be_at_rest("a channel moves after the stop");
	must(smlm_hub75_block_ended(list) == SMLM_HUB75_NO_END,
	    "an end is reported after the stop");
}

static void
test_stops(void)
{
	smlm_hub75_list_t *const list = &S->lists[0], *const link = &S->lists[1];

	for (uint32_t flight = 1; flight <= 5; flight++) {
		/* The steps of a word, and of all of a plane. */
		const uint32_t plane = PLANE * flight;

		begin(flight);
		link->planes[0] = link->link;
		for (uint32_t steps = 0; steps < 60; steps++) {
			stop_after(list, flight, steps);
			stop_after(list, flight, plane + steps);
			stop_after(link, flight, steps);
		}
	}
}

/* An error that halted a channel: no end is believed, and a stop clears it. */
static void
test_error(void)
{
	begin(1);
	smlm_hub75_block_start(&S->lists[0]);
	run(100);
	S->channels[0].control |= CONTROL(AHB_ERROR) | CONTROL(READ_ERROR);
	S->raised = 1u << FIRST;
	publish();
	must(smlm_hub75_block_failed(), "an error unseen");
	must(smlm_hub75_block_ended(&S->lists[0]) == SMLM_HUB75_NO_END,
	    "an error taken for an end");
	(void)smlm_hub75_block_stop();
	must(!smlm_hub75_block_failed(), "an error of before the stop");
}

/* The panel under its driver, as a board has it. */
SMLM_RP2350_OWN_PANEL(panel);
static const smlm_device_t table[] = {
	SMLM_HUB75_ENTRY(0, "HUB75", SMLM_PANEL_DARK, panel)
};

void
smlm_pin_release(uint32_t pin)
{
	(void)pin;
	must(false, "the panel's line was let go");
}

void
smlm_color_led_ring(void)
{
}

/* The load of an engine, which clears the place, and the start of its apps. */
static void
configure(void)
{
	static const int64_t parameters[] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] =
		    SMLM_KINDS_WORD_ColorLed_strip_order_default,
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = SMLM_HUB75_PIXELS,
	};

	must(smlm_rp2_quiet(), "not quiet before the load");
	S->handed_on = false;
	memset(&reserved, 0, sizeof(reserved));
	smlm_color_led_configure(table[0].state, NULL, &reserved, parameters, NULL,
	    SMLM_KINDS_END_ColorLed_strip_off);
}

/* Whether the frame was the program's. */
static bool
set_pixel(void)
{
	return (smlm_color_led_calls[SMLM_KINDS_OPERATION_ColorLed_strip_set](
	    &reserved, 0, 0xffffff, 0) == 0);
}

static void
show(void)
{
	must(smlm_color_led_calls[SMLM_KINDS_OPERATION_ColorLed_strip_show](
	    &reserved, 0, 0, 0) == 0, "a show is refused");
}

/* Another's words where the place was, which no channel may read. */
static void
hand_on(void)
{
	S->handed_on = true;
	memset(&reserved, 0xa5, sizeof(reserved));
	run(200);
}

/*
 * An engine given up while a show awaits its proof, which never comes: its panel's reset
 * waits, and behind the port's quiesce nothing moves, nothing waits and the panel is dark.
 * Whoever finds the port quiet takes the memory.
 */
static void
give_up(void)
{
	smlm_color_led_reset(&reserved,
	    SMLM_KINDS_END_ColorLed_strip_off);
	must(!set_pixel(), "the reset waits for no proof");
	smlm_core_lines_off_but(0);
	if (smlm_rp2_quiet()) {
		hand_on();
		must(false, "quiet while the list is sent");
	}
	smlm_rp2_quiesce();
	must_be_at_rest("a channel moves after the quiesce");
	must(smlm_rp2_quiet(), "not quiet after the quiesce");
	must_be_dark(false);
	must(set_pixel(), "the reset waits after the quiesce");
	hand_on();
}

static void
give_up_after(uint32_t steps)
{
	configure();
	show();
	run(steps);
	give_up();
}

/*
 * The next engine's first picture is lit once its list is proved, and stays so until
 * that engine is given up in its second show.
 */
static void
show_next(void)
{
	configure();
	show();
	for (uint32_t ends = 0; ends < 3; ends++) {
		run_past_end(20);
		smlm_hub75_interrupted(&panel_panel);
	}
	must(set_pixel(), "no proof for the next engine");
	must(S->io.io[SMLM_PANEL_DARK].ctrl ==
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PIO1_0, "the next engine's panel is dark");
	show();
	run(50);
	give_up();
}

/*
 * A channel fails on its way, wherever it is, and the port quiesces before the
 * handler of the error or behind it: the frames' memory can be handed on.
 */
static void
test_error_given_up(void)
{
	begin(3);
	S->sending = LISTS;
	for (uint32_t i = 0; i < 2 * 400; i++) {
		const uint32_t channel = i / 400, steps = i % 400;

		configure();
		show();
		run(steps);
		S->channels[channel].control |= CONTROL(AHB_ERROR) |
		    CONTROL(READ_ERROR);
		S->raised = 1u << FIRST;
		publish();
		if (steps % 2 != 0)
			smlm_hub75_interrupted(&panel_panel);
		smlm_rp2_quiesce();
		must(smlm_rp2_quiet(), "not quiet after an error");
		hand_on();
		must_be_at_rest("moves after an error");
	}
}

static void
test_given_up(void)
{
	for (uint32_t flight = 1; flight <= 5; flight += 2) {
		begin(flight);
		S->sending = LISTS;
		for (uint32_t steps = 0; steps < 60; steps++) {
			give_up_after(steps);
			give_up_after(PLANE * flight + steps);
		}
		show_next();
	}
}

[[noreturn]] void
smlm_qualify_reset(void)
{
	test_list();
	test_places();
	test_stops();
	test_error();
	test_given_up();
	test_error_given_up();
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
