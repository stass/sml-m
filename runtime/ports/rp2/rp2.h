/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The rp2 port's interface to its firmware: startup (startup.c) and what
 * a test firmware calls.  The port holds the board's one recovery rule for
 * test firmware: a reset by the watchdog that this firmware armed enters the
 * boot ROM's USB loader (BOOTSEL), where picotool drives the board.
 *
 * A firmware defines smlm_rp2_main.  Startup runs it after the clocks,
 * the guard below the stack and the timer are set up; while it runs it must
 * call smlm_rp2_feed at least once per watchdog period.  When it returns,
 * the port goes on feeding until the run deadline, then stops, and the
 * watchdog's reset brings the board to BOOTSEL.
 */

#ifndef SMLM_RP2_H
#define SMLM_RP2_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "chip.h"
#include "smlm_run.h"
#include "smlmicro.h"

/*
 * The run deadline in microseconds of the timer, which counts from zero at
 * startup: past it the feed does nothing.  Each firmware defines it, fixed
 * when it is built; SMLM_NEVER is none, for a firmware that is no test.
 */
extern const uint64_t smlm_rp2_run_deadline_us;

/* The firmware's code, run by startup in thread mode. */
void	smlm_rp2_main(void);

/*
 * PendSV's handler: a stray exception, which forces the watchdog's reset,
 * unless the firmware defines it to run code in a handler.
 */
void	smlm_rp2_pendsv(void);

/*
 * Forces the watchdog's reset at once, from any context: the end of a fault,
 * and of a request for BOOTSEL, which the next start enters.
 */
[[noreturn]] void	smlm_rp2_force_reset(void);

/*
 * A test firmware's look at the pads as its start found them, which the start built with
 * SMLM_RP2_LOOK_AT_PADS calls once its clocks run, before it resets the pads' blocks or writes a pad.
 */
void	smlm_rp2_look_at_pads(void);

/*
 * The USB controller's handler (console.c); a stray interrupt, which forces
 * the watchdog's reset, in a firmware with no console.
 */
void	smlm_rp2_usb(void);

/*
 * The handlers of the timer's alarms that a firmware may have: the engine's
 * (clock.c) and a test device's; a stray interrupt in one that has none.
 */
void	smlm_rp2_alarm_irq(void);
void	smlm_rp2_device_irq(void);

/*
 * The ends of the frames of the color LEDs' generators (color_led.c); a stray
 * interrupt in a firmware with none.
 */
void	smlm_rp2_generator_0(void);
void	smlm_rp2_generator_1(void);

/*
 * The end of a turn of the recorder of timed pulses (recorder.h); a stray interrupt in
 * a firmware with none.
 */
void	smlm_rp2_recorder_irq(void);

/*
 * The priority of each interrupt line of the core, which startup sets
 * (priorities.c).
 */
extern const uint8_t smlm_rp2_priorities[];

/* The PWM block's interrupt, the wrap of a slice, its handler's name. */
void	smlm_rp2_pwm_irq(void);

/* The GPIO bank's interrupt, an edge that an input pin was asked for (input.c). */
void	smlm_rp2_input_irq(void);

/* The alarm that the drivers share (shared_alarm.c). */
void	smlm_rp2_shared_irq(void);

/*
 * The I2C bus's: its time has come; the engine ends; and the interrupt of either
 * controller (i2c.c).
 */
void	smlm_rp2_bus_due(void);
void	smlm_rp2_bus_ends(void);
void	smlm_rp2_i2c_irq(void);

/* The serial lines': the interrupt of each UART (uart.c). */
void	smlm_rp2_uart_0(void);
void	smlm_rp2_uart_1(void);

/* The SPI bus's: the end of a DMA channel (spi.c). */
void	smlm_rp2_spi_irq(void);

/* The registers that enable the GPIO bank's interrupt for the first processor. */
#define SMLM_RP2_INPUT_REGISTERS	((SMLM_CHIP_PADS + 7) / 8)

/* The timer's microseconds since reset, read race-free from its raw halves. */
uint64_t	smlm_rp2_now_us(void);

/*
 * Reloads the watchdog unless the run deadline has passed.  A turn at the hardware
 * that stands (unit_turn.h) is the firmware's own fault, or the chip's: this then forces
 * the reset.
 */
void	smlm_rp2_feed(void);

/* Records a progress mark where the chip has a record, with the timer's reading. */
void	smlm_rp2_progress(uint32_t mark);

