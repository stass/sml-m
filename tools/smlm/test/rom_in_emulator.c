/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * smlm's load, stop and installation against the loader in the ESP32-S3's own ROM, which an
 * emulator of the chip runs, over the chip's UART:
 *
 *	rom_in_emulator FLASH CASE FIRMWARE PROGRAM EMULATOR ARGUMENT...
 *
 * FLASH is the file that the emulator has for the chip's flash, laid anew for each
 * command.  With `-` for FIRMWARE it has a pattern, the identity line and an earlier
 * program, and no firmware that would start; else the boot image FIRMWARE, and PROGRAM
 * is what the command loads, whose fate the firmware then reports; an installation
 * writes FIRMWARE's file over the pattern.  A reset by the port's lines is a new start
 * of the emulator, in its loader where the lines ask for that, since the emulator has no
 * USB.  CASE is one of the names at the end.  A failure is told and ends the program
 * with 1; an emulator that it started never outlives it.
 */

#define	_XOPEN_SOURCE	700

#include <sys/socket.h>
#include <sys/wait.h>

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "board.h"
#include "file_sink.h"
#include "rom_answer.h"
#include "rom_command.h"
#include "sha256.h"
#include "slot_header.h"
#include "slot_report.h"
#include "slot_rules.h"

enum {
	MEGABYTE = 1024 * 1024,
	MOST_FLASH = 16 * MEGABYTE,
	UNIT = SMLM_SLOT_ESP32S3_ERASE_BYTES,
	HEADER_AT = SMLM_SLOT_ESP32S3_HEADER_ADDRESS,
	IMAGE_AT = SMLM_SLOT_ESP32S3_IMAGE_ADDRESS,
	CAPACITY = SMLM_SLOT_ESP32S3_CAPACITY,
	SLOT_END = IMAGE_AT + CAPACITY,
	SMALL = 5000,
	/* A start of the emulated chip and two reports, on a host with other work. */
	REPORTS_MS = 60000,
	/* In which a firmware that starts has said more than one. */
	SILENCE_MS = 15000,
	ARGUMENTS = 40,
	NEVER = 1 << 20,
	/* The numbers of the loader's commands that an installation is cut at. */
	FLASH_BEGIN = 0x02,
	FLASH_DATA = 0x03,
	FLASH_READ = 0x0E,
	/* What stands outside the slot. */
	PATTERN = 0xA5,
};

#define	IDENTITY	"smlmicro 00000002 0.1 ESP32-S3 in QEMU\n"

/* What happens at the command whose turn it is. */
typedef enum cut {
	CUT_NONE,
	CUT_POWER,	/* the emulator ends as soon as the command is sent */
	CUT_WORKED,	/* and once it had time for it */
	CUT_RESET,	/* the chip starts from flash, and the port stays */
	CUT_INTERRUPT,	/* the person's, of smlm alone */
	CUTS,
} cut_t;

static struct {
	const char	*path;
	char		*const *emulator;
	pid_t		 child;
	int		 port;		/* -1 while none is open */
	int		 chip;		/* the other end, for each emulator in turn */
	bool		 lost;
	bool		 interrupted;
	bool		 flag;
	int		 starts;	/* from flash, by the lines */
	int		 commands;
	int		 cut_at;
	uint8_t		 cut_number;	/* 0: cut_at counts all; else these alone */
	int		 numbered;	/* so many of them were sent */
	cut_t		 cut;
	uint8_t		 seen[1024];	/* the numbers of the commands sent */
	board_outcome_t	 outcome;
	const project_t	*project;	/* the program's; NULL: smlm does not stay */
	FILE		*words;		/* what the person is told then */
} rig = { .port = -1, .chip = -1 };

/* The board's flash, of the size that its firmware's boot image states. */
static uint8_t	flash[MOST_FLASH];
static uint8_t	laid[MOST_FLASH];	/* as flash was before the command */
static size_t	flash_bytes = 8 * MEGABYTE;
static uint8_t	firmware[HEADER_AT];
static size_t	firmware_bytes;
static size_t	program_bytes;		/* of images[1] */
static uint8_t	images[2][CAPACITY];

static void
end_emulator(void)
{
	if (rig.child <= 0)
		return;
	(void)kill(rig.child, SIGKILL);
	(void)waitpid(rig.child, NULL, 0);
	rig.child = 0;
}

[[noreturn]] static void
fail(const char *what)
{
	end_emulator();
	fprintf(stderr, "rom_in_emulator: %s (command %d of kind %d, end %d)\n",
	    what, rig.cut_at, (int)rig.cut, (int)rig.outcome.end);
	exit(1);
}

