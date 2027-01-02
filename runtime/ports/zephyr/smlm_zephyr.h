/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the Zephyr port's two halves are to each other.  The glue includes
 * Zephyr's headers and is compiled by Zephyr's toolchain; the rest is
 * compiled with the runtime by the runtime's.  The two give an enumerated
 * type different sizes, so nothing here is one or holds one, and the glue
 * includes no header of the runtime.  No name of Zephyr's appears here.
 */

#ifndef SMLM_ZEPHYR_H
#define	SMLM_ZEPHYR_H

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- what the glue gives, on the engine thread ---- */

/* The kernel's count of ticks since boot, and how many make a second. */
uint64_t	smlm_zephyr_now(void);
extern const uint32_t	smlm_zephyr_tick_hz;

/*
 * The start of what programs draw by chance, which a firmware asks once, before it
 * makes the engine: another word at each start.  Within ten milliseconds, and the
 * stated start where the board has no entropy device or it did not answer.
 */
#define	SMLM_ZEPHYR_CHANCE_STATED	0u
uint32_t	smlm_zephyr_chance(void);

/*
 * The generator of a chip whose entropy driver may wait without end, for the start of
 * chance alone.  read gives the count of the bytes that it had, at most room, and an
 * error below 0 of a generator that failed.
 */
void	smlm_zephyr_generator_start(void);
int	smlm_zephyr_generator_read(uint8_t *to, uint16_t room);
void	smlm_zephyr_generator_stop(void);

/*
 * The one alarm: smlm_zephyr_alarm_fired is called once the clock reaches at,
 * from the kernel's clock interrupt, or within this call for a time that has
 * passed.  A new time replaces the one before, and UINT64_MAX, as any time
 * past the clock's range, never comes.  alarm_set tells whether one is still
 * to come: not one whose time the clock has reached, though its call may wait
 * behind masked interrupts.
 */
void	smlm_zephyr_alarm(uint64_t at);
bool	smlm_zephyr_alarm_set(void);

/*
 * The doorbell and the idle.  Whoever gives the engine thread work makes the
 * work visible and then rings, from any handler or thread and without
 * waiting.  The engine thread clears the doorbell before each run, and idles
 * after it: the idle returns once the doorbell has been rung since it was
 * last cleared or the idle last took it, or the clock has reached wake, at
 * once when either is so already.  Meanwhile the thread waits in the kernel
 * and every other runs.
 */
void	smlm_zephyr_doorbell_ring(void);
void	smlm_zephyr_doorbell_clear(void);
void	smlm_zephyr_idle_until(uint64_t wake);

/*
 * The PWM channels, by their places in the firmware's devicetree.  set asks
 * for a wave in steps of the unit's clock: one whose pulse is the period holds
 * the pad high, or low if the wave is inverted, and one whose pulse is 0 stops
 * the unit, with the pad low, or high if the wave is inverted.  Each takes effect
 * at the end of the running period, but a new period, which is written at once.
 * The first wave after a stop waits in a loop until the unit has stopped; a stop
 * never waits, and may be asked for in any state and with interrupts masked.
 * later has smlm_zephyr_pwm_due called at a tick, in a thread above the engine's;
 * a new time replaces the one before, and UINT64_MAX never comes.
 */
void	smlm_zephyr_pwm_set(uint32_t output, uint32_t period, uint32_t pulse,
	    bool inverted);
void	smlm_zephyr_pwm_later(uint32_t output, uint64_t at);

/*
 * The PWM units that waves.c drives by their registers, by their places in the property
 * wave-units of the firmware's devicetree.  A wave is periods of counts, each of 2 to the
 * divider steps of the unit's clock, of which the first high are high.
 */
typedef struct smlm_zephyr_unit_wave {
	uint32_t	pad;
	uint32_t	divider;
	uint32_t	counts;
	uint32_t	high;
} smlm_zephyr_unit_wave_t;

/* Starts a unit that stands still; the pad is the unit's from here on. */
void		smlm_zephyr_unit_begin(uint32_t unit,
		    const smlm_zephyr_unit_wave_t *wave);
/*
 * Another high for the running wave from its next period on: 0 is low throughout, and the
 * greatest count or more high throughout.
 */
void		smlm_zephyr_unit_high(uint32_t unit, uint32_t high);
/* Takes the pad from a unit at once: it has the level that the pin is driven at, if it is. */
void		smlm_zephyr_unit_leave(uint32_t unit);
/*
 * Ends the wave behind the running period, from where on the pad has that level too.  Then
 * smlm_zephyr_unit_stopped is called from a handler, and the unit stands still.
 */
