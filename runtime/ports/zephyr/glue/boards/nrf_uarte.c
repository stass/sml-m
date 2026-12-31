/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The serial line of programs over Nordic's UARTE, which moves bytes by DMA: the
 * controller that the firmware's devicetree names in the property line of its node
 * zephyr,user, and the two timers of its property line-timers.
 *
 * The receiver writes one ring of memory for as long as it runs: at the ring's end its
 * own shortcut begins it again.  It tells nobody how far it has come, so one timer
 * counts the bytes that arrived, and a byte's place in the ring is its number.  A byte
 * is counted before it is written, and is there for certain once another was counted or
 * a byte's time has passed since.  The second timer runs from the last byte: it says how
 * long that is, and tells of a line that has fallen silent.
 *
 * A byte that comes damaged is not written, and whether it is counted Nordic does not
 * say.  From an error on the count and the ring are therefore apart, and so they are for
 * a handler that comes so late that the ring was written over.  Both end in one way: what
 * was not handed over yet is lost, and the receiver is stopped, emptied and begun anew.
 *
 * Every task that joins the timers to the controller goes by the chip's own wires.  The
 * three interrupts have one priority, and one handler looks at all that there is.
 */

#include <hal/nrf_gpio.h>
#include <hal/nrf_timer.h>
#include <hal/nrf_uarte.h>
#include <helpers/nrfx_gppi.h>
#include <zephyr/devicetree.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>

#include "smlm_zephyr.h"

#define	USER		DT_PATH(zephyr_user)
#define	UARTE_NODE	DT_PHANDLE(USER, line)
#define	COUNTER_NODE	DT_PHANDLE_BY_IDX(USER, line_timers, 0)
#define	SILENCE_NODE	DT_PHANDLE_BY_IDX(USER, line_timers, 1)

#define	UARTE		((NRF_UARTE_Type *)DT_REG_ADDR(UARTE_NODE))
#define	COUNTER		((NRF_TIMER_Type *)DT_REG_ADDR(COUNTER_NODE))
#define	SILENCE		((NRF_TIMER_Type *)DT_REG_ADDR(SILENCE_NODE))

/* A driver of Zephyr's for one of them would take its interrupt. */
BUILD_ASSERT(DT_NODE_HAS_STATUS(UARTE_NODE, reserved) &&
    DT_NODE_HAS_STATUS(COUNTER_NODE, reserved) &&
    DT_NODE_HAS_STATUS(SILENCE_NODE, reserved),
    "the line of programs is reserved in the devicetree");
/* The radio's controller takes the first two timers, and says so in no devicetree. */
BUILD_ASSERT(!DT_SAME_NODE(COUNTER_NODE, DT_NODELABEL(timer0)) &&
    !DT_SAME_NODE(COUNTER_NODE, DT_NODELABEL(timer1)) &&
    !DT_SAME_NODE(SILENCE_NODE, DT_NODELABEL(timer0)) &&
    !DT_SAME_NODE(SILENCE_NODE, DT_NODELABEL(timer1)) &&
    !DT_SAME_NODE(COUNTER_NODE, SILENCE_NODE),
    "two timers that the radio leaves alone");
/* They share one state, so none may interrupt another. */
BUILD_ASSERT(DT_IRQ(UARTE_NODE, priority) == DT_IRQ(COUNTER_NODE, priority) &&
    DT_IRQ(UARTE_NODE, priority) == DT_IRQ(SILENCE_NODE, priority),
    "the line and its timers have one priority");

enum {
	RING = SMLM_ZEPHYR_LINE_RING,
	/* Handed over at the least as often as this many bytes come. */
	STEP = RING / 4,
	/* And no more at a time with interrupts masked. */
	PART = 16,
	/*
	 * A copy is begun only with this much of the ring between the receiver and the
	 * oldest byte that it has not handed over, many times what a part takes.
	 */
	MARGIN = 16,
	/* Without one for so many bytes' time the line is silent. */
	SILENT_BYTES = 3,
	/* A byte on the wire, with its start and its stop. */
	BITS_OF_BYTE = 10,
};

/* A timer's registers: of the silence that is told, of the count that is, and of now. */
#define	AT_SILENCE	NRF_TIMER_CC_CHANNEL0
#define	AT_STEP		NRF_TIMER_CC_CHANNEL1
#define	NOW		NRF_TIMER_CC_CHANNEL2

