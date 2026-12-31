/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What smlm does to a board: it installs the firmware on an ESP32-S3, or it puts a
 * program into the app slot of a board attached to this computer, or removes the one
 * there, hears from the board's firmware what became of it, and for a project's program
 * stays to hear how it fares.  A board is an RP2040 or an RP2350 on USB, or one behind a
 * serial port whose firmware said so while smlm listened, an ESP32-S3 on its own serial
 * port, or the watch over Bluetooth; serial_board.h and rom_board.h have the steps of a
 * load over such a port or to the watch.  Those of a chip on USB, each ending the
 * command at its first failure:
 *
 *  1. it is the only board, or the one of several that the person named
 *     (board_find.h); picotool is there and new enough;
 *  2. if it runs a firmware, it is asked into the chip's loader;
 *  3. the identity line in its flash is of SML/M and of the slot's format
 *     that this smlm writes; any other board is given back as it was;
 *  4. the header's erase unit is erased, and for a program the image is
 *     written, and then the header;
 *  5. the board is restarted;
 *  6. its firmware's report says what the slot holds and how it fares;
 *  7. a project's program that runs is listened to until it stops, the board
 *     is gone or the person interrupts, and each line that it says is shown as it
 *     comes.  Nothing is sent to the board for it;
 *  8. of a program that uses the radio, a report of what became of it is waited
 *     for, at most a stated time: before step 7, and last, once the command has
 *     said how it ended, of a program that has ended or that has no project.
 *
 * A board that restarts comes back at the place where it was attached, and nothing
 * at another place is taken for it.  From step 6 on its console stays open and has
 * one reader, so no line of the program's is lost between two steps.  Before each
 * command that changes the board, the attachment that step 3 identified must be
 * there still.  Nothing here says that a program runs, or that the slot is empty,
 * but on the word of a whole report, or for the first on that of one up to a text
 * of the program's in it.
 */

#ifndef SMLM_BOARD_H
#define SMLM_BOARD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "bluetooth_words.h"
#include "fault_words.h"
#include "firmware_file.h"
#include "program_words.h"
#include "project.h"
#include "serial_ports.h"
#include "slot_report.h"
#include "text_words.h"
#include "tool_run.h"
#include "usb_devices.h"
#include "watch_end.h"

/* The longest image that the slot of any board holds. */
#define	BOARD_IMAGE_BYTES	SMLM_SLOT_RP2040_CAPACITY

/* What the console gave to a read; a count of bytes otherwise. */
#define	BOARD_CONSOLE_LOST	(-1)

/*
 * A program for a board: its image, of 1 to BOARD_IMAGE_BYTES bytes, that the
 * caller has judged, the project that it was built from, or NULL, and what the
 * image says of a fault and asks of the radio.  one_start: the board forgets it at its
 * next restart, as smlm finds with the board.
 */
typedef struct board_program board_program_t;

struct board_program {
	const uint8_t		*image;
	size_t			size;
	const project_t		*project;
	fault_image_t		faults;
	bluetooth_image_t	bluetooth;
	bool			one_start;
};

/*
 * A serial port on which no board was heard.  baud is the rate that a board's
 * console has there.  error is the number of the system's reason why the port
 * did not open, EINVAL being that it does not take that rate, or 0 for one that
 * was listened to; group is the one that may open it, where the person not being
 * in it is the reason, or "".  Both texts are of the system's making, and
 * untrusted.
 */
typedef struct board_port board_port_t;

struct board_port {
	char		path_untrusted[SERIAL_PORT_PATH];
	uint32_t	baud;
	int		error;
	char		group_untrusted[32];
};

/*
 * A chip that smlm loads through picotool: its name; its products on USB, in its
 * loader and with a firmware whose console can take it there; the drive that its
 * loader shows; and the word for one of its boards in the name of a firmware's file.
 */
typedef struct board_chip board_chip_t;

struct board_chip {
	const char	*name;
	uint16_t	loader;
	uint16_t	running;
	const char	*drive;
	const char	*example;
};

/* The chip whose product that is, or NULL. */
const board_chip_t	*board_chip_of(uint16_t product);

/* What a board that is attached lets a person know of it. */
typedef enum board_kind {
	BOARD_KIND_NAMED,	/* it said who it is: identity */
	BOARD_KIND_UNNAMED,	/* it runs something and did not say what */
	BOARD_KIND_LOADER,	/* a chip in its loader */
	BOARD_KIND_FAMILY,	/* an ESP32-S3 or a chip of its family */

	/* These are no choice. */
	BOARD_KIND_HELD,	/* another command has it: it was not asked */
	BOARD_KIND_OTHER,	/* it runs what has no way to a loader */
} board_kind_t;

