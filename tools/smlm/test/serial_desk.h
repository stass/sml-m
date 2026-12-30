/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A desk with boards on serial ports, for the tests of a load over one: the
 * code of the ready-made firmware's load mode and of its reader of a request,
 * over a memory that judges each write (loader_board.h), behind two wires with
 * the timing of a console's rate.  The wires lose, damage and echo bytes; the
 * board is reset, loses power or its cable at a chosen byte.  Time is the
 * desk's own.  What the firmware's normal mode says is written here.
 */

#ifndef SMLM_SERIAL_DESK_H
#define SMLM_SERIAL_DESK_H

#include "board.h"
#include "loader_board.h"

/* What happens at the byte numbered event_at of both wires, from 0. */
typedef enum desk_event {
	DESK_NOTHING,
	DESK_RESET,		/* by hand */
	DESK_POWER,		/* lost and back */
	DESK_UNPLUG,		/* the bridge's cable */
	DESK_HANG,		/* the firmware, until its watchdog's reset */
} desk_event_t;

/* Whose bytes come back to them. */
typedef enum desk_echo {
	DESK_NO_ECHO,
	DESK_ECHO_BOARD,
	DESK_ECHO_SMLM,
} desk_echo_t;

/* What is behind a port. */
typedef enum desk_port {
	DESK_BOARD,		/* the board */
	DESK_SILENT,		/* nothing that speaks */
	DESK_TEXT,		/* another firmware's text */
	DESK_ANOTHER,		/* a second board, which only says who it is */
	DESK_KEPT,		/* a board's word kept from before, then nothing */
	DESK_HELD,		/* a port that another program holds */
	DESK_FORBIDDEN,		/* a port of a group that the person is not in */
	DESK_RATELESS,		/* a port that does not take the rate */
} desk_port_t;

#define	DESK_PORTS	4
#define	DESK_WIRE	8192

/* Bytes under way, each with the time in microseconds when it is there. */
typedef struct desk_wire {
	uint8_t		bytes[DESK_WIRE];
	int64_t		at[DESK_WIRE];
	size_t		first;
	size_t		count;
	int64_t		busy_until;
	/* The bytes from lose_at on, lose_count of them, are lost. */
	size_t		carried;
	size_t		lose_at;
	size_t		lose_count;
} desk_wire_t;

/* A mode of the firmware, or none while the board starts or hangs. */
typedef enum desk_mode {
	DESK_OFF,
	DESK_NORMAL,
	DESK_LOAD,
	DESK_HUNG,
} desk_mode_t;

/* A text that a process says, as the firmware spells it. */
typedef struct desk_text {
	uint32_t	process;
	const char	*spelled;
} desk_text_t;

/*
 * A program that says count texts, every_us apart; count 0 for one that never speaks.
 * With texts NULL the one numbered N, from 0, is "line N", from the process N % 2;
 * otherwise it is texts[N], short enough for a line.  Its queue keeps DESK_QUEUE texts,
 * kept_count of them in kept, and refuses more: said of them so far, of which the
 * firmware has told up to told.
 */
#define	DESK_QUEUE	20

typedef struct desk_speech {
	const desk_text_t	*texts;
	uint64_t	count;
	int64_t		every_us;
	uint64_t	said;
	uint64_t	told;
	uint64_t	kept[DESK_QUEUE];
	size_t		kept_count;
} desk_speech_t;