typedef enum {
	RESTS,
	RECEIVES,
	STOPS,		/* and says so within the time of some bytes */
	EMPTIES		/* what it held besides goes into the ring */
} phase_t;

/*
 * ring is the place's of the reader that listens, or null.  Until the receiver rests the
 * ring is written, whoever's it is.  taken counts the bytes that were handed over or
 * dropped, as the counter counts them.  abandoned is set where a holder ended while the
 * receiver was on its way to rest: what it loses until then is that holder's, and the
 * next is not told of it.
 */
static struct {
	uint8_t		*ring;
	uint32_t	 taken;
	phase_t		 phase;
	bool		 damaged : 1;	/* a loss that the count may not have */
	bool		 abandoned : 1;
	bool		 sends;		/* a transfer that is not reported */
	bool		 held;		/* by an engine */
} line;

/* ------------------------------------------------------------- receiving */

static uint32_t
arrived(void)
{
	nrf_timer_task_trigger(COUNTER, NRF_TIMER_TASK_CAPTURE2);
	return (nrf_timer_cc_get(COUNTER, NOW));
}

/*
 * Whether the last byte that arrived() told of is written.  A counted byte has set the
 * silence back by then, and one that comes between the two looks does so again.
 */
static bool
last_is_written(void)
{
#ifndef SMLM_ZEPHYR_SEED_LAST_TRUSTED
	nrf_timer_task_trigger(SILENCE, NRF_TIMER_TASK_CAPTURE2);
	return (nrf_timer_cc_get(SILENCE, NOW) >=
	    nrf_timer_cc_get(SILENCE, AT_SILENCE) / SILENT_BYTES);
#else
	/* Seeded fault: a byte is taken as written once it is counted. */
	return (true);
#endif
}

static void
start_receiver(void)
{
	nrf_timer_task_trigger(COUNTER, NRF_TIMER_TASK_CLEAR);
	nrf_timer_cc_set(COUNTER, AT_STEP, STEP);
	line.taken = 0;
	line.damaged = false;
	line.abandoned = false;
	line.phase = RECEIVES;
	nrf_uarte_rx_buffer_set(UARTE, line.ring, RING);
	nrf_uarte_shorts_enable(UARTE, NRF_UARTE_SHORT_ENDRX_STARTRX);
	nrf_uarte_task_trigger(UARTE, NRF_UARTE_TASK_STARTRX);
}

static void
stop_receiver(void)
{
	if (line.phase != RECEIVES)
		return;
	line.phase = STOPS;
	nrf_uarte_shorts_disable(UARTE, NRF_UARTE_SHORT_ENDRX_STARTRX);
	nrf_uarte_event_clear(UARTE, NRF_UARTE_EVENT_RXTO);
	nrf_uarte_task_trigger(UARTE, NRF_UARTE_TASK_STOPRX);
}

/*
 * The receiver has stopped, and holds up to four bytes.  Left there they would be the
 * first of the next reception.  They are counted as they leave it.
 */
static void
empty_receiver(void)
{
	line.phase = EMPTIES;
#ifndef SMLM_ZEPHYR_SEED_NOT_EMPTIED
	/* Left out by a seeded fault: the stop's own event passes for the emptying's. */
	nrf_uarte_event_clear(UARTE, NRF_UARTE_EVENT_ENDRX);
	nrf_uarte_task_trigger(UARTE, NRF_UARTE_TASK_FLUSHRX);
#endif
	nrf_uarte_int_enable(UARTE, NRF_UARTE_INT_ENDRX_MASK);
}

/* The receiver writes no more, and begins again for a reader that still listens. */
static void
receiver_rests(void)
{
	uint32_t lost = arrived() - line.taken;

	nrf_uarte_int_disable(UARTE, NRF_UARTE_INT_ENDRX_MASK);
	line.phase = RESTS;
	if (line.ring == NULL)
		return;
	if (lost == 0 && line.damaged)
		lost = 1;
	if (lost > 0 && !line.abandoned)
		smlm_zephyr_line_missed(lost);
	start_receiver();
}

/* A byte came damaged since the handler looked, for which it is called again. */
static bool
came_damaged(void)
{
#ifndef SMLM_ZEPHYR_SEED_ERROR_MEANWHILE
	return (nrf_uarte_event_check(UARTE, NRF_UARTE_EVENT_ERROR));
#else
	/* Seeded fault: what came behind it is handed over by a wrong count. */
	return (false);
#endif
}