/*
 * A board on this computer, as a person tells it from others.  port is its serial
 * port, whose path is "" where it has none or none was looked for; place is as in
 * usb_devices.h.  chip is that of a board on USB, and NULL of any other.  failed: it
 * waits in its loader since its firmware failed.  fits: it is one that the command's
 * --board names.
 */
typedef struct board_seen board_seen_t;

struct board_seen {
	board_kind_t		kind;
	const board_chip_t	*chip;
	smlm_slot_identity_t	identity;
	bool			failed;
	bool			fits;
	char			place[USB_PLACE];
	board_port_t		port;
};

static_assert(SERIAL_PORT_PATH == USB_CONSOLE_PATH,
    "a board's port is either sort of path");

/* The attached ones, and the watch. */
#define	BOARDS_KEPT	(USB_DEVICES_KEPT + SERIAL_PORTS_KEPT + 1)

/* What stands for the place of every watch, which is attached nowhere. */
#define	BOARD_PLACE_OF_WATCH	"watch"

/* What choose() gives where it gives no board of the outcome's. */
#define	BOARD_NONE_CHOSEN	(-1)
#define	BOARD_NOBODY_ASKED	(-2)
#define	BOARD_LEFT_MEANWHILE	(-3)

/* Whether the boards that were found are attached still as they were. */
typedef bool	board_watch_t(void *watched);

/*
 * The computer, as the commands use it: its list of devices, picotool, the
 * board's console, a clock and a directory for the files that picotool reads
 * and writes, which is the command's alone; and the serial ports, several of
 * which may be open at a time.  context is handed to each call.
 */
typedef struct board_host board_host_t;
typedef struct board_outcome board_outcome_t;

struct board_host {
	void		*context;
	const char	*directory;
	bool		(*list)(void *context, usb_devices_t *out);
	tool_end_t	(*tool)(void *context, char *const argv[],
			    unsigned seconds, tool_output_t *out);
	/* The path of the device's console; false while it has none. */
	bool		(*console_path)(void *context,
			    const usb_device_t *device,
			    char path[static USB_CONSOLE_PATH]);
	/* False while the device has no console that opens; *out is why. */
	bool		(*open_console)(void *context,
			    const usb_device_t *device, board_port_t *out);
	/* The bytes read within wait_ms, 0 for none, or BOARD_CONSOLE_LOST. */
	int		(*read_console)(void *context, uint8_t *bytes,
			    size_t room, int wait_ms);
	void		(*close_console)(void *context);
	/*
	 * Has the board at the place for this command alone, until keep() or
	 * the command's end.  0, also where it has it already; EWOULDBLOCK
	 * while another command has it; or the number of the system's reason
	 * why that cannot be told.  Nothing of a board is opened before.
	 */
	int		(*hold)(void *context, const char *place);
	/* Gives up the boards at all other places, or with NULL at all. */
	void		(*keep)(void *context, const char *place);
	bool		(*ports)(void *context, serial_ports_t *out);
	/* The open port's number, or -1 with the reason in *out. */
	int		(*open_port)(void *context, const serial_port_t *port,
			    board_port_t *out);
	/* As read_console, of an open port. */
	int		(*read_port)(void *context, int port, uint8_t *bytes,
			    size_t room, int wait_ms);
	/* False when the port does not take them all. */
	bool		(*write_port)(void *context, int port,
			    const uint8_t *bytes, size_t count);
	void		(*close_port)(void *context, int port);
	/*
	 * Has the person told how to open the watch, and starts the program that
	 * looks for it.  What passes between the two is then an open port, or -1
	 * where this computer has no such program.
	 */
	int		(*open_watch)(void *context);
	/* Why that program ended, once its port is closed. */
	watch_end_t	(*watch_end)(void *context);
	/* Sets the open port's two lines; false when it is gone. */
	bool		(*set_lines)(void *context, int port, bool dtr, bool rts);
	/* A number that no one can guess, or 0 where the system gives none. */
	uint32_t	(*draw)(void *context);
	int64_t		(*now_ms)(void *context);
	void		(*sleep_ms)(void *context, int ms);
	/* Whether the person has asked for the end of the command. */
	bool		(*interrupted)(void *context);
	/* Whether anyone still reads the command's words. */
	bool		(*is_read)(void *context);
	/*
	 * Asks which of the outcome's boards is meant.  Its place among them, or
	 * BOARD_NONE_CHOSEN from a person who names none or interrupts, or
	 * BOARD_NOBODY_ASKED where no person is at a terminal.  While the
	 * person thinks, watch is called with watched again and again, and
	 * BOARD_LEFT_MEANWHILE is given once it says no.
	 */
	int		(*choose)(void *context,
			    const board_outcome_t *outcome, board_watch_t *watch,
			    void *watched);
	/* An installation is so many hundredths on its way, and not at its end. */
	void		(*installs)(void *context, unsigned percent);
	/* The command goes on beside the outcome's boards that others have. */
	void		(*leaves)(void *context,
			    const board_outcome_t *outcome);
	/*
	 * The board is SML/M's, and the command goes on.  failed: it waits
	 * in its loader since its firmware failed.
	 */
	void		(*found)(void *context,
			    const smlm_slot_identity_t *identity, bool failed);
	/* The program runs: once, ahead of all that is said of it. */
	void		(*runs)(void *context,
			    const board_program_t *program);
	/*
	 * A line of the program's own: a text, or the count of those so far where
	 * that tells news; news goes ahead of the text.  It may take as long as the
	 * reader of the words takes, and now_ms() leaves that time out.
	 */
	void		(*says)(void *context, const board_program_t *program,
			    const smlm_slot_said_t *said, text_news_t news);
	/* A report of a program that runs; was is all zero with the first. */
	void		(*fares)(void *context,
			    const board_program_t *program,
			    const smlm_slot_report_t *was,
			    const smlm_slot_report_t *report);
	/*
	 * What became of the radio that the program asks for, state 0 of it being
	 * that the board did not say; ended says that the program has.
	 */
	void		(*radio)(void *context,
			    const board_program_t *program,
			    const smlm_slot_radio_t *radio, bool ended);
	/* How the command ended; only radio() can follow. */
	void		(*ended)(void *context,
			    const board_outcome_t *outcome);
};