void		smlm_zephyr_unit_stop(uint32_t unit);
/* Keeps that handler out until the unlock, which takes what the lock gave. */
uint32_t	smlm_zephyr_unit_lock(void);
void		smlm_zephyr_unit_unlock(uint32_t before);

/*
 * The plain pins, 32 numbers to a port of the firmware's devicetree.  release
 * leaves a pin not driven and with no pull, whatever it was; drive makes it an
 * output whose level is there before; claim makes it an input with one pull or
 * none, for which nothing is asked.  high answers the pin's own level, driven or
 * not.  ask has smlm_zephyr_pin_changed called once, for a claimed pin, when it is
 * high, or low, at once if it is so already; a new asking replaces the one before,
 * and forget takes it back.  On a port without interrupts both do nothing.
 */
void	smlm_zephyr_pin_release(uint32_t pin);
void	smlm_zephyr_pin_drive(uint32_t pin, bool high);
void	smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down);
bool	smlm_zephyr_pin_high(uint32_t pin);
void	smlm_zephyr_pin_ask(uint32_t pin, bool high);
void	smlm_zephyr_pin_forget(uint32_t pin);

/*
 * The analog inputs, by their places in the firmware's devicetree or by the chip's
 * number of each (glue/boards/nrf_saadc.c): one conversion, from 0 to the greatest count of
 * the board's SMLM_ZEPHYR_ANALOG_BITS, in volts or as a part of the supply where the
 * converter has a reference for each.  The call holds the processor for the time that one
 * takes, within a bound that is the driver's, and a conversion that has not ended then, or
 * failed, is 0.  Over Zephyr's driver every other is 0 at once until that one has ended.
 */
uint32_t	smlm_zephyr_analog_count(uint32_t input, bool in_volts);

/*
 * The microphone of a board: the chip's converter, which takes samples by its own timer, or
 * the chip's receiver, which makes the clocks of a converter beside it, and writes them as
 * runs into memory.  The board's board.h states the pads.  Where one of them gives the
 * microphone its supply, it has that from a start to a stop alone.
 *
 * open leaves the converter at rest: off, or without a clock.  start has it fill the two runs
 * in turn, the first one first, each of count levels, rate of them in a second, with none
 * missing between two runs.  Every level is a count of a converter of
 * SMLM_ZEPHYR_MICROPHONE_BITS.  stop has the converter at rest within the time of a conversion,
 * and the runs are nobody's from then on.
 *
 * Between the two smlm_zephyr_microphone_full is called from a handler, which the lock keeps
 * out, for each run that is full, by its place.  The converter writes into that run again
 * once the call has returned.  Where a call comes so late that a level had no run to go
 * into, or went into one that was full, smlm_zephyr_microphone_missed follows it in the
 * handler, and the converter begins anew with the first run behind it: what it took
 * meanwhile is lost.  Both may call stop.
 *
 * The handler's own work is a run's loudness, some thousand of the processor's clocks, and
 * while speech is recorded its levels, some thousand more, and for every fourth run a block
 * of them, some fifteen thousand.  A stop and a start, which a late handler does too, look
 * for three events together, each of which comes within a conversion of 5 microseconds.
 */
void		smlm_zephyr_microphone_open(void);
void		smlm_zephyr_microphone_start(int16_t *first, int16_t *second,
		    uint32_t count, uint32_t rate);
void		smlm_zephyr_microphone_stop(void);
void		smlm_zephyr_microphone_full(uint32_t run);
void		smlm_zephyr_microphone_missed(void);
/*
 * Sets up the converter beside the chip, where a board has one.  It is called by open, on the
 * engine's thread before a program runs, and holds it for some ten milliseconds.
 */
void		smlm_zephyr_microphone_wake(void);
/* Keeps that handler out until the unlock, which takes what the lock gave. */
uint32_t	smlm_zephyr_microphone_lock(void);
void		smlm_zephyr_microphone_unlock(uint32_t before);

/*
 * The I2C buses, by their places in the firmware's devicetree.  A bus is wires alone
 * between transfers: claim gives it its two pads, neither driven, whose levels
 * data_high and clock_high answer and whose clock line clock holds low or lets go.
 *
 * begin starts one transfer of a part, whose address is of 7 bits, at a clock of no more
 * than 100 kHz or, where fast, 400: count bytes go out from bytes, and then wanted bytes
 * come back into the same place, at least one of the two.  stop asks for its end early.
 * end takes the controller off the bus, whatever it is at, and the bytes are nobody's from
 * then on.  pend has smlm_zephyr_i2c_event called with nothing seen.  alarm has smlm_zephyr_i2c_due called once the clock
 * reaches a time, or soon for one that has passed, and never within the call; a new
 * time replaces the one before, and UINT64_MAX never comes.  lock keeps out both of
 * these and every other handler that the kernel's own masking does, and nests.
 */