/*
 * One part of what arrived goes to the reader: false where there is none.  Interrupts
 * are masked from the look at the count to the copy's end, so the receiver does not reach
 * what is copied.
 */
static bool
hand_over_part(void)
{
	const uint32_t before = irq_lock();
	const uint32_t waiting = arrived() - line.taken;
	const uint32_t place = line.taken % RING;
	uint32_t part = waiting;

	if (waiting > 0 && !last_is_written())
		part--;
	part = MIN(part, MIN(PART, RING - place));
	if (came_damaged())
		part = 0;
#ifndef SMLM_ZEPHYR_SEED_LAPPED
	/* Left out by a seeded fault: a ring that was written over is read. */
	if (waiting > RING - MARGIN) {
		stop_receiver();
		part = 0;
	}
#endif
	if (part > 0) {
		smlm_zephyr_line_arrived(line.ring + place, part);
		line.taken += part;
	}
	irq_unlock(before);
	return (part > 0);
}

/* Until fewer have come than the counter is asked to tell of. */
static void
hand_over(void)
{
	do {
		while (hand_over_part())
			;
		nrf_timer_cc_set(COUNTER, AT_STEP, line.taken + STEP);
#ifdef SMLM_ZEPHYR_SEED_STEP_MISSED
		/* Seeded fault: what came before the counter was asked goes untold. */
		return;
#endif
	} while (line.phase == RECEIVES && !came_damaged() &&
	    arrived() - line.taken >= STEP);
}

/* ----------------------------------------------------------- both halves */

/* The controller is off, and its pads are at the level of a silent line. */
static void
let_go(void)
{
	const uint32_t pads[] = { nrf_uarte_tx_pin_get(UARTE),
	    nrf_uarte_rx_pin_get(UARTE) };

	nrf_uarte_disable(UARTE);
	nrf_uarte_txrx_pins_disconnect(UARTE);
	nrf_timer_task_trigger(COUNTER, NRF_TIMER_TASK_SHUTDOWN);
	nrf_timer_task_trigger(SILENCE, NRF_TIMER_TASK_SHUTDOWN);
	for (size_t i = 0; i < ARRAY_SIZE(pads); i++)
		if (pads[i] != NRF_UARTE_PSEL_DISCONNECTED)
			nrf_gpio_cfg(pads[i], NRF_GPIO_PIN_DIR_INPUT,
			    NRF_GPIO_PIN_INPUT_DISCONNECT, NRF_GPIO_PIN_PULLUP,
			    NRF_GPIO_PIN_S0S1, NRF_GPIO_PIN_NOSENSE);
}

static bool
seen(nrf_uarte_event_t event)
{
	if (!nrf_uarte_event_check(UARTE, event))
		return (false);
	nrf_uarte_event_clear(UARTE, event);
	return (true);
}

/*
 * Zephyr's driver of this controller has met the word of a stop that nobody asked for,
 * beside the end of a room.  A receiver that runs is not emptied.
 */
static bool
was_asked_to_stop(void)
{
#ifndef SMLM_ZEPHYR_SEED_STOP_BELIEVED
	return (line.phase == STOPS);
#else
	/* Seeded fault: the word is believed whenever it comes. */
	return (true);
#endif
}

/*
 * The handler rings the doorbell as its last act, whatever it found: its reports may
 * have signaled, or the line has become quiet, for which a host waits that gave its
 * engine up.
 */