/* How a command ended. */
typedef enum board_end {
	/* As asked: the program runs, or the slot is empty. */
	BOARD_RUNS,
	BOARD_CLEARED,
	BOARD_INSTALLED,

	/* No command was sent to a board. */
	BOARD_NO_PICOTOOL,
	BOARD_OLD_PICOTOOL,
	BOARD_NO_FILE,		/* no file in directory could be written */

	/* The board on the serial port got no byte. */
	BOARD_TOO_LARGE,	/* its slot holds less than the image */
	BOARD_NO_NUMBER,	/* the system gave no number for the command */

	/* No board was settled on, and none was touched. */
	BOARD_UNLISTED,		/* the list of devices could not be read */
	BOARD_IN_USE,		/* another command has it: held */
	BOARD_NO_LOCK,		/* lock_error is why */
	BOARD_NONE,		/* none is there that smlm can load */
	BOARD_TOO_MANY,		/* more devices than are kept */
	BOARD_SEVERAL,		/* none was named, and nobody could be asked */
	BOARD_NOT_FIT,		/* --board fits none or several */
	BOARD_NOT_CHOSEN,	/* the person asked named none */
	BOARD_CHANGED,		/* one of them left while the person was asked */

	/* The board that was settled on is not there any more. */
	BOARD_GONE,		/* nothing is at its place */
	BOARD_EXCHANGED,	/* another attachment */
	BOARD_OTHER_NAME,	/* its loader names another: identity */

	/* The board is not one that this smlm can write. */
	BOARD_FOREIGN,		/* it runs another firmware */
	BOARD_EMPTY_LOADER,	/* in its loader, without SML/M */
	BOARD_OTHER_FORMAT,	/* identity says which SML/M */
	BOARD_NO_LOADER,	/* it did not go into its loader */
	BOARD_UNREAD,		/* the identity could not be read from it */

	BOARD_WRITE_FAILED,
	BOARD_NO_ANSWER,	/* the serial port's board answers no request */
	BOARD_PORT_LOST,	/* the serial port went away */

	/* The watch could not be reached over Bluetooth, or not any more. */
	BOARD_WATCH_NO_HELPER,	/* this computer has no program for it */
	BOARD_WATCH_REFUSED,	/* the system does not let it use Bluetooth */
	BOARD_WATCH_OFF,	/* Bluetooth is switched off */
	BOARD_WATCH_NONE,	/* none waits for a program */
	BOARD_WATCH_SEVERAL,	/* more than one does */
	BOARD_WATCH_GONE,	/* it was reached and answers no more */
	BOARD_WATCH_FAILED,	/* the program ended by itself */
	/* The loader in an ESP32-S3's ROM, or another chip on such a port. */
	BOARD_UNOPENED,		/* the last of ports has the reason */
	BOARD_OTHER_CHIP,	/* chip_number */
	BOARD_RESTRICTED,	/* its loader neither reads nor sets it up */
	BOARD_SEALED,		/* it takes signed or encrypted firmware alone */
	BOARD_UNKNOWN,		/* this smlm has no board of the identity's name */
	BOARD_START_UNSEEN,	/* written, and no report came on the port */
	BOARD_STAYED_IN_LOADER,	/* written, and the loader answers still */

	/* The slot was written, and the board did not say what it should. */
	BOARD_NO_RESTART,
	BOARD_BACK_IN_LOADER,
	BOARD_NO_CONSOLE,	/* its console did not open */
	BOARD_SILENT,		/* no whole report came */
	BOARD_UNFIT,		/* its flash is too small for its firmware */
	BOARD_NO_PROGRAM,
	BOARD_UNREADABLE_SLOT,
	BOARD_OTHER_PROGRAM,	/* the digest is not the image's */
	BOARD_FAILED,		/* SML/M failed there, and starts no program */
	BOARD_DAMAGED,
	BOARD_REFUSED,		/* report has the rule */
	BOARD_NOT_STARTED,	/* admitted, and not said to run */
	BOARD_PROGRAM_ENDED,	/* report has the processes */
	BOARD_STILL_HOLDS,	/* the slot was to be empty */

	/* The program ran, and smlm no longer hears of it. */
	BOARD_LEFT,		/* the person interrupted, or reads no more */
	BOARD_UNPLUGGED,
	BOARD_FELL_BACK,	/* the board is in its loader */
	BOARD_LOST,		/* it is attached and has no console */

	BOARD_INTERRUPTED,
} board_end_t;