void		smlm_zephyr_i2c_claim(uint32_t bus, uint32_t data, uint32_t clock);
bool		smlm_zephyr_i2c_data_high(uint32_t bus);
bool		smlm_zephyr_i2c_clock_high(uint32_t bus);
void		smlm_zephyr_i2c_clock(uint32_t bus, bool high);
void		smlm_zephyr_i2c_begin(uint32_t bus, bool fast,
		    uint32_t address, uint8_t *bytes, uint32_t count, uint32_t wanted);
void		smlm_zephyr_i2c_stop(uint32_t bus);
void		smlm_zephyr_i2c_end(uint32_t bus);
void		smlm_zephyr_i2c_pend(uint32_t bus);
void		smlm_zephyr_i2c_alarm(uint32_t bus, uint64_t at);
uint32_t	smlm_zephyr_i2c_lock(void);
void		smlm_zephyr_i2c_unlock(uint32_t before);

/*
 * The serial line of programs, whose two halves are one controller.  claim gives a half
 * its pad, and receive and transmit begin the half that has its own; a controller that
 * is at work already is stopped for that and begun again, for which claim waits up to
 * the time of some bytes.  Both halves have one speed, one of the list, which has them
 * all.  They are configured before any program runs, and end and quiet are of both.
 *
 * What arrives is written into ring, SMLM_ZEPHYR_LINE_RING bytes, and handed on from
 * there by smlm_zephyr_line_arrived and smlm_zephyr_line_missed.  drop has all that
 * arrived so far handed to nobody.  send has bytes sent from where they lie, at least
 * one, and stop ends that early; either is told of by one smlm_zephyr_line_sent.
 *
 * end stops the reception for good, and leaves a transfer that is out to its end.  Quiet
 * is the line once neither is under way: until then the ring is written and the bytes are
 * read, whoever has their memory.  The pads are at rest from then on, with their pull
 * up.  lock keeps out the handler that calls, and every other that the kernel's own
 * masking does, and nests; drop, send and stop are called under it.
 */
#define	SMLM_ZEPHYR_LINE_RING	128

#define	SMLM_ZEPHYR_LINE_SPEEDS(ROW)					\
	ROW(1200) ROW(2400) ROW(4800) ROW(9600) ROW(14400) ROW(19200)	\
	ROW(28800) ROW(31250) ROW(38400) ROW(56000) ROW(57600) ROW(76800) \
	ROW(115200) ROW(230400) ROW(250000) ROW(460800) ROW(921600) ROW(1000000)

void		smlm_zephyr_line_claim(uint32_t pad, bool receives);
void		smlm_zephyr_line_receive(uint8_t *ring, uint32_t baud);
void		smlm_zephyr_line_transmit(uint32_t baud);
void		smlm_zephyr_line_drop(void);
void		smlm_zephyr_line_send(const uint8_t *bytes, uint32_t count);
void		smlm_zephyr_line_stop(void);
void		smlm_zephyr_line_end(void);
bool		smlm_zephyr_line_quiet(void);
uint32_t	smlm_zephyr_line_lock(void);
void		smlm_zephyr_line_unlock(uint32_t before);

/*
 * The SPI bus of programs, whose controller the firmware's devicetree names, by the
 * divisor of its clock: the smallest that the controller has of those whose clock is not
 * above a rate in hertz, and half a period of that clock, in microseconds and rounded up.
 *
 * claim makes three pads the bus's, with the clock low.  open has the controller ready with
 * a clock and a mode, with every select high, and close lets it take no power that it can do
 * without: the clock rests at its mode's level from the one on, behind the other too.
 * Between them, send starts count bytes out of memory and drops what comes, and receive
 * starts wanted zeros out and what comes into memory, neither count 0; one runs at a time.
 * moved answers, from the handler, whether the one that was started has ended, once, and
 * then with *count of its bytes.
 *
 * pend has smlm_zephyr_spi_event called from the controller's handler, soon and never
 * within the call.  pause holds the processor for at least so long.  lock keeps out the
 * controller's handler and every other that the kernel's own masking does, and nests.
 */
