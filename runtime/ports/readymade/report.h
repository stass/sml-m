/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the ready-made firmware says on its console, for any board: a report of
 * the slot, the program and its processes, in the lines of the slot's format, at
 * each opening of the console and when what it states has changed; and what the
 * program says, each record in a line of its own, in a report and between two.  The
 * report's own lines hold the firmware's words and numbers and no text of an image, and
 * the text of a record is escaped, so that no byte of it is a control or ends a line.
 * All of it is handed out piece by piece as the console has room, so the firmware never
 * waits for a reader.  Freestanding, with no static state.
 */

#ifndef SMLM_READYMADE_REPORT_H
#define SMLM_READYMADE_REPORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "smlm_slot.h"
#include "smlmicro.h"
#include "start.h"
#include "store_range.h"

/*
 * What a firmware with a radio says of it: whether it has started, and of a started one
 * whether it advertises or a phone is connected, whether an update of the
 * advertisement is outstanding, how many attempts to tell a phone were refused, and the
 * number in whose four digits the default name ends.
 */
typedef struct smlm_ready_radio smlm_ready_radio_t;

struct smlm_ready_radio {
	bool		started;
	bool		advertises;
	bool		connected;
	bool		outstanding;
	uint32_t	refused;
	uint32_t	name_end;
};

typedef void smlm_ready_look_at_radio_t(smlm_ready_radio_t *now);

/*
 * What a report states that is read before its first line; each process is read
 * when its line is made.  load is the kind of the line that says what became of
 * a present slot's image: damaged, refused or app.
 */
typedef struct smlm_ready_state smlm_ready_state_t;

struct smlm_ready_state {
	smlm_slot_slot_state_t	slot;
	uint8_t			digest[SMLM_SLOT_HEADER_DIGEST_SIZE];
	smlm_slot_line_kind_t	load;
	const char		*rule;		/* of a refusal */
	smlm_device_refusal_t	refusal;
	smlm_app_health_t	app;
	smlm_ready_radio_t	radio;
	smlm_slot_store_state_t	store;		/* of an app with a kept value */
};

/*
 * Why a start has no program whatever the slot holds.  unfit: the slot does not lie
 * within the board's flash, and nothing of it was read.  failed: the firmware itself
 * failed in the start before, and of the slot its header alone was read.
 */
typedef struct smlm_ready_withheld smlm_ready_withheld_t;

struct smlm_ready_withheld {
	bool	unfit;
	bool	failed;
};

/* The process whose lines are being made, of one moment. */
typedef struct smlm_ready_process smlm_ready_process_t;

struct smlm_ready_process {
	smlm_process_health_t	health;
	uint32_t		callers[SMLM_HEALTH_CALLERS];
	uint32_t		caller_count;
};

/*
 * What the last report said of the processes, for telling whether it still
 * holds: of each its state and the kind of its last end, in one byte, and the
 * sum of the restarts and the faults of all.  Neither count ever falls, so the
 * sum is the same only while each of them is.
 */
typedef struct smlm_ready_reported smlm_ready_reported_t;

struct smlm_ready_reported {
	uint64_t		counts;
	uint8_t			ways[SMLM_SLOT_REPORT_PROCESSES];
};

/*
 * The firmware's side of the console.  identity is the line that opens each
 * report, a string: the identity line, or the line of a command's result in its
 * place.  The tables are the engine's.  engine is null unless its app was admitted.
 * look_at_radio is null for a firmware without a radio, and store for a start whose app
 * keeps no value; pace_s is the seconds in which powered time earns the store a save.
 * opening is the opening of the console that is served, 0 while it is closed.
 * withheld says why this start has no program whatever the slot holds.
 * While telling, store_due says that the store's line is not said yet, last is the kind
 * of the report's last line, index how many
 * processes or entries of the board's table are behind it and names how many of
 * those were named; process the last of the processes and callers how many of
 * its callers were said.  line has the bytes, from sent to length, that the
 * console has not taken; while it is one of what the program says, told is the count of
 * the texts that its reader is told of by it, or 0 once the engine knows.  told has the
 * room of process: the texts of a report end before its first process begins.
 * ended is when the last report ended.  From then on pause passes before a report of a
 * change, and repeat, unless it is 0, before one without a cause; in ticks.
 */
typedef struct smlm_ready_report smlm_ready_report_t;

struct smlm_ready_report {
	const char		*identity;
	const smlm_kind_t	*kinds;
	const smlm_board_t	*board;
	smlm_engine_t		*engine;
	smlm_ready_look_at_radio_t *look_at_radio;
	const smlm_store_t	*store;
	uint32_t		 pace_s;
	uint64_t		 ended;
	uint32_t		 pause;
	uint32_t		 repeat;
	uint32_t		 opening;
	smlm_ready_withheld_t	 withheld;
	bool			 telling;
	bool			 store_due;
	smlm_slot_line_kind_t	 last;
	uint32_t		 index;
	uint32_t		 names;
	uint32_t		 callers;
	uint32_t		 sent;
	uint32_t		 length;
	char			 line[SMLM_SLOT_ANSWER_LINE_BYTES];
	smlm_ready_state_t	 state;
	union {
		smlm_ready_process_t	 process;
		uint64_t		 told;
	};
	smlm_ready_reported_t	 reported;
};

/*
 * Prepares the reports of a firmware that found start and, for a whole image,
 * got err for it from the engine; pause is the stretch of the clock, in ticks, from a
 * report's end to one of a change.
 */
void	smlm_ready_report_begin(smlm_ready_report_t *r, const char *identity,
    const smlm_config_t *config, uint32_t pause,
    const smlm_ready_start_t *start, smlm_engine_t *engine, smlm_err err);

/* Has the reports of a start without a program say why; between begin and the first. */
void	smlm_ready_report_withheld(smlm_ready_report_t *r,
	    smlm_ready_withheld_t why);

/* Has the reports say of a radio what look answers, before the first of them. */
void	smlm_ready_report_radio(smlm_ready_report_t *r,
	    smlm_ready_look_at_radio_t *look);

/*
 * Has the reports of an app with a kept value say what this start has met of them, as
 * store tells it, whose pace is pace_ms; behind the start's read of what is kept, and
 * before the first report.
 */
void	smlm_ready_report_store(smlm_ready_report_t *r,
	    const smlm_store_t *store, uint32_t pace_ms);

/*
 * Has a report go out so many ticks, more than the pause, after the end of the last
 * without a cause, or none with 0: for a console that tells nothing of its openings.
 */
void	smlm_ready_report_repeat(smlm_ready_report_t *r, uint32_t ticks);

/*
 * The bytes to write now, and in *count how many, or null for none: at the time
 * now, with the console open for the opening-th time, or closed with opening 0.
 * The caller tells how many of them the console took, and asks again while it
 * took them all; with one time given and the engine at rest, that ends with one report
 * and what the program had said.
 */
const char	*smlm_ready_report_next(smlm_ready_report_t *r, uint64_t now,
    uint32_t opening, size_t *count);
void		 smlm_ready_report_took(smlm_ready_report_t *r, size_t count);

/*
 * The time from which there is something to write that there was no room or no
 * pause for, or SMLM_NEVER.  A console with room again wakes the firmware too.
 */
uint64_t	 smlm_ready_report_wake(const smlm_ready_report_t *r,
    uint64_t now);

#endif /* !SMLM_READYMADE_REPORT_H */