/*
 * What the slot holds as far as a load through a chip's ROM came; a command that has
 * not come to a change leaves the earlier program, or none, as it was.
 */
typedef enum board_holds {
	BOARD_HOLDS_EARLIER,
	BOARD_HOLDS_EARLIER_OR_NONE,
	BOARD_HOLDS_NONE,
	BOARD_HOLDS_NEW_OR_NONE,
	BOARD_HOLDS_NEW,
} board_holds_t;

#define	BOARD_REASON_BYTES	160

/*
 * What a command saw of the firmware on a board that its chip's ROM loads.  An
 * installation that was cut can leave a part of one, which nothing should start.
 */
typedef enum board_firmware {
	BOARD_FIRMWARE_UNSEEN,
	BOARD_FIRMWARE_WRITTEN,	/* to the end of the part that comes last */
	BOARD_FIRMWARE_CUT,	/* that end is erased */
	BOARD_FIRMWARE_OTHERS,	/* the chip is none that smlm installs one on */
} board_firmware_t;

/*
 * A command's outcome.  changed: a command that erases or writes was sent, so
 * what the slot holds is known only from a report.  in_loader: a board that ran
 * was taken into its loader and may be there still.  tool is how the picotool
 * command that ended the work ended, and reason what it said last.  was is the
 * report that fares() was handed last, all zero before the first.  told_running: runs()
 * was called.  chip is that of
 * the board settled on, and NULL before that and for one on a serial port.
 *
 * serial: the board is on a serial port, and its slot holds capacity bytes;
 * watch says that the port is the watch's, and that no other board was asked for;
 * loader_waits says that its loader was heard waiting after a failure of the
 * firmware, and memory_failed that it could not write its memory.  ports are
 * the port_count serial ports on which no board was heard.
 *
 * rom: the board is loaded by its chip's ROM, holds says what the slot then holds, and
 * chip_number is Espressif's of the chip that answered, 0 for one that did not say.
 * firmware is what was seen of the firmware on it.
 *
 * installs: the command writes the board's firmware.  Once changed is set the board
 * holds a part of one, until end is BOARD_INSTALLED; holds says nothing then.
 *
 * boards are the board_count that the command found and can load, and others the
 * other_count that it cannot; the boards' names are looked for only where there is
 * something to tell apart.  which is the command's --board, or NULL.
 * held are the held_count that other commands have.  Each is of the kind HELD, or
 * FAMILY where its port says that much, with fits for the one whose port or place
 * which is.
 */