uint32_t	smlm_zephyr_spi_divisor(uint32_t rate);
uint32_t	smlm_zephyr_spi_half_us(uint32_t divisor);
void		smlm_zephyr_spi_claim(uint32_t clock, uint32_t out, uint32_t in);
void		smlm_zephyr_spi_open(uint32_t divisor, uint32_t mode);
void		smlm_zephyr_spi_close(void);
void		smlm_zephyr_spi_send(const uint8_t *bytes, uint32_t count);
void		smlm_zephyr_spi_receive(uint8_t *bytes, uint32_t wanted);
bool		smlm_zephyr_spi_moved(uint32_t *count);
void		smlm_zephyr_spi_pend(void);
void		smlm_zephyr_spi_pause(uint32_t us);
uint32_t	smlm_zephyr_spi_lock(void);
void		smlm_zephyr_spi_unlock(uint32_t before);

/*
 * The I2S transmitter of the speaker, a unit that the firmware's devicetree names, and the DMA
 * that brings it runs of memory: each of frames of two channels of 16 bits, of which 16,000
 * go out in a second.
 *
 * open states its three pads and lets them go.  send gives it a run, of which it has at
 * most SMLM_ZEPHYR_I2S_RUNS, and which goes out behind the one before it with nothing between
 * them; the first takes the pads and begins the clocks.  The run is the DMA's, which reads it
 * and writes nothing, until smlm_zephyr_i2s_sent tells of it from the handler.  What the
 * unit's queues hold then is less than a run.  A unit without a run goes still and repeats
 * nothing; stopped answers that, and that a send would begin anew: what a queue still has is lost
 * then, and every run that was given before is told of as the run that is sent ends, if not
 * sooner.
 *
 * stop ends the clocks and takes every run from the DMA at once, with the pads low, or as they
 * are where none was sent since the open.  It can be called in a firmware that has failed.
 * stopped, send and stop are called under the lock, which keeps out the handler and every
 * other that the kernel's own masking does, and nests.
 */
enum { SMLM_ZEPHYR_I2S_RUNS = 2, SMLM_ZEPHYR_I2S_RUN_BYTES = 512 };
void		smlm_zephyr_i2s_open(uint32_t clock, uint32_t word, uint32_t data);
bool		smlm_zephyr_i2s_stopped(void);
void		smlm_zephyr_i2s_send(const uint32_t frames[]);
void		smlm_zephyr_i2s_stop(void);
uint32_t	smlm_zephyr_i2s_lock(void);
void		smlm_zephyr_i2s_unlock(uint32_t before);

/*
 * Lists on a unit of waves, which is the one at the board's SMLM_ZEPHYR_SPEAKER_UNIT: it
 * takes the high time of its periods from memory by DMA, a value for two periods, and
 * goes through 16,000 of them in a second, as exactly as the chip's crystal.  A value is
 * SMLM_ZEPHYR_LIST_HIGH_FIRST and the counts for which the pad is high, of the
 * SMLM_ZEPHYR_LIST_COUNTS of a period.  At most one of this and a wave is on the unit, as
 * the board's table has it.
 *
 * open states the pad and lets it go.  send gives the unit the list at one of its two
 * places, 0 or 1, which are given in turn, each anew only once it was told of; that list
 * follows the other with nothing between them, and the first one takes the pad.  The list
 * is the DMA's, which reads it and writes nothing, until smlm_zephyr_list_sent tells of it
 * from the handler.  The unit stops behind the newest list with the pad low and repeats
 * nothing; stopped answers that it has, or is about to, and that a send would begin anew.
 * Lists that the unit had before such a beginning were played, and are told of.
 *
 * stop ends the lists that the unit still has behind the running period, and does nothing
 * where it has none.  It can be called in a firmware that has failed.  stopped, send and
 * stop are called under the lock, which keeps out the unit's handler alone, and nests.
 */
enum {
	SMLM_ZEPHYR_LISTS = 2,
	SMLM_ZEPHYR_LIST_VALUES = 128,
	SMLM_ZEPHYR_LIST_VALUES_A_SECOND = 16000,
	SMLM_ZEPHYR_LIST_COUNTS = 500,
	SMLM_ZEPHYR_LIST_HIGH_FIRST = 0x8000
};
void		smlm_zephyr_list_open(uint32_t pad);
bool		smlm_zephyr_list_stopped(void);
void		smlm_zephyr_list_send(uint32_t which, const uint16_t values[]);
void		smlm_zephyr_list_stop(void);
uint32_t	smlm_zephyr_list_lock(void);
void		smlm_zephyr_list_unlock(uint32_t before);
/* Its interrupt, in the handler of waves: false where the unit has no list of these. */
bool		smlm_zephyr_list_event(void);