typedef struct desk {
	/* The board. */
	loader_board_t		board;
	smlm_loader_t		loader;
	smlm_request_reader_t	reader;
	desk_mode_t		mode;
	smlm_reset_record_t	record;
	uint32_t		number;		/* this start's */
	const char		*identity;	/* the line; NULL: BOARD_IDENTITY */
	const char		*prints;	/* the program, after each report */
	const char		*app;		/* its lines; NULL: it runs */
	const char		*app_later;	/* and once the radio changed */
	desk_speech_t		speech;
	int64_t			report_at;	/* the next one; its opening's */
	const char *const	*radio;		/* the lines, each a while on */
	bluetooth_image_t	bluetooth;	/* what the program asks */
	shared_heap_t		heap;		/* and what it shares */
	const fault_image_t	*classes;	/* or its classes and that */
	bool			fails;		/* any program hangs the firmware */
	bool			deaf;		/* no request is heard */
	int64_t			due;		/* the next start, line or reset */
	int64_t			started_at;
	int			astray;		/* lines but requests outside a loader */
	bool			line_begins;	/* with the next byte heard */
	int			loads;		/* starts of the load mode */

	/*
	 * It is the watch, on no port: its button is let go at press_at, or never with
	 * 0.  Its link, up while unplugged is false, ends at each reset and by itself
	 * with DESK_UNPLUG, and is up again at link_at, or not with 0.  The program
	 * that carries the lines gives up at given_up_at, helper_end being why.
	 */
	bool			watch;
	int64_t			press_at;
	int64_t			press_again_at;	/* the same, later */
	int64_t			power_at;	/* it loses power; 0: never */
	int64_t			away_at;	/* it is carried away; 0: never */
	bool			pressed;
	bool			was_linked;
	int64_t			link_at;
	int64_t			given_up_at;
	int64_t			off_at;		/* the computer's Bluetooth; 0: never */
	bool			no_helper;
	bool			forged;		/* a device that calls itself so */
	watch_end_t		helper_end;	/* set before: it ends so at once */

	/* The wires. */
	desk_wire_t		to_board;
	desk_wire_t		to_host;
	uint32_t		random;
	uint32_t		loss;		/* bytes in a million */
	desk_echo_t		echo;
	desk_event_t		event;
	size_t			event_at;
	bool			happened;
	int64_t			happened_at;

	/* The computer. */
	int64_t			now;		/* in microseconds */
	size_t			rp2040s;
	const char		*which;		/* --board */
	int			answer;		/* choose()'s */
	bool			exchanged;	/* all of them, meanwhile */
	size_t			port_count;
	desk_port_t		ports[DESK_PORTS];
	const char		*taken;		/* a place that another command has */
	char			owns[USB_PLACE];	/* the command's own */
	bool			unguarded;	/* it wrote elsewhere */
	bool			open[DESK_PORTS];
	bool			gave[DESK_PORTS];	/* what a DESK_KEPT kept */
	int			wrote[DESK_PORTS];
	bool			unplugged;
	bool			leaves;		/* the port, at each reset */
	int			returns;	/* of the port */
	bool			swapped;	/* another device came back */
	bool			moved;		/* or it did at another place */
	bool			renamed;	/* another board of SMLMicro's did */
	int			wrote_unheard;	/* to it */
	int64_t			back_at;	/* 0: never */
	int64_t			interrupt_at;	/* 0: never */
	uint32_t		drawn;		/* the numbers drawn */
	bool			sent_late;	/* a byte after the interrupt */
	int			tools;		/* the runs of picotool */
	char			said[8192];	/* found(), says(), radio() ... */
	bool			is_over;	/* ended() was called */
	int64_t			over_at;	/* then */
	int			opens;		/* of any port */
	char			last[512];	/* radio() behind it */
	int64_t			unread_at;	/* the words; 0: never */
	board_outcome_t		outcome;
} desk_t;

extern desk_t	desk;

/*
 * Lays a new desk with one board on one port, whose slot holds the size bytes at
 * earlier as a program, or none with size 0; desk_clear releases it.
 */
void	desk_lay(const uint8_t *earlier, size_t size);
void	desk_clear(void);

/*
 * The same with the watch alone, whose button is let go so many ms on, or never with
 * a time below 0.
 */
void	desk_lay_watch(const uint8_t *earlier, size_t size, int press_in_ms);

/*
 * One command: smlm run with the size bytes at image, of the project or NULL, or
 * with image NULL smlm stop.  Its words are then in out, of room bytes.  One that
 * wrote to a board which it did not have to itself gives BOARD_NO_LOCK.
 */
board_end_t	desk_command(const uint8_t *image, size_t size,
    const project_t *project, char *out, size_t room);

/* The calls of the desk's computer. */
extern const board_host_t	desk_host;

/* Whether the slot holds these bytes as its program; none with size 0. */
bool	desk_holds(const uint8_t *image, size_t size);

/* A number of the desk's own run of them. */
uint32_t	desk_random(void);

#endif /* !SMLM_SERIAL_DESK_H */
