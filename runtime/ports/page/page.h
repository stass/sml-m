/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A board that a page draws: one engine with one program, the pins of the board and
 * the lights on them.  Built for WebAssembly, the functions below are all that the
 * module exports beside its memory, each under its name without the prefix, and the
 * clock is all that it imports; built for a computer, the same source is a library.
 *
 * The caller has the time and the order of things.  It asks for room, writes a
 * program's image there, starts it, and then runs it a grant at a time; between two
 * runs the program does nothing, whatever it is, so a program that never waits is
 * stopped like any other.
 *
 * The image is untrusted.  It is judged before the engine sees it, and what is wrong
 * with it is an answer.  All the memory that the board ever has is there from the
 * start: a program too large for it is refused.
 *
 * Every function may be called at any time with any numbers, but for one place: the
 * caller's clock, which is read in the middle of a run, calls none of them.
 */

#ifndef SMLM_PAGE_H
#define	SMLM_PAGE_H

#include <stdint.h>

#ifdef __wasm__
#define	SMLM_PAGE_EXPORT(name)	[[clang::export_name(#name)]]
#define	SMLM_PAGE_IMPORT(name)						\
	[[clang::import_module("page"), clang::import_name(#name)]]
#else
#define	SMLM_PAGE_EXPORT(name)
#define	SMLM_PAGE_IMPORT(name)
#endif

/*
 * The caller's clock, in microseconds from a start of its choice.  A reading that is
 * below an earlier one of the same program, or is no number of microseconds, counts
 * as that earlier one.
 */
SMLM_PAGE_IMPORT(clock) double	smlm_page_clock(void);

/* What smlm_page_start() answers. */
typedef enum smlm_page_start : uint32_t {
	SMLM_PAGE_STARTED = 0,
	/* No room was asked for since the last start. */
	SMLM_PAGE_NO_PROGRAM,
	/* The verdict on the image: it is not one that the compiler makes. */
	SMLM_PAGE_REFUSED,
	/* The verdict takes more memory than there is for it. */
	SMLM_PAGE_UNJUDGED,
	/* The program asks for a device that the board has not. */
	SMLM_PAGE_NO_DEVICE,
	/* The program takes more memory than the board has. */
	SMLM_PAGE_NO_MEMORY,
	/* The engine does not take the image for another reason. */
	SMLM_PAGE_NOT_LOADED,
} smlm_page_start_t;

/* What smlm_page_level() answers. */
typedef enum smlm_page_level : uint32_t {
	/* The program does not drive the pin. */
	SMLM_PAGE_RELEASED = 0,
	SMLM_PAGE_LOW,
	SMLM_PAGE_HIGH,
} smlm_page_level_t;

/* What smlm_page_next_line() answers where there is no line. */
#define	SMLM_PAGE_NO_LINE	(-1)

/*
 * Ends the program that runs, if one does, as smlm_page_stop() does, and gives room
 * for an image of bytes bytes: its address, for the caller to write them there before
 * the start and never behind it.  Null for more than a program can have on the board,
 * and for none.
 */
SMLM_PAGE_EXPORT(room_for) uint8_t	*smlm_page_room_for(uint32_t bytes);

/*
 * Judges the image in the room that was given last, loads it and starts it.  What the
 * program draws of chance follows from the word chance.  A second start needs a new
 * room.
 */
SMLM_PAGE_EXPORT(start) smlm_page_start_t	smlm_page_start(uint32_t chance);

/*
 * Runs the program for at most fuel units of work, and says why it came back: an
 * SMLM_RUN_ constant, or 0 where no program was started.  Fuel below what the
 * program's next step costs runs nothing, however often it is given.
 */
SMLM_PAGE_EXPORT(run) uint32_t	smlm_page_run(uint32_t fuel);

/*
 * When another run has something to do, on the caller's clock: 0 for at once, and
 * infinity for never.
 */
SMLM_PAGE_EXPORT(wake_time) double	smlm_page_wake_time(void);

/*
 * Ends the program that runs, if one does: no pin is driven any more, and the lines
 * that were not taken are gone.
 */
SMLM_PAGE_EXPORT(stop) void	smlm_page_stop(void);

/* The level of the GPIO pin; one that the board has not is released. */
SMLM_PAGE_EXPORT(level) smlm_page_level_t	smlm_page_level(uint32_t pin);

/*
 * How bright a light on the GPIO pin was since the last call for it, or since the
 * start: from 0 to 1, the share of the time in which the pin was high.
 */
SMLM_PAGE_EXPORT(brightness) double	smlm_page_brightness(uint32_t pin);

/*
 * Takes the oldest line that the program said, and gives its bytes' count; they are
 * at smlm_page_line_address() until the next call, as the program had them and checked
 * by nobody.  SMLM_PAGE_NO_LINE when there is none.
 *
 * Either way smlm_page_lines_lost() is how many lines the board had no room for
 * between the line taken before and here, and smlm_page_line_cut() whether this line
 * was longer than its bytes.
 */
SMLM_PAGE_EXPORT(next_line) int32_t	smlm_page_next_line(void);
SMLM_PAGE_EXPORT(line_address) const uint8_t	*smlm_page_line_address(void);
SMLM_PAGE_EXPORT(lines_lost) uint32_t	smlm_page_lines_lost(void);
SMLM_PAGE_EXPORT(line_cut) bool	smlm_page_line_cut(void);

#endif /* !SMLM_PAGE_H */