/*
 * The recorder of timed pulses: a PWM unit that plays one pulse on a pad, and an SPI
 * controller whose data in takes a sample of a pad each SMLM_ZEPHYR_SAMPLE_US into
 * memory by itself, the earliest in the highest bit of the lowest byte.  The firmware's
 * devicetree names the two.
 *
 * open makes a pad one that is pulled low or let go and never driven high, let go at
 * first, with its pull-up and its input on; drive one that is driven, low at first.
 *
 * begin starts a turn, from the handler alone: words of samples of the pad heard, and in
 * the midst of the first SMLM_ZEPHYR_SAMPLES_AHEAD of them a pulse on the pad played, high
 * on a pad that is driven or low on one that is open, of pulse microseconds, at most 2
 * longer, or of none for 0.  The clock is a pad that the controller toggles, where it
 * needs one, or SMLM_ZEPHYR_NO_PAD.  begin answers the number of the sample at which the
 * pulse begins: at that one or, where its edge falls between the two, at the next.
 * Between the two starts it holds back every handler that the kernel's own masking does.
 *
 * ended answers, from the handler, whether the turn has ended, once, and at words how many
 * words the samples filled that were taken.  Then the two blocks are off, the memory is
 * written no more, and the pads are as open and drive left them.
 *
 * pend has smlm_zephyr_recorder_event called from the controller's handler, soon and
 * never within the call.  lock keeps out that handler and every other that the kernel's
 * own masking does, and nests.
 */
#define	SMLM_ZEPHYR_NO_PAD		UINT32_MAX
#define	SMLM_ZEPHYR_SAMPLE_US		2
#define	SMLM_ZEPHYR_SAMPLES_AHEAD	16

typedef struct smlm_zephyr_recorder_turn {
	uint32_t	*samples;
	uint32_t	 words;
	uint32_t	 clock;
	uint32_t	 heard;
	uint32_t	 played;
	uint32_t	 pulse;
	bool		 high;
} smlm_zephyr_recorder_turn_t;

void		smlm_zephyr_recorder_open(uint32_t pad);
void		smlm_zephyr_recorder_drive(uint32_t pad);
uint32_t	smlm_zephyr_recorder_begin(const smlm_zephyr_recorder_turn_t *turn);
bool		smlm_zephyr_recorder_ended(uint32_t *words);
void		smlm_zephyr_recorder_pend(void);
uint32_t	smlm_zephyr_recorder_lock(void);
void		smlm_zephyr_recorder_unlock(uint32_t before);

/*
 * The radio driver's thread, lower than every thread of Zephyr's and just above the
 * engine's.  start, on the engine thread and while none lives, has one run
 * smlm_zephyr_bluetooth_main.  It is woken by smlm_bluetooth_wake
 * (bluetooth_port.h).
 */
#define	SMLM_ZEPHYR_BLUETOOTH_THREAD	"smlmicro_bluetooth"

void	smlm_zephyr_bluetooth_start(void);

/*
 * What that thread alone calls.  enable starts Zephyr's Bluetooth host and answers
 * false where that failed; it gives the last two bytes of the board's address, in
 * the order in which an address is written.  wait sleeps until the thread was
 * woken since it last slept, or uptime_ms has reached a time, which UINT64_MAX
 * never is.  disable ends the host with all that it does, waits until it has given a
 * phone's connection back, and has it forget the table, whatever of these there was;
 * behind it no thread of Zephyr's calls the driver.  False where the host did not end,
 * which can be asked again.
 */
bool		smlm_zephyr_bluetooth_enable(uint8_t address_end[2]);
/* Gives the host, before each start, the address of a chip whose own does not serve. */
bool		smlm_zephyr_bluetooth_identity(void);
bool		smlm_zephyr_bluetooth_disable(void);
uint64_t	smlm_zephyr_uptime_ms(void);
void		smlm_zephyr_bluetooth_wait(uint64_t until_ms);

/*
 * An update of the advertising: both packets, each a row of whole fields in at most
 * 31 bytes; the interval, in units of 625 microseconds; and whether a phone may
 * connect.  advertise hands it to Zephyr, which copies it, and starts to advertise
 * where the board does not.  It waits for the controller, and answers whether all
 * of the update was taken; of one that was not, a part may be on the air.
 */
typedef struct smlm_zephyr_advertising {
	const uint8_t	*advertisement;
	const uint8_t	*scan_answer;
	uint32_t	 advertisement_bytes;
	uint32_t	 scan_answer_bytes;
	uint32_t	 interval_least;
	uint32_t	 interval_most;
	bool		 connectable;
} smlm_zephyr_advertising_t;

bool	smlm_zephyr_bluetooth_advertise(const smlm_zephyr_advertising_t *update);