static void
line_handler(const void *unused)
{
#ifdef SMLM_ZEPHYR_SEED_QUIET_UNRUNG
	const phase_t before = line.phase;
#endif

	ARG_UNUSED(unused);
	nrf_timer_event_clear(SILENCE, NRF_TIMER_EVENT_COMPARE0);
	nrf_timer_event_clear(COUNTER, NRF_TIMER_EVENT_COMPARE1);
	if (seen(NRF_UARTE_EVENT_ERROR)) {
		(void)nrf_uarte_errorsrc_get_and_clear(UARTE);
#ifndef SMLM_ZEPHYR_SEED_ERROR_PASSED
		/* Left out by a seeded fault: the count is trusted behind a damaged byte. */
		line.damaged = true;
		stop_receiver();
#endif
	}
	if (seen(NRF_UARTE_EVENT_RXTO) && was_asked_to_stop())
		empty_receiver();
	else if (line.phase == EMPTIES && seen(NRF_UARTE_EVENT_ENDRX))
		receiver_rests();
	if (seen(NRF_UARTE_EVENT_TXSTOPPED) && line.sends) {
		line.sends = false;
		smlm_zephyr_line_sent();
	}
	if (line.phase == RECEIVES)
		hand_over();
	if (!line.held && line.phase == RESTS && !line.sends)
		let_go();
#ifdef SMLM_ZEPHYR_SEED_QUIET_UNRUNG
	/* Seeded fault: a receiver that has come to rest for good rings nobody. */
	if (!line.held && line.phase == RESTS && before != RESTS)
		return;
#endif
	smlm_zephyr_doorbell_ring();
}

/* Has task follow event by the chip's own wires, on a channel that the radio leaves. */
static void
chain(uint32_t event, uint32_t task)
{
	nrfx_gppi_handle_t channel;

	if (nrfx_gppi_conn_alloc(event, task, &channel) != 0)
		k_panic();
	nrfx_gppi_conn_enable(channel);
}

static int
line_ready(void)
{
	const uint32_t byte = nrf_uarte_event_address_get(UARTE,
	    NRF_UARTE_EVENT_RXDRDY);

	nrf_timer_mode_set(COUNTER, NRF_TIMER_MODE_LOW_POWER_COUNTER);
	nrf_timer_bit_width_set(COUNTER, NRF_TIMER_BIT_WIDTH_32);
	nrf_timer_mode_set(SILENCE, NRF_TIMER_MODE_TIMER);
	nrf_timer_bit_width_set(SILENCE, NRF_TIMER_BIT_WIDTH_32);
	nrf_timer_prescaler_set(SILENCE, NRF_TIMER_FREQ_1MHz);
	chain(byte, nrf_timer_task_address_get(COUNTER, NRF_TIMER_TASK_COUNT));
	chain(byte, nrf_timer_task_address_get(SILENCE, NRF_TIMER_TASK_CLEAR));
	/* The last byte is behind the transmitter only once it has stopped. */
	chain(nrf_uarte_event_address_get(UARTE, NRF_UARTE_EVENT_ENDTX),
	    nrf_uarte_task_address_get(UARTE, NRF_UARTE_TASK_STOPTX));
	nrf_uarte_int_enable(UARTE, NRF_UARTE_INT_ERROR_MASK |
	    NRF_UARTE_INT_RXTO_MASK | NRF_UARTE_INT_TXSTOPPED_MASK);
	nrf_timer_int_enable(COUNTER, NRF_TIMER_INT_COMPARE1_MASK);
	nrf_timer_int_enable(SILENCE, NRF_TIMER_INT_COMPARE0_MASK);
	IRQ_CONNECT(DT_IRQN(UARTE_NODE), DT_IRQ(UARTE_NODE, priority),
	    line_handler, NULL, 0);
	IRQ_CONNECT(DT_IRQN(COUNTER_NODE), DT_IRQ(COUNTER_NODE, priority),
	    line_handler, NULL, 0);
	IRQ_CONNECT(DT_IRQN(SILENCE_NODE), DT_IRQ(SILENCE_NODE, priority),
	    line_handler, NULL, 0);
	irq_enable(DT_IRQN(UARTE_NODE));
	irq_enable(DT_IRQN(COUNTER_NODE));
	irq_enable(DT_IRQN(SILENCE_NODE));
	return (0);
}

SYS_INIT(line_ready, APPLICATION, 0);