#define	REQUIRE(cond) do {						\
	if (!(cond))							\
		fail(#cond);						\
} while (0)

static void
start_emulator(bool in_loader)
{
	static char loader[] = "driver=esp32s3.gpio,property=strap_mode,value=0x07";
	static char global[] = "-global";
	extern char **environ;
	posix_spawn_file_actions_t actions;
	char *argv[ARGUMENTS + 3];
	size_t count = 0;

	while (rig.emulator[count] != NULL && count < ARGUMENTS) {
		argv[count] = rig.emulator[count];
		count++;
	}
	if (in_loader) {
		argv[count++] = global;
		argv[count++] = loader;
	}
	argv[count] = NULL;
	REQUIRE(posix_spawn_file_actions_init(&actions) == 0 &&
	    posix_spawn_file_actions_adddup2(&actions, rig.chip, 0) == 0 &&
	    posix_spawn_file_actions_adddup2(&actions, rig.chip, 1) == 0 &&
	    posix_spawn(&rig.child, argv[0], &actions, NULL, argv, environ) == 0);
	(void)posix_spawn_file_actions_destroy(&actions);
}

/* ---- the computer ------------------------------------------------------------- */

static bool
list_devices(void *context, usb_devices_t *out)
{
	(void)context;
	out->count = 0;
	return (true);
}

static bool
list_ports(void *context, serial_ports_t *out)
{
	(void)context;
	out->count = rig.lost ? 0 : 1;
	out->items[0] = (serial_port_t){ .attachment = 1,
	    .bridge = &serial_bridge_of_rom,
	    .path_untrusted = "/dev/emulator" };
	return (true);
}

static int
open_port(void *context, const serial_port_t *port, board_port_t *out)
{
	int ends[2];

	(void)context;
	(void)port;
	*out = (board_port_t){ .error = 0 };
	REQUIRE(rig.port == -1 &&
	    socketpair(AF_UNIX, SOCK_STREAM, 0, ends) == 0 &&
	    fcntl(ends[0], F_SETFD, FD_CLOEXEC) == 0 &&
	    fcntl(ends[1], F_SETFD, FD_CLOEXEC) == 0);
	rig.port = ends[0];
	rig.chip = ends[1];
	return (rig.port);
}

static int
read_port(void *context, int port, uint8_t *bytes, size_t room, int wait_ms)
{
	struct pollfd p = { .fd = port, .events = POLLIN };
	ssize_t count;

	(void)context;
	if (rig.lost)
		return (BOARD_CONSOLE_LOST);
	if (poll(&p, 1, wait_ms) <= 0)
		return (0);
	count = read(port, bytes, room);
	return (count > 0 ? (int)count : BOARD_CONSOLE_LOST);
}

static void
take_away(cut_t cut)
{
	if (cut == CUT_INTERRUPT) {
		rig.interrupted = true;
		return;
	}
	if (cut == CUT_WORKED)
		(void)poll(NULL, 0, 200);
	end_emulator();
	if (cut == CUT_RESET)
		start_emulator(false);
	else
		rig.lost = true;
}

static bool
write_port(void *context, int port, const uint8_t *bytes, size_t count)
{
	int number = rig.commands++;
	size_t done = 0;
	ssize_t wrote;

	(void)context;
	if (rig.lost)
		return (false);
	if (number < (int)sizeof(rig.seen))
		rig.seen[number] = bytes[2];
	while (done < count) {
		wrote = write(port, bytes + done, count - done);
		REQUIRE(wrote > 0 || errno == EINTR);
		done += wrote > 0 ? (size_t)wrote : 0;
	}
	if (rig.cut_number != 0)
		number = bytes[2] == rig.cut_number ? rig.numbered++ : -1;
	if (rig.cut != CUT_NONE && number == rig.cut_at)
		take_away(rig.cut);
	return (true);
}

static void
close_port(void *context, int port)
{
	(void)context;
	REQUIRE(port == rig.port);
	end_emulator();
	(void)close(rig.port);
	(void)close(rig.chip);
	rig.port = rig.chip = -1;
}

static bool
set_lines(void *context, int port, bool dtr, bool rts)
{
	(void)context;
	(void)port;
	if (rig.lost)
		return (false);
	if (!rts)
		rig.flag = dtr;
	if (rts && !dtr) {
		end_emulator();
		rig.starts += !rig.flag;
		start_emulator(rig.flag);
	}
	return (true);
}