/*
 * The table that a phone finds, which that thread makes before Zephyr's host
 * starts.  Each add has Zephyr take the rows of one characteristic behind all others:
 * that of its service, where it is the first of one; its declaration, its value, that
 * in which a phone subscribes, where it may; and its description.  The rows are made
 * in room, where Zephyr reads them, and the description where it lies, until the host
 * is disabled.  False where Zephyr refused them: its host is not to be started then.
 * An identifier is 16 bytes in the order in which it is written, and one with a short
 * form is served in that.  The bytes of the room are those of the glue's own struct,
 * most of them addresses.
 */
#define	SMLM_ZEPHYR_ROWS_BYTES	(40 * sizeof(void *) + 40)

typedef struct smlm_zephyr_rows {
	alignas(void *) uint8_t	bytes[SMLM_ZEPHYR_ROWS_BYTES];
} smlm_zephyr_rows_t;

typedef struct smlm_zephyr_characteristic {
	void		*itself;	/* what a phone's requests of it name */
	const uint8_t	*service;
	const uint8_t	*identifier;
	const uint8_t	*description;
	uint32_t	 description_bytes;
	bool		 service_is_short;
	bool		 identifier_is_short;
	bool		 begins;	/* its service */
	bool		 reads;		/* what a phone may do */
	bool		 writes;
	bool		 listens;
} smlm_zephyr_characteristic_t;

bool	smlm_zephyr_bluetooth_add(smlm_zephyr_rows_t *room,
	    const smlm_zephyr_characteristic_t *characteristic);

/*
 * The name that a phone reads once it is connected, of bytes that are not zero; it
 * is given behind enable, and refused where Zephyr has no room for it.
 */
bool	smlm_zephyr_bluetooth_name(const uint8_t *name, uint32_t bytes);

/*
 * Tells the phone of a link the value that has these rows, which it copies, and
 * waits for no phone.  LATER where Zephyr has no buffer: the phone has yet to take
 * what they hold.  The caller tries again behind a pause, for as long as it likes.
 * Where the link or the phone's wish has ended nothing is sent, which is no refusal.
 */
typedef enum smlm_zephyr_told {
	SMLM_ZEPHYR_TOLD,
	SMLM_ZEPHYR_TOLD_LATER,
	SMLM_ZEPHYR_TOLD_REFUSED,
} smlm_zephyr_told_t;

#define	SMLM_ZEPHYR_BUFFER_PAUSE_MS	10	/* a link's shortest interval is 7.5 */

smlm_zephyr_told_t	smlm_zephyr_bluetooth_tell(uint32_t link,
			    const smlm_zephyr_rows_t *rows, const uint8_t *bytes,
			    uint32_t count);
void			smlm_zephyr_bluetooth_pause(void);

#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
/* The most bytes of a value that the link carries at once, or 0 once it has ended. */
uint32_t	smlm_zephyr_bluetooth_room(uint32_t link);
#endif

/*
 * Messages between boards, for the driver's thread while Zephyr's host runs.  begin
 * makes what sends them, once for each start of the host.  hide has the next one go out
 * under an address drawn by chance, and without it none may, since the first would have the
 * board's own.  lay hands over the data of one, which is a field of an advertisement and
 * is copied, and start then sends its longer packet once, behind which Zephyr's thread
 * calls smlm_zephyr_messages_sent; stop gives up a start that it was not called for.
 * listen has the receiver on for a window of each interval, both in units of 625
 * microseconds, and deaf ends that.  False is Zephyr's refusal.  chance is 32 bits of the
 * chip's.
 */
bool		smlm_zephyr_messages_begin(void);
bool		smlm_zephyr_messages_hide(void);
bool		smlm_zephyr_messages_lay(const uint8_t *data, uint32_t bytes);
bool		smlm_zephyr_messages_start(void);
void		smlm_zephyr_messages_stop(void);
bool		smlm_zephyr_messages_listen(uint16_t interval, uint16_t window);
bool		smlm_zephyr_messages_deaf(void);
uint32_t	smlm_zephyr_messages_chance(void);

/*
 * The milliseconds for which the radio is not to listen, since so much was kept from the
 * engine's thread (time_kept.h), or 0.  The driver's thread is woken when that begins, also
 * from its pause for a phone's buffer.  The time is counted from begin_counting to
 * end_counting.  begin_turn says that the radio has begun to listen, and wake_now is the
 * wake, which an interrupt calls.
 */