static nrf_uarte_baudrate_t
rate_of(uint32_t baud)
{
	switch (baud) {
#define	RATE(speed)							\
	case speed:							\
		return (NRF_UARTE_BAUDRATE_##speed);
	SMLM_ZEPHYR_LINE_SPEEDS(RATE)
	default:
		k_panic();
		return (NRF_UARTE_BAUDRATE_9600);
	}
}

/* The controller is on, and receives where a reader listens. */
static void
begin(uint32_t baud)
{
	const uint32_t before = irq_lock();

	nrf_uarte_baudrate_set(UARTE, rate_of(baud));
	nrf_uarte_enable(UARTE);
	nrf_timer_cc_set(SILENCE, AT_SILENCE,
	    (SILENT_BYTES * BITS_OF_BYTE * 1000000u + baud - 1) / baud);
	nrf_timer_task_trigger(SILENCE, NRF_TIMER_TASK_CLEAR);
	nrf_timer_task_trigger(SILENCE, NRF_TIMER_TASK_START);
	nrf_timer_task_trigger(COUNTER, NRF_TIMER_TASK_START);
	if (line.ring != NULL)
		start_receiver();
	irq_unlock(before);
}

/* ---- what the driver calls ---- */

void
smlm_zephyr_line_claim(uint32_t pad, bool receives)
{
	uint8_t *const ring = line.ring;
	uint32_t before = irq_lock();

	line.ring = NULL;
	stop_receiver();
	irq_unlock(before);
	while (line.phase != RESTS)
		k_busy_wait(10);
	nrf_uarte_disable(UARTE);
	line.ring = ring;
	line.held = true;
	if (receives) {
		nrf_gpio_cfg(pad, NRF_GPIO_PIN_DIR_INPUT, NRF_GPIO_PIN_INPUT_CONNECT,
		    NRF_GPIO_PIN_PULLUP, NRF_GPIO_PIN_S0S1, NRF_GPIO_PIN_NOSENSE);
		nrf_uarte_rx_pin_set(UARTE, pad);
	} else {
		/* The pad is strong, as the chip's fastest speeds require. */
		nrf_gpio_pin_set(pad);
		nrf_gpio_cfg(pad, NRF_GPIO_PIN_DIR_OUTPUT,
		    NRF_GPIO_PIN_INPUT_DISCONNECT, NRF_GPIO_PIN_NOPULL,
		    NRF_GPIO_PIN_H0H1, NRF_GPIO_PIN_NOSENSE);
		nrf_uarte_tx_pin_set(UARTE, pad);
	}
}

void
smlm_zephyr_line_receive(uint8_t *ring, uint32_t baud)
{
	line.ring = ring;
	begin(baud);
}

void
smlm_zephyr_line_transmit(uint32_t baud)
{
	begin(baud);
}

/* An error that the handler has not seen yet is of a byte that came before, too. */
void
smlm_zephyr_line_drop(void)
{
	if (came_damaged())
		stop_receiver();
	line.taken = arrived();
#ifdef SMLM_ZEPHYR_SEED_ONE_LEFT
	/* Seeded fault: the last byte that came for this holder is the next one's. */
	line.taken--;
#endif
#ifndef SMLM_ZEPHYR_SEED_LOSS_INHERITED
	/* Left out by a seeded fault: the next holder is told of this one's loss. */
	line.abandoned = line.phase != RECEIVES;
#endif
}

void
smlm_zephyr_line_send(const uint8_t *bytes, uint32_t count)
{
	line.sends = true;
	nrf_uarte_tx_buffer_set(UARTE, bytes, count);
	/* A stop that was asked for twice is told of twice. */
	nrf_uarte_event_clear(UARTE, NRF_UARTE_EVENT_TXSTOPPED);
	nrf_uarte_task_trigger(UARTE, NRF_UARTE_TASK_STARTTX);
}

void
smlm_zephyr_line_stop(void)
{
	nrf_uarte_task_trigger(UARTE, NRF_UARTE_TASK_STOPTX);
}

void
smlm_zephyr_line_end(void)
{
	const uint32_t before = irq_lock();

	if (line.held) {
		line.held = false;
#ifndef SMLM_ZEPHYR_SEED_STILL_LISTENS
		/* Left out by a seeded fault: the ring's memory is lost for good. */
		line.ring = NULL;
		stop_receiver();
#endif
		if (line.phase == RESTS && !line.sends)
			let_go();
	}
	irq_unlock(before);
}

bool
smlm_zephyr_line_quiet(void)
{
#ifdef SMLM_ZEPHYR_SEED_QUIET_AT_ONCE
	/* Seeded fault: a receiver that was asked to stop is taken for a still one. */
	return (!line.held && !line.sends);
#endif
	return (!line.held && line.phase == RESTS && !line.sends);
}

uint32_t
smlm_zephyr_line_lock(void)
{
	return (irq_lock());
}

void
smlm_zephyr_line_unlock(uint32_t before)
{
	irq_unlock(before);
}