/*
 * The engine on the board (clock.c).  Its clock is the timer's count and its
 * alarm the timer's first; its one arena is all the SRAM the firmware's
 * stack, code and data leave.  init makes an engine of this configuration on
 * a quiet machine and refuses with SMLM_ERR_PORT when an alarm or a line
 * other than the console's is on, or an engine has not been given up;
 * init_in does so in an arena that the start chose (drivers.h) and from the start of
 * chance that it is given, where init has the stated one (chance.h), so that a test
 * draws alike at each start; and init_scripted in the caller's arenas and on its port,
 * with the board's alarm off.
 *
 * quiesce turns off every alarm and every line but the console's and those of the
 * color LEDs' generators, of the two buses, of the recorder and of the UARTs, ends what a
 * serial line receives, stops the panel, and gives the engine up.  quiet tells whether no
 * alarm and no line but the console's is on and the panel's DMA rests.  A generator's
 * line turns itself off once its frame is out, a bus's once an exchange that was given up
 * is off the wire, the recorder's once its turn has ended (recorder.h), and a UART's once
 * all that its writer had accepted has left, a room of bytes at most at the line's speed;
 * so the machine is quiet no sooner.  Until it is, the arenas of the engine that was
 * given up are still the devices', and nothing else may use them.
 *
 * post is for handlers and the thread, and false with no engine or a full queue.
 * alarm is the engine's: at has the alarm request the stop at that time, at once for
 * one that has passed.
 */
#define SMLM_RP2_TICK_HZ	1000000u
smlm_err	smlm_rp2_init(smlm_engine_t **out, const smlm_config_t *cfg);
smlm_err	smlm_rp2_init_in(smlm_engine_t **out, const smlm_arena_t *arena,
	    const smlm_config_t *cfg, uint32_t chance);
smlm_err	smlm_rp2_init_scripted(smlm_engine_t **out,
	    const smlm_arena_t arenas[], size_t count, const smlm_config_t *cfg,
	    const smlm_port_t *port);
void	smlm_rp2_quiesce(void);
bool	smlm_rp2_quiet(void);
smlm_arena_t	smlm_rp2_arena(void);
bool	smlm_rp2_post(uint32_t queue, const smlm_event_t *event);
void	smlm_rp2_alarm(uint64_t at);

/*
 * What quiesce and quiet ask of a panel.  stop ends its list and a show that awaits its
 * proof, and is called with the panel's line off; rests tells whether no DMA channel
 * of the panel is at work or can start.  In a firmware with no panel, stop does
 * nothing and rests is true.
 */
void	smlm_rp2_panel_stop(void);
bool	smlm_rp2_panel_rests(void);

/*
 * The host loop's doorbell and idle (idle.c).  The loop clears the doorbell
 * before each run of the engine; whoever gives it work rings.  The idle feeds
 * the watchdog and returns at wake, at any interrupt, at once when the
 * doorbell is rung, and in any case in time for the next feed.
 */
void	smlm_rp2_doorbell_ring(void);
void	smlm_rp2_doorbell_clear(void);
void	smlm_rp2_idle_until(uint64_t wake);

/*
 * The console (console.c), called from thread mode alone.  init brings the
 * USB device up; opened says whether a program on the host has the console
 * open.  write waits for room, feeding the watchdog, so a host that stops
 * reading ends the run at its deadline; while no program has the console
 * open, the newest bytes are kept and older ones dropped.  offer never waits:
 * it returns how many of the bytes there was room for, none once the console is
 * no longer open for the opening given.  opening is the number of
 * the opening, from 1 on, or 0 while no program has the console open.  read takes the
 * oldest bytes from the host once a runner's line's length has arrived, and
 * returns false until then; discard drops what has arrived.
 */
void	smlm_rp2_console_init(void);
bool	smlm_rp2_console_opened(void);
uint32_t	smlm_rp2_console_opening(void);
size_t	smlm_rp2_console_offer(uint32_t opening, const char *bytes,
	    size_t length);
void	smlm_rp2_console_write(const char *bytes, size_t length);
void	smlm_rp2_console_discard(void);
bool	smlm_rp2_console_read(
	    uint8_t line[static SMLM_RUN_RUNNER_LINE_BYTES]);

/*
 * The frame of a run on the console (run.c).  begin writes the ready line
 * each time the host opens the console, until the runner's start line has
 * arrived, and opens the result block; a line that is no start line is
 * refused and the firmware does no work: it waits, answering picotool, until
 * the run deadline.  out writes one line of the block, trace one record of a
 * trace as such a line, and end the block's last line, with its checksum.  A line the run format cannot carry is a fault of
 * the firmware: the board is reset into BOOTSEL and the run has no result.
 */
void	smlm_rp2_run_begin(uint32_t build);
void	smlm_rp2_run_out(const char *message);
void	smlm_rp2_run_trace(const uint8_t *record, size_t count);
void	smlm_rp2_run_end(smlm_run_result_t result, uint32_t status);

#endif