void		smlm_zephyr_messages_begin_counting(void);
void		smlm_zephyr_messages_end_counting(void);
void		smlm_zephyr_messages_begin_turn(void);
void		smlm_zephyr_bluetooth_wake_now(void);
uint32_t	smlm_zephyr_messages_owes_ms(void);

/*
 * The chip's temperature, in thousandths of a degree Celsius: one measurement,
 * for whose time the call holds the processor.  False for one that has not ended
 * then, or failed, and at once until it has ended.
 *
 * What measures is a thread that lies in place, SMLM_ZEPHYR_TEMPERATURE_PLACE bytes
 * aligned to 8, from start on.  The memory is its own until it has left: quiesce asks
 * it to, and quiet says whether it has, as it has where none was started.  A
 * measurement that is under way ends first.  Once it has left it rings the doorbell.
 */
void	smlm_zephyr_temperature_start(void *place);
bool	smlm_zephyr_temperature(void *place, int32_t *temperature);
void	smlm_zephyr_temperature_quiesce(void);
bool	smlm_zephyr_temperature_quiet(void);

/* The range that Zephyr's link reserves for the arenas, of undefined bytes. */
typedef struct smlm_zephyr_range {
	uint8_t	*base;
	size_t	 bytes;
} smlm_zephyr_range_t;

smlm_zephyr_range_t	smlm_zephyr_arena(void);

/*
 * The console: put sends a byte, for the fault record as well as for the
 * engine thread; discard drops what has arrived; get waits for as many bytes as
 * asked, without a bound of its own; drain returns once the last byte sent has
 * left the line.
 */
void	smlm_zephyr_put(char byte);
void	smlm_zephyr_discard(void);
void	smlm_zephyr_get(uint8_t *bytes, size_t length);
void	smlm_zephyr_drain(void);

/*
 * The boot as the board tells it: the chip's own word of reset reasons, which
 * tells of no boot before the last, and whether a watchdog runs that somebody has
 * to feed.
 */
typedef struct smlm_zephyr_boot {
	uint32_t	reset_reasons;
	bool		watchdog_running;
} smlm_zephyr_boot_t;

smlm_zephyr_boot_t	smlm_zephyr_board_boot(void);

/*
 * The board's preparation of a reset by software, false when it was refused
 * and the reset may not be made; and that reset.
 */
bool	smlm_zephyr_board_reset_ready(void);
[[noreturn]] void	smlm_zephyr_reset_now(void);

/* The engine thread waits for good; the rest of the firmware goes on. */
[[noreturn]] void	smlm_zephyr_wait_for_good(void);

/*
 * The threads of the firmware, each given once to see with its name and its
 * priority, a greater number being a lower priority.  The engine thread's name
 * is SMLM_ZEPHYR_THREAD.
 */
#define	SMLM_ZEPHYR_THREAD	"smlmicro"

void	smlm_zephyr_threads(void (*see)(const char *name, int32_t priority,
	    void *context), void *context);

/*
 * On a core where nothing stops a thread at the end of its stack: the lowest bytes
 * of the engine thread's, which its bound leaves free, and the look for a write to
 * them, which ends the firmware in a fatal error.  A firmware looks before each
 * feed of its watchdog.  A frame that skips these bytes unwritten is not seen.
 */
#define	SMLM_ZEPHYR_STACK_HEADROOM	512

void	smlm_zephyr_stack_check(void);

/* ---- what the glue calls ---- */

/* The firmware's code, on the engine thread, whose stack's limit is set. */
[[noreturn]] void	smlm_zephyr_main(void);

/* The alarm's time has come: from the kernel's clock interrupt, or alarm. */
void	smlm_zephyr_alarm_fired(void);

/* What the radio driver's thread runs, which ends when this returns. */
void	smlm_zephyr_bluetooth_main(void);

/*
 * A phone's side, in threads of Zephyr's, which none of these keeps waiting: a phone
 * has connected, if only to be gone already; the link of the one that is connected is
 * none that Bluetooth allows, so the driver's thread starts the radio anew; and the
 * storage of the one connection is free, without which the board cannot advertise.
 * The last follows every phone and every start of the advertising that failed once it
 * had that storage.
 */
void	smlm_zephyr_bluetooth_connected(void);
void	smlm_zephyr_bluetooth_disallowed(void);
void	smlm_zephyr_bluetooth_free(void);

/*
 * A phone's requests of a characteristic, whatever they ask, each answered with
 * Bluetooth's number of an error or 0.  A read puts at most room bytes from an offset
 * on, and their count, where it answers 0.  A write asks for an answer or not, and is
 * whole or a part of one.  listens says to which link the value's changes are told
 * from now on, or 0 for none.
 */