struct board_outcome {
	board_end_t		end;
	bool			stop;
	bool			installs;
	bool			changed;
	bool			in_loader;
	smlm_slot_identity_t	identity;
	board_program_t		program;
	const board_chip_t	*chip;
	smlm_slot_report_t	was;
	smlm_slot_report_t	report;
	bool			told_running;
	tool_end_t		tool;
	char			reason_untrusted[BOARD_REASON_BYTES];
	bool			serial;
	bool			watch;
	uint32_t		capacity;
	bool			loader_waits;
	bool			memory_failed;
	bool			rom;
	board_holds_t		holds;
	uint32_t		chip_number;
	board_firmware_t	firmware;
	size_t			port_count;
	board_port_t		ports[SERIAL_PORTS_KEPT];
	const char		*which;
	size_t			board_count;
	board_seen_t		boards[BOARDS_KEPT];
	size_t			other_count;
	board_seen_t		others[USB_DEVICES_KEPT];
	size_t			held_count;
	board_seen_t		held[BOARDS_KEPT];
	int			lock_error;
};

/*
 * Puts the program into the board's slot, or with NULL removes the one there.
 * The board is the only one there, or the one that which fits: a part of its
 * name, its port or its place.  With which NULL the host is asked among several.
 * The watch is looked for only where which is a part of its name and fits no board
 * that is attached.
 */
void	board_write_slot(const board_host_t *host,
    const board_program_t *program, const char *which, board_outcome_t *out);

/*
 * Writes the firmware on the board whose port or place which is, among the ESP32-S3s
 * alone; no other board's port is opened.  With which NULL the host is asked also where
 * there is one, since the software on it is lost.
 */
void	board_install(const board_host_t *host, const firmware_t *firmware,
    const char *which, board_outcome_t *out);

/*
 * Writes a line for each of the outcome's boards, with fitting only for those that
 * fit, with its number from 1 where numbered, and why the console of one did not
 * open; and one for each that smlm cannot load, but not with fitting.
 */
void	board_say_boards(FILE *to, const board_outcome_t *outcome, bool numbered,
    bool fitting);

/*
 * The boards that were found; and where one is known by its chip's family alone, the
 * ports on which none was heard.
 */
void	board_say_all(FILE *to, const board_outcome_t *outcome, bool numbered);

/* Which boards other commands have, if any, and how to reach one. */
void	board_say_held(FILE *to, const board_outcome_t *outcome);

/* How far an installation is on its way, in hundredths. */
void	board_say_installs(FILE *to, unsigned percent);

/*
 * Writes that nothing on the serial port says SML/M, or why it did not open, and
 * what to do about the latter.
 */
void	board_say_port(FILE *to, const board_port_t *port);

/* Writes what found() tells. */
void	board_say_found(FILE *to, const smlm_slot_identity_t *identity,
    bool failed);

/* Says that the program runs, with its devices; program_words.h has its faults. */
void	board_say_running(FILE *to, const board_program_t *program);

/* What says() is told, in lines that are each whole. */
void	board_say_said(FILE *to, const board_program_t *program,
    const smlm_slot_said_t *said, text_news_t news);

/*
 * Says why the board refused the program; of an image that it does not run, where the
 * board is of another release than this smlm, what board_say_releases() does.
 */
void	board_say_refused(FILE *to, const board_program_t *program,
    const smlm_slot_report_t *report, const board_chip_t *chip,
    const char *release);

/*
 * Says that the board and this smlm are of two releases, and what to do; release is
 * this smlm's own, and chip the board's, NULL for one on a serial port.
 */
void	board_say_releases(FILE *to, const smlm_slot_identity_t *identity,
    const board_chip_t *chip, const char *release);

/*
 * How smlm exits when a command that had the board ended so: with success where the
 * board runs the program or has none, as asked, or the program came to its end without
 * a fault, and else by whether the board was changed.
 */
int	board_exit_status(const board_outcome_t *outcome);

/* Writes the outcome in words, release being this smlm's own version. */
void	board_say(FILE *to, const board_outcome_t *outcome,
    const char *release);

/*
 * What makes the program of smlm run: in *program, which lives until
 * board_command() returns, or false with its words said and smlm's exit status
 * in *status.  directory is the command's own for its files; interrupted tells
 * that a signal has come, and its end is then to come soon.
 */
typedef bool	board_maker_t(void *context, const char *directory,
    int (*interrupted)(void), board_program_t *program, int *status);

/*
 * smlm run with the program that make makes, which is called before a board is
 * looked for, and with make NULL smlm stop: the whole command on this computer,
 * for the board that which fits (board_write_slot()),
 * with its words on standard output and error.  Returns smlm's exit status; a
 * signal that ended the command is in *signo, which is otherwise 0.
 */
int	board_command(board_maker_t *make, void *context, const char *which,
    int *signo);

/* smlm install, with the firmware, in the same way. */
int	board_install_command(const firmware_t *firmware, const char *which,
    int *signo);

#endif /* !SMLM_BOARD_H */