static int64_t
now_ms(void *context)
{
	struct timespec t;

	(void)context;
	(void)clock_gettime(CLOCK_MONOTONIC, &t);
	return ((int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

static void
sleep_ms(void *context, int ms)
{
	(void)context;
	(void)poll(NULL, 0, ms);
}

static bool
interrupted(void *context)
{
	(void)context;
	return (rig.interrupted);
}

static bool
is_read(void *context)
{
	(void)context;
	return (true);
}

static void
found(void *context, const smlm_slot_identity_t *identity, bool failed)
{
	(void)context;
	(void)identity;
	(void)failed;
}

static void
ended(void *context, const board_outcome_t *outcome)
{
	(void)context;
	(void)outcome;
}

static void
starts(void *context, const board_program_t *program)
{
	(void)context;
	board_say_running(rig.words, program);
}

static void
says(void *context, const board_program_t *program, const smlm_slot_said_t *said,
    text_news_t news)
{
	(void)context;
	board_say_said(rig.words, program, said, news);
}

static void
fares(void *context, const board_program_t *program,
    const smlm_slot_report_t *was, const smlm_slot_report_t *report)
{
	(void)context;
	board_say_faults(file_sink(rig.words), &program->faults,
	    program->project, was, report);
}

static void
installs(void *context, unsigned percent)
{
	(void)context;
	(void)percent;
}

/* No other command has a board here. */
static int
hold(void *context, const char *place)
{
	(void)context;
	(void)place;
	return (0);
}

static void
keep(void *context, const char *place)
{
	(void)context;
	(void)place;
}

static const board_host_t	host = {
	.directory = "/nonexistent",
	.list = list_devices,
	.hold = hold,
	.keep = keep,
	.ports = list_ports,
	.open_port = open_port,
	.read_port = read_port,
	.write_port = write_port,
	.close_port = close_port,
	.set_lines = set_lines,
	.now_ms = now_ms,
	.sleep_ms = sleep_ms,
	.interrupted = interrupted,
	.is_read = is_read,
	.installs = installs,
	.found = found,
	.runs = starts,
	.says = says,
	.fares = fares,
	.ended = ended,
};

/* ---- the flash -------------------------------------------------------------------- */

static void
lay_program(const uint8_t *image, size_t size)
{
	rom_program_t program = { image, size, { 0 } };

	smlm_sha256(program.image, program.size, program.digest);
	rom_header_unit(&program, flash + HEADER_AT);
	memcpy(flash + IMAGE_AT, image, size);
}

static void
write_flash(void)
{
	int fd;

	memcpy(laid, flash, flash_bytes);
	fd = open(rig.path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
	REQUIRE(fd != -1);
	for (size_t done = 0; done < flash_bytes;) {
		const ssize_t wrote = write(fd, flash + done, flash_bytes - done);

		REQUIRE(wrote > 0);
		done += (size_t)wrote;
	}
	REQUIRE(close(fd) == 0);
}

static void
lay_flash(void)
{
	memset(flash, PATTERN, flash_bytes);
	if (firmware_bytes != 0)
		memcpy(flash, firmware, firmware_bytes);
	else
		memcpy(flash + SMLM_SLOT_ESP32S3_IDENTITY_ADDRESS, IDENTITY,
		    strlen(IDENTITY));
	lay_program(images[0], SMALL);
	write_flash();
}

static void
read_back(void)
{
	const int fd = open(rig.path, O_RDONLY);

	REQUIRE(fd != -1);
	for (size_t done = 0; done < flash_bytes;) {
		const ssize_t count = read(fd, flash + done, flash_bytes - done);

		REQUIRE(count > 0);
		done += (size_t)count;
	}
	(void)close(fd);
}

/* Whether nothing outside the slot was touched. */
static bool
is_outside_whole(void)
{
	for (size_t i = 0; i < flash_bytes; i++) {
		if (i >= HEADER_AT && i < SLOT_END)
			continue;
		if (flash[i] != laid[i])
			return (false);
	}
	return (true);
}

/* The slot has no program, the earlier one whole or the new one whole. */
static bool
holds(const uint8_t *image, size_t size)
{
	uint8_t digest[SMLM_SHA256_BYTES];
	smlm_slot_program_t program;

	if (smlm_slot_read_header(flash + HEADER_AT, UNIT, CAPACITY, &program) !=
	    SMLM_SLOT_SLOT_STATE_PRESENT)
		return (image == NULL);
	smlm_sha256(flash + IMAGE_AT, program.length, digest);
	if (memcmp(digest, program.digest, sizeof(digest)) != 0) {
		/* A header that was cut has the end of its digest erased. */
		memset(digest, SMLM_SLOT_ERASED_BYTE, sizeof(digest));
		return (image == NULL &&
		    memcmp(digest, program.digest + 24, 8) == 0);
	}
	return (image != NULL && program.length == size &&
	    memcmp(flash + IMAGE_AT, image, size) == 0);
}

static bool
is_told_truly(bool stop, size_t size)
{
	const bool none = holds(NULL, 0);
	const bool earlier = holds(images[0], SMALL);
	const bool new = !stop && holds(images[1], size);

	switch (rig.outcome.holds) {
	case BOARD_HOLDS_EARLIER:
		return (earlier);
	case BOARD_HOLDS_EARLIER_OR_NONE:
		return (earlier || none);
	case BOARD_HOLDS_NONE:
		return (none);
	case BOARD_HOLDS_NEW_OR_NONE:
		return (new || none);
	case BOARD_HOLDS_NEW:
		return (new);
	}
	return (false);
}

/* One command on a flash laid anew, and what it left judged. */
static board_end_t
command(bool stop, size_t size, int cut_at, cut_t cut)
{
	board_program_t program = { .image = images[1], .size = size,
	    .project = rig.project };

	fault_image_read(&program.faults, images[1], size);
	lay_flash();
	rig.lost = rig.flag = false;
	rig.commands = 0;
	rig.cut_at = cut_at;
	rig.cut = cut;
	board_write_slot(&host, stop ? NULL : &program, NULL, &rig.outcome);
	REQUIRE(rig.child == 0 && rig.port == -1);
	read_back();
	REQUIRE(is_outside_whole());
	REQUIRE(is_told_truly(stop, size));
	return (rig.outcome.end);
}

/* ---- the cases --------------------------------------------------------------------- */

/* The program is written and read back; no firmware is there to be seen starting. */
static void
load(void)
{
	REQUIRE(command(false, SMALL, NEVER, CUT_NONE) == BOARD_START_UNSEEN);
	REQUIRE(rig.outcome.holds == BOARD_HOLDS_NEW);
	REQUIRE(command(true, 0, NEVER, CUT_NONE) == BOARD_CLEARED);
}

/* The longest image, whose erase takes whole blocks of the flash. */
static void
longest(void)
{
	REQUIRE(command(false, CAPACITY, NEVER, CUT_NONE) == BOARD_START_UNSEEN);
	REQUIRE(rig.outcome.holds == BOARD_HOLDS_NEW);
}

/* Of the many reads of one unit in a row, the first and the last are cut. */
static bool
is_step(const uint8_t *seen, int at, int count)
{
	enum { READ = 0x0E };

	return (seen[at] != READ || at == 0 || at + 1 == count ||
	    seen[at - 1] != READ || seen[at + 1] != READ);
}

static void
cuts(bool stop, cut_t cut)
{
	uint8_t seen[sizeof(rig.seen)];
	int count;

	(void)command(stop, SMALL, NEVER, CUT_NONE);
	count = rig.commands;
	REQUIRE(count < (int)sizeof(seen));
	memcpy(seen, rig.seen, sizeof(seen));
	for (int at = 0; at < count; at++)
		if (is_step(seen, at, count))
			(void)command(stop, SMALL, at, cut);
}

/*
 * Sends a command that smlm has not, with count words, and gives the word that its
 * answer has in its head.  No byte of the words may need an escape.
 */
static uint32_t
say_words(uint8_t number, const uint32_t *words, size_t count)
{
	uint8_t frame[10 + 4 * 4] = { ROM_FRAME_MARK, 0, number,
	    (uint8_t)(4 * count) };
	const int64_t ends = now_ms(NULL) + 5000;
	uint8_t raw[16], byte;
	size_t length = 9;
	bool escaped = false;

	for (size_t i = 0; i < 4 * count; i++)
		frame[length++] = (uint8_t)(words[i / 4] >> 8 * (i % 4));
	frame[length++] = ROM_FRAME_MARK;
	REQUIRE(write_port(NULL, rig.port, frame, length));
	length = 0;
	while (now_ms(NULL) < ends) {
		if (read_port(NULL, rig.port, &byte, 1, 100) != 1)
			continue;
		if (byte == ROM_FRAME_MARK) {
			if (length == 12 && raw[1] == number && raw[8] == 0)
				return (raw[4] | (uint32_t)raw[5] << 8 |
				    (uint32_t)raw[6] << 16 | (uint32_t)raw[7] << 24);
			length = 0;
		} else if (byte == ROM_FRAME_ESCAPE) {
			escaped = true;
		} else if (length < sizeof(raw)) {
			raw[length++] = !escaped ? byte :
			    byte == ROM_FRAME_FOR_MARK ? ROM_FRAME_MARK :
			    ROM_FRAME_ESCAPE;
			escaped = false;
		}
	}
	fail("the loader gives no word");
}

static void
say_to_loader(const rom_command_t *command)
{
	const int64_t ends = now_ms(NULL) + 5000;
	rom_reader_t reader;
	rom_answer_t answer;
	uint8_t byte;

	rom_reader_begin(&reader);
	REQUIRE(write_port(NULL, rig.port, command->bytes, command->count));
	while (now_ms(NULL) < ends)
		if (read_port(NULL, rig.port, &byte, 1, 100) == 1 &&
		    rom_reader_take(&reader, byte, &answer) &&
		    answer.command == command->number) {
			REQUIRE(!answer.failed);
			return;
		}
	fail("the loader does not answer");
}

static void
operate(const rom_operation_t *operation)
{
	rom_command_t command;

	for (unsigned i = 0; rom_command_register(&command, operation, i); i++)
		say_to_loader(&command);
}

/*
 * The ROM takes the three operations, and a write with a mask leaves the bits outside
 * it, which is shown on a word of RAM: the emulator's model keeps nothing of what is
 * written to the registers themselves.
 */
static void
registers(void)
{
	enum { READ = 0x0A, WRITE = 0x09 };
	const uint32_t word = 0x3FCA0000, top = UINT32_C(1) << 31;
	rom_command_t greeting;
	board_port_t ignored;

	lay_flash();
	rig.lost = false;
	rig.cut = CUT_NONE;
	(void)open_port(NULL, NULL, &ignored);
	start_emulator(true);
	(void)poll(NULL, 0, 2000);
	rom_command_greet(&greeting);
	say_to_loader(&greeting);
	operate(&rom_end_watchdog);
	operate(&rom_feed_watchdog);
	operate(&rom_clear_flag);
	(void)say_words(WRITE, (uint32_t[]){ word, 0x12345679, UINT32_MAX, 0 }, 4);
	REQUIRE(say_words(READ, &word, 1) == 0x12345679);
	(void)say_words(WRITE, (uint32_t[]){ word, top, top, 0 }, 4);
	REQUIRE(say_words(READ, &word, 1) == 0x92345679);
	(void)say_words(WRITE, (uint32_t[]){ word, 0, 1, 0 }, 4);
	REQUIRE(say_words(READ, &word, 1) == 0x92345678);
	close_port(NULL, rig.port);
}

/* ---- with a firmware ------------------------------------------------------------------ */

/* A start from flash as it lies in the file, and what is heard within ms, or false. */
static bool
hears_report(smlm_slot_reader_t *reader, int count, int ms)
{
	board_port_t ignored;
	int64_t ends;
	uint8_t byte;

	rig.lost = false;
	rig.cut = CUT_NONE;
	(void)open_port(NULL, NULL, &ignored);
	start_emulator(false);
	smlm_slot_reader_begin(reader);
	ends = now_ms(NULL) + ms;
	while (count > 0 && now_ms(NULL) < ends)
		if (read_port(NULL, rig.port, &byte, 1, 100) == 1 &&
		    smlm_slot_reader_take(reader, byte) == SMLM_SLOT_READING_WHOLE)
			count--;
	close_port(NULL, rig.port);
	return (count == 0);
}

/* Of the slot as flash now has it, the second report, which nobody asked for. */
static const smlm_slot_report_t *
report_of_flash(void)
{
	static smlm_slot_reader_t reader;

	write_flash();
	REQUIRE(hears_report(&reader, 2, REPORTS_MS));
	return (&reader.report);
}

/* The program is loaded over another and runs; and it is stopped. */
static void
runs(void)
{
	REQUIRE(command(false, program_bytes, NEVER, CUT_NONE) == BOARD_RUNS);
	REQUIRE(rig.outcome.holds == BOARD_HOLDS_NEW);
	REQUIRE(command(true, 0, NEVER, CUT_NONE) == BOARD_CLEARED);
	REQUIRE(report_of_flash()->slot == SMLM_SLOT_SLOT_STATE_NONE);
}

/*
 * A project's program is listened to until it ends, and each line that it says is
 * shown, whole or cut, from the first.
 */
static void
speaks(void)
{
	static project_class_t classes[] = { { .slots = 1,
	    .name_untrusted = "main" } };
	static const project_t project = { .classes = classes, .class_count = 1 };
	static char told[4096];

	rig.project = &project;
	rig.words = fmemopen(told, sizeof(told), "w");
	REQUIRE(rig.words != NULL);
	REQUIRE(command(false, program_bytes, NEVER, CUT_NONE) ==
	    BOARD_PROGRAM_ENDED);
	board_say(rig.words, &rig.outcome, "0.1");
	(void)fclose(rig.words);
	fputs(told, stdout);
	REQUIRE(strstr(told, "Running. It starts by itself whenever the board has "
	    "power.\nCtrl-C ends this command and leaves the program running.\n"
	    "main: count 0 \xc3\xa9\nmain: count 1 \xc3\xa9\n"
	    "main: count 2 \xc3\xa9\nmain: count 3 \xc3\xa9\n"
	    "main: 100 101 102 103 104 105 106 107 108 109 110 111 112 113 114 "
	    "115 116 117 118 119 120 121 122 123 124  [cut]\n"
	    "main: count 5 \xc3\xa9\n"
	    "The program came to its end. The board is ready.\n") != NULL);
}

/* The slot's states, and an image that changed behind its load. */
static void
states(void)
{
	const smlm_slot_report_t *report;

	lay_flash();
	memset(flash + HEADER_AT, SMLM_SLOT_ERASED_BYTE, UNIT);
	REQUIRE(report_of_flash()->slot == SMLM_SLOT_SLOT_STATE_NONE);
	flash[HEADER_AT + UNIT - 1] = 0;
	REQUIRE(report_of_flash()->slot == SMLM_SLOT_SLOT_STATE_FOREIGN);
	REQUIRE(command(false, program_bytes, NEVER, CUT_NONE) == BOARD_RUNS);
	flash[IMAGE_AT + program_bytes - 1] ^= 1;
	report = report_of_flash();
	REQUIRE(report->slot == SMLM_SLOT_SLOT_STATE_PRESENT &&
	    report->load == SMLM_SLOT_LINE_KIND_DAMAGED);
	lay_program(images[1], program_bytes);
	report = report_of_flash();
	REQUIRE(report->load == SMLM_SLOT_LINE_KIND_APP &&
	    report->app == SMLM_SLOT_APP_STATE_RUNNING);
}

/* The program asks for a device that this board has not. */
static void
refused(void)
{
	REQUIRE(command(false, program_bytes, NEVER, CUT_NONE) == BOARD_REFUSED);
	lay_program(images[1], program_bytes);
	REQUIRE(strcmp(report_of_flash()->rule.untrusted,
	    SMLM_SLOT_RULE_NO_SUCH_DEVICE) == 0);
}

/* The slot has a program, and the firmware does not read it. */
static void
unfit(void)
{
	REQUIRE(command(false, program_bytes, NEVER, CUT_NONE) == BOARD_UNFIT);
}

static void
failed_before(void)
{
	REQUIRE(command(false, program_bytes, NEVER, CUT_NONE) == BOARD_FAILED);
	lay_flash();
	memset(flash + HEADER_AT, SMLM_SLOT_ERASED_BYTE, UNIT);
	REQUIRE(report_of_flash()->failed);
}

/* The firmware halts before its first report, which leaves the rest to a watchdog. */
static void
silent(void)
{
	REQUIRE(command(false, program_bytes, NEVER, CUT_NONE) ==
	    BOARD_START_UNSEEN);
}

/* ---- an installation ------------------------------------------------------------------ */

/* What is installed: the firmware, and erased bytes behind it. */
static uint8_t	installed[FIRMWARE_FILE_BYTES];

/* Its blocks behind the first unit. */
static int
lay_installed(void)
{
	memset(installed, SMLM_SLOT_ERASED_BYTE, sizeof(installed));
	memcpy(installed, firmware, firmware_bytes);
	return ((int)rom_firmware_of(installed).blocks);
}

/* The installation on the flash as it lies, cut at the at-th command of that number. */
static board_end_t
install_cut(uint8_t number, int at, cut_t cut)
{
	const firmware_t given = { .bytes = installed,
	    .board = SMLM_SLOT_ESP32S3_BOARD_TDECK };

	write_flash();
	rig.lost = rig.flag = rig.interrupted = false;
	rig.commands = rig.numbered = rig.starts = 0;
	rig.cut_number = number;
	rig.cut_at = at;
	rig.cut = cut;
	board_install(&host, &given, "/dev/emulator", &rig.outcome);
	REQUIRE(rig.child == 0 && rig.port == -1);
	rig.cut_number = 0;
	read_back();
	REQUIRE(memcmp(flash + sizeof(installed), laid + sizeof(installed),
	    flash_bytes - sizeof(installed)) == 0);
	return (rig.outcome.end);
}

/* The whole of it, which the firmware's own report confirms. */
static void
install_whole(void)
{
	REQUIRE(install_cut(0, NEVER, CUT_NONE) == BOARD_INSTALLED);
	REQUIRE(memcmp(flash, installed, sizeof(installed)) == 0);
	REQUIRE(!rig.outcome.in_loader);
}

/* Over another software, with a program where the slot is, which then is gone. */
static void
install(void)
{
	(void)lay_installed();
	memset(flash, PATTERN, flash_bytes);
	lay_program(images[1], program_bytes);
	install_whole();
	REQUIRE(report_of_flash()->slot == SMLM_SLOT_SLOT_STATE_NONE);
}

static bool
is_first_unit_erased(void)
{
	for (size_t i = 0; i < UNIT; i++)
		if (flash[i] != SMLM_SLOT_ERASED_BYTE)
			return (false);
	return (true);
}

/*
 * The same command again and again, on what the one before left: the power cuts each at
 * a later kind of step, of a run of commands at the first, one in the middle and the
 * last, and nothing cuts the last.  Until the last write is begun the first unit stays
 * erased, from which the ROM starts nothing, as it is asked to once here.
 */
static void
install_power(void)
{
	/* The reading of the first unit's last page goes ahead of the first erase. */
	enum { SEEN = SMLM_SLOT_ESP32S3_WRITE_BYTES / ROM_ANSWER_BYTES };
	const int rest = lay_installed();
	const struct {
		uint8_t	number;
		int	at;
		bool	erased;		/* the first unit, then */
	} cuts[] = {
		{ FLASH_BEGIN, 0, false },
		{ FLASH_READ, SEEN, true },
		{ FLASH_READ, SEEN + ROM_FIRST_UNIT_PARTS - 1, true },
		{ FLASH_BEGIN, 1, true },
		{ FLASH_DATA, 0, true },
		{ FLASH_DATA, rest / 2, true },
		{ FLASH_DATA, rest - 1, true },
		{ FLASH_READ, SEEN + ROM_FIRST_UNIT_PARTS, true },
		{ FLASH_READ, SEEN + ROM_FIRMWARE_PARTS - 1, true },
		{ FLASH_BEGIN, 2, true },
		{ FLASH_DATA, rest, false },
		{ FLASH_DATA, rest + 1, false },
		{ FLASH_DATA, rest + 3, false },
		{ FLASH_READ, SEEN + ROM_FIRMWARE_PARTS, false },
		{ FLASH_READ, SEEN + 2 * ROM_FIRMWARE_PARTS - 1, false },
	};
	smlm_slot_reader_t reader;

	memset(flash, PATTERN, flash_bytes);
	for (size_t i = 0; i < sizeof(cuts) / sizeof(cuts[0]); i++) {
		REQUIRE(install_cut(cuts[i].number, cuts[i].at, CUT_POWER) !=
		    BOARD_INSTALLED);
		REQUIRE(rig.outcome.changed);
		REQUIRE(!cuts[i].erased || is_first_unit_erased());
		if (cuts[i].number == FLASH_BEGIN && cuts[i].at == 2) {
			write_flash();
			REQUIRE(!hears_report(&reader, 1, SILENCE_MS));
		}
	}
	install_whole();
}

/* A press of RESET amid the blocks behind the first unit, and amid the first unit's. */
static void
install_reset(void)
{
	const int rest = lay_installed();

	memset(flash, PATTERN, flash_bytes);
	REQUIRE(install_cut(FLASH_DATA, rest / 2, CUT_RESET) == BOARD_WRITE_FAILED);
	REQUIRE(is_first_unit_erased());
	REQUIRE(install_cut(FLASH_DATA, rest + 1, CUT_RESET) == BOARD_WRITE_FAILED);
	install_whole();
}

/*
 * A person's end of the command at its first steps, before it erases anything: the chip
 * starts a firmware that is whole, and stays in its loader where the first unit is erased
 * or was written in part.
 */
static void
install_ends_early(void)
{
	static const int steps[] = { 0, 1, 5, 9 };

	(void)lay_installed();
	for (size_t i = 0; i < sizeof(steps) / sizeof(steps[0]); i++)
		for (size_t end = 0; end <= UNIT; end += UNIT / 2) {
			memset(flash, PATTERN, flash_bytes);
			memcpy(flash, installed, sizeof(installed));
			memset(flash + end, SMLM_SLOT_ERASED_BYTE, UNIT - end);
			REQUIRE(install_cut(0, steps[i], CUT_INTERRUPT) ==
			    BOARD_INTERRUPTED);
			REQUIRE(!rig.outcome.changed);
			REQUIRE(rig.starts == (end == UNIT));
		}
}

/* The sum over what the ROM copies to RAM, by the boot image's own segments. */
static bool
is_sum_right(void)
{
	enum { SEGMENTS_AT = 24, SEED = 0xEF };
	uint8_t sum = SEED;
	uint32_t length;
	size_t at = SEGMENTS_AT;

	for (unsigned i = 0; i < flash[1]; i++) {
		memcpy(&length, flash + at + 4, sizeof(length));
		at += 8;
		if (length > FIRMWARE_FILE_BYTES - at - 16)
			return (false);
		for (uint32_t j = 0; j < length; j++)
			sum ^= flash[at++];
	}
	return (flash[at | 15] == sum);
}

/*
 * A first unit whose last write was cut behind each of its blocks: the ROM starts it
 * only where its own sum comes out right, as it does of the whole unit.
 */
static void
first_unit_in_part(void)
{
	smlm_slot_reader_t reader;
	bool starts, right;

	(void)lay_installed();
	memset(flash, PATTERN, flash_bytes);
	for (size_t end = 0; end <= UNIT; end += ROM_BLOCK_BYTES) {
		memcpy(flash, installed, sizeof(installed));
		memset(flash + end, SMLM_SLOT_ERASED_BYTE, UNIT - end);
		right = end > 0 && is_sum_right();
		write_flash();
		starts = hears_report(&reader, 1, SILENCE_MS);
		printf("%zu bytes of the first unit: the sum is %s, %s\n", end,
		    right ? "right" : "wrong", starts ? "starts" : "does not start");
		(void)fflush(stdout);
		REQUIRE(starts == right);
	}
}

/* The ROM starts nothing from flash whose first unit is erased, and else at once. */
static void
unstarted(void)
{
	smlm_slot_reader_t reader;

	lay_flash();
	REQUIRE(hears_report(&reader, 1, SILENCE_MS));
	memset(flash, SMLM_SLOT_ERASED_BYTE, UNIT);
	write_flash();
	REQUIRE(!hears_report(&reader, 1, SILENCE_MS));
}

static void	cut_power(void)		{ cuts(false, CUT_POWER); }
static void	cut_worked(void)	{ cuts(false, CUT_WORKED); }
static void	cut_reset(void)		{ cuts(false, CUT_RESET); }
static void	stop_power(void)	{ cuts(true, CUT_POWER); }
static void	stop_reset(void)	{ cuts(true, CUT_RESET); }

static const struct {
	const char	*name;
	void		(*run)(void);
} cases[] = {
	{ "load", load },
	{ "longest", longest },
	{ "registers", registers },
	{ "cut_power", cut_power },
	{ "cut_worked", cut_worked },
	{ "cut_reset", cut_reset },
	{ "stop_power", stop_power },
	{ "stop_reset", stop_reset },
	{ "runs", runs },
	{ "states", states },
	{ "speaks", speaks },
	{ "refused", refused },
	{ "unfit", unfit },
	{ "failed", failed_before },
	{ "silent", silent },
	{ "unstarted", unstarted },
	{ "install", install },
	{ "install_power", install_power },
	{ "install_reset", install_reset },
	{ "install_ends_early", install_ends_early },
	{ "first_unit_in_part", first_unit_in_part },
};

/* The bytes of a file, which has room at most. */
static size_t
read_file(const char *path, uint8_t *bytes, size_t room)
{
	FILE *const file = fopen(path, "rb");
	size_t count;

	REQUIRE(file != NULL);
	count = fread(bytes, 1, room, file);
	REQUIRE(count > 0 && fgetc(file) == EOF);
	(void)fclose(file);
	return (count);
}

int
main(int argc, char **argv)
{
	if (argc < 6 || argc > ARGUMENTS)
		return (2);
	(void)signal(SIGPIPE, SIG_IGN);
	rig.path = argv[1];
	rig.emulator = argv + 5;
	for (size_t i = 0; i < sizeof(images[0]); i++) {
		images[0][i] = (uint8_t)(i * 7 + (i >> 8));
		images[1][i] = (uint8_t)(i * 13 + (i >> 8) + 5);
	}
	if (strcmp(argv[3], "-") != 0) {
		firmware_bytes = read_file(argv[3], firmware, sizeof(firmware));
		program_bytes = read_file(argv[4], images[1], sizeof(images[1]));
		flash_bytes = (size_t)MEGABYTE << (firmware[3] >> 4);
		REQUIRE(flash_bytes >= SLOT_END && flash_bytes <= MOST_FLASH);
	}
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
		if (strcmp(cases[i].name, argv[2]) == 0) {
			cases[i].run();
			return (0);
		}
	return (2);
}
