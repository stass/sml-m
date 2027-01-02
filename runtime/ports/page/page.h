/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A board that a page draws: one engine with one program, the pins of the board and
 * the bench, which is the parts on them.  Built for WebAssembly, the functions below
 * are all that the module exports beside its memory, each under its name without the
 * prefix, and the clock is all that it imports; built for a computer, the same source
 * is a library.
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

/* What smlm_page_start() and smlm_page_level() answer, in names. */
#include "smlm_page.h"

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
 * Gives room, once there is an image's, for the bytes bytes of what the start is to
 * know of the program's project file: its name in a line, and then the places that
 * smlmc wrote with the image (smlmc build --places).  The caller writes them there
 * before the start and never behind it.  Null for more than there is room for, and for
 * none.  Without it, with other bytes than those, or once room is asked for again
 * behind the start, the words on the program are smlm's for an image alone.
 */
SMLM_PAGE_EXPORT(project_room_for)
uint8_t	*smlm_page_project_room_for(uint32_t bytes);

/*
 * Judges the image in the room that was given last, loads it and starts it.  What the
 * program draws of chance follows from the word chance.  libraries has a bit, at its
 * code (smlm_page_library_t), for each library that the program's project file names,
 * which the image does not say.  A second start needs a new room.
 */
SMLM_PAGE_EXPORT(start) smlm_page_start_t	smlm_page_start(uint32_t chance,
    uint32_t libraries);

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
 * The pitch in hertz of a buzzer on the GPIO pin, by the wave that it has now: 0 for
 * silence.
 */
SMLM_PAGE_EXPORT(pitch) double	smlm_page_pitch(uint32_t pin);

/*
 * The bench, which each start lays anew: how many devices of the program it has,
 * numbered from 0.  Of each: its part; the GPIO of its contact, by which the two
 * functions above tell what it shows, and of a number that is no device
 * SMLM_PAGE_NO_PIN; the contact's name, as the board prints it, to a zero byte; and the
 * name of its field, so many bytes of the image that nobody checked.
 */
#define	SMLM_PAGE_NO_PIN	UINT32_MAX

SMLM_PAGE_EXPORT(devices) uint32_t	smlm_page_devices(void);
SMLM_PAGE_EXPORT(device_part) smlm_page_part_t	smlm_page_device_part(
    uint32_t device);
SMLM_PAGE_EXPORT(device_pin) uint32_t	smlm_page_device_pin(uint32_t device);
SMLM_PAGE_EXPORT(device_contact) const char	*smlm_page_device_contact(
    uint32_t device);
SMLM_PAGE_EXPORT(device_field) const char	*smlm_page_device_field(
    uint32_t device);
SMLM_PAGE_EXPORT(device_field_bytes) uint32_t	smlm_page_device_field_bytes(
    uint32_t device);

/*
 * A strip of color LEDs, a panel or the board's LEDs in rows and columns: how many LEDs it
 * has, of a strip by the program's project file and at most SMLM_PAGE_STRIP_LEDS, and the
 * color of each as it is now, from the contact on or, of the other two, along the rows from
 * the top left: three bytes, red, green and blue, with what the LED has of white in each.
 * They are there until the next call of any function.  Rows and columns are several devices,
 * of which the first tells of all their LEDs.  Of another device no LEDs, and null.
 */
SMLM_PAGE_EXPORT(device_leds) uint32_t	smlm_page_device_leds(uint32_t device);
SMLM_PAGE_EXPORT(device_colors) const uint8_t	*smlm_page_device_colors(
    uint32_t device);

/*
 * What a person sees now on the glass of a screen, a byte for each dot, 1 for a lit one
 * and 0 for a dark one: SMLM_PAGE_SCREEN_ROWS rows from the top, each of
 * SMLM_PAGE_SCREEN_COLUMNS dots from the left.  They are there until the next call of any
 * function.  Null for another device.
 */
SMLM_PAGE_EXPORT(device_dots) const uint8_t	*smlm_page_device_dots(
    uint32_t device);

/*
 * The state of a part that has one: 1 for a microphone that listens, a smlm_page_other_t for
 * another board, as it is now.  0 for any other device.
 */
SMLM_PAGE_EXPORT(device_state) uint32_t	smlm_page_device_state(uint32_t device);

/*
 * Takes what the loudspeaker of the device played since the last call, and gives how many
 * levels that are, each of two bytes and 16000 for a second.  They are at
 * smlm_page_levels_address() until the next call of any function.  Past
 * SMLM_PAGE_LOUDSPEAKER_LEVELS they are not kept.  None for another device.
 */
SMLM_PAGE_EXPORT(device_levels) uint32_t	smlm_page_device_levels(uint32_t device);
SMLM_PAGE_EXPORT(levels_address) const int16_t	*smlm_page_levels_address(void);

/*
 * A hand sets the part of the device: what, a member of smlm_page_takes_t, to value.
 * False, with nothing changed, where the part does not take that.  A program that
 * waits to be told of it has something to do at once.
 */
SMLM_PAGE_EXPORT(set) bool	smlm_page_set(uint32_t device, uint32_t what,
    int32_t value);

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

/*
 * Says in smlm's words what became of the program since the last call: by which rule the
 * verdict refused its image, why the board refused it, or of each process that a fault
 * ended, where and why.  Processes past the
 * SMLM_SLOT_REPORT_PROCESSES that a board's report lists are left out.  Gives their
 * bytes' count, 0 for none; they are at smlm_page_words_address() until the next call.
 * Each line ends in a newline.  Words that there is no room for are gone, and a line of
 * three dots stands for them.  A name in the words is the program's, or its author's,
 * and is escaped.
 *
 * There are none while a line that the program said waits: those are taken first.
 */
SMLM_PAGE_EXPORT(words) uint32_t	smlm_page_words(void);
SMLM_PAGE_EXPORT(words_address) const uint8_t	*smlm_page_words_address(void);

/*
 * The line of the author's text that the line of those words beginning at offset names:
 * above 0 a line of the program, below 0 one of the project file, 0 for none.
 */
SMLM_PAGE_EXPORT(words_about) int32_t	smlm_page_words_about(uint32_t offset);

#endif /* !SMLM_PAGE_H */