uint32_t	smlm_zephyr_bluetooth_read(void *characteristic,
		    uint32_t offset, uint8_t *bytes, uint32_t room,
		    uint32_t *count);
uint32_t	smlm_zephyr_bluetooth_write(void *characteristic,
		    uint32_t offset, const uint8_t *bytes, uint32_t count,
		    bool asks, bool part);
void		smlm_zephyr_bluetooth_listens(void *characteristic,
		    uint32_t link);

/*
 * Messages between boards, in threads of Zephyr's: a start of a message has ended with
 * so many packets sent; and the receiver heard the data of an advertisement of the
 * longer form, which is a stranger's and is lent for the call, or one of the older.
 */
void	smlm_zephyr_messages_sent(uint32_t packets);
void	smlm_zephyr_messages_heard(const uint8_t *data, uint32_t bytes);
void	smlm_zephyr_messages_heard_older(void);

/* The time of smlm_zephyr_pwm_later, in a thread of the kernel's. */
void	smlm_zephyr_pwm_due(uint32_t output);

/* A unit that was asked to stop stands still: from its handler. */
void	smlm_zephyr_unit_stopped(uint32_t unit);

/* The handler of the unit that plays lists, once for each list that it reads no more. */
void	smlm_zephyr_list_sent(void);

/* A pin has the level asked for, which is asked for no more: from a handler. */
void	smlm_zephyr_pin_changed(uint32_t pin);

/*
 * What a controller tells of its transfer, from its handler: the part refused its
 * address or a byte; the transfer broke off otherwise; a stop was on the wire; and,
 * beside a stop, whether every byte went each way.  And the time of
 * smlm_zephyr_i2c_alarm, from the kernel's clock interrupt.  Neither interrupts the
 * other.
 */
typedef struct smlm_zephyr_i2c_seen {
	bool	refused;
	bool	broken;
	bool	stopped;
	bool	whole;
} smlm_zephyr_i2c_seen_t;

void	smlm_zephyr_i2c_event(uint32_t bus, const smlm_zephyr_i2c_seen_t *seen);
void	smlm_zephyr_i2c_due(uint32_t bus);

/* The handler of the SPI bus's controller, for what it tells or for a pend. */
void	smlm_zephyr_spi_event(void);

/*
 * Whether an exchange has been at the SPI bus's hardware for a second, which none that
 * ends is: a failure of the firmware, for which its loop feeds the watchdog no more.
 */
bool	smlm_zephyr_spi_stands(void);

/* The handler of the I2S transmitter's DMA, once for each run that it reads no more. */
void	smlm_zephyr_i2s_sent(void);

/*
 * Whether the speaker's hardware has had a run for a second with no word of it, where a run
 * lasts 8 ms: a failure of the firmware, as of the SPI bus's.
 */
bool	smlm_zephyr_speaker_stands(void);

/* The handler of the recorder's controller, for the end of a turn or for a pend. */
void	smlm_zephyr_recorder_event(void);

/* The same of a turn of the recorder, of which none lasts a tenth of that. */
bool	smlm_zephyr_recorder_stands(void);

/*
 * What a controller tells of its serial line, from its handler and in the order of the
 * wire: bytes that follow each other, which are the callee's until it returns; that
 * count bytes are missing behind them; and that the bytes of the one transfer have left,
 * in which the next may be asked for.  The handler rings the doorbell behind them, and
 * behind what makes the line quiet.
 */
void	smlm_zephyr_line_arrived(const uint8_t *bytes, uint32_t count);
void	smlm_zephyr_line_missed(uint32_t count);
void	smlm_zephyr_line_sent(void);

/*
 * What the kernel handed its hook for a fatal error: its reason, and the words
 * of the core's own status and frame, each by its name in the record and in the
 * record's order.  One that the kernel does not give is missing.
 */
#define	SMLM_ZEPHYR_FAULT_WORDS	10	/* more than any core has */

typedef struct smlm_zephyr_fault_word {
	const char	*name;
	uint32_t	 value;
	bool		 missing;
} smlm_zephyr_fault_word_t;

typedef struct smlm_zephyr_fault {
	uint32_t			reason;
	uint32_t			count;
	smlm_zephyr_fault_word_t	words[SMLM_ZEPHYR_FAULT_WORDS];
} smlm_zephyr_fault_t;

/*
 * Writes the record of a fatal error and ends the run, when one is open,
 * with the result faulted.  Interrupts are masked, and the glue halts when it
 * returns.
 */
void	smlm_zephyr_fault_record(const smlm_zephyr_fault_t *fault);

#endif /* SMLM_ZEPHYR_H */
