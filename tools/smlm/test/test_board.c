/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What smlm does to a board (board.h), over a computer that is a model: its
 * list of devices, its clock, a stand-in for picotool that obeys the argument
 * lists on a flash of its own and can fail, hang or be cut at any step, and a
 * stand-in for the ready-made firmware, which decides at each start what the
 * slot holds and writes its report to the console.  No board and no picotool
 * is touched.
 */

#define	_XOPEN_SOURCE	700
#ifdef __APPLE__
#define	_DARWIN_C_SOURCE	/* mkdtemp */
#endif

#include <sys/stat.h>
#include <sys/wait.h>

#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "board.h"
#include "board_lock.h"
#include "file_sink.h"
#include "heap_image.h"
#include "line_checks.h"
#include "picotool.h"
#include "sha256.h"
#include "slot_header.h"
#include "unit.h"

enum {
	ERASE_BYTES = SMLM_SLOT_RP2040_ERASE_BYTES,
	SLOT_BYTES = ERASE_BYTES + SMLM_SLOT_RP2040_CAPACITY,
	/* The commands of a load that change the board: erase, write, write. */
	LOAD_CHANGES = 3,
	RESTART_TAKES_MS = 700,
	OTHERS = USB_DEVICES_KEPT + 1,
};

/* What follows a fault of an image without lines. */
#define	NO_LINES	"The image was built without the lines of its source. "	\
	"smlmc build --debug keeps them.\n"
#define	IDENTITY	"smlmicro 00000002 0.1 KB2040\n"
#define	DIGEST_TEXT	(2 * SMLM_SHA256_BYTES + 1)

/* What happens to the changing command whose turn it is. */
typedef enum fault {
	FAULT_NONE,
	FAULT_BEFORE,		/* it fails and has done nothing */
	FAULT_INSIDE,		/* its range holds any bytes: it fails */
	FAULT_AFTER,		/* it did its work and fails */
	FAULT_HANG,		/* it does nothing and passes its deadline */
} fault_t;

/* The modeled computer, board and flash. */
typedef struct model {
	char		 directory[64];
	int64_t		 now;

	/* The bus: the board's own device, and others, which are listed first. */
	usb_device_t	 device;
	usb_device_t	 other[OTHERS];
	const char	*other_says[OTHERS];	/* its console; NULL: none */
	size_t		 others;
	bool		 flickers;	/* they go and come with each listing */
	int		 listings;
	int		 joined_at;	/* another comes after so many changes */
	int64_t		 moves_at;	/* a restart from then on is elsewhere */
	bool		 swapped;	/* the loader read is not the one there */
	int64_t		 listed_from;	/* off the bus until then */
	uint16_t	 next_product;
	bool		 unsettled;

	/* The board. */
	uint8_t		 identity[SMLM_SLOT_LINE_BYTES];
	uint8_t		 slot[SLOT_BYTES];
	bool		 keeps_running;	/* the request for the loader is lost */
	bool		 hangs_obeyed;	/* it is obeyed, and picotool hangs */
	bool		 never_starts;	/* it comes back in its loader */

	/* picotool. */
	const char	*version;	/* NULL: there is no picotool */
	bool		 unreadable;
	fault_t		 fault;
	int		 fault_at;	/* the changing command, from 0 */
	int		 changes;	/* the changing commands so far */
	int		 commands;
	bool		 strayed;	/* a change outside the slot */
	bool		 touched;	/* a command to another device */

	/* The person: --board, or the answer when asked, and what was asked. */
	const char	*which;
	int		 answer;
	int		 questions;
	int64_t		 thinks_ms;	/* with the board off the bus for a while */
	bool		 replaced;	/* another is there after the last look */
	bool		 interrupts;	/* in place of an answer */
	char		 question[1024];
	int64_t		 interrupt_at;	/* 0: never */

	/*
	 * The locks, in files of the case's own: the command's, and those of another
	 * command, which has rival_has before this one begins.
	 */
	board_locks_t	 locks;
	board_locks_t	 rival;
	const char	*rival_has;
	bool		 linked;	/* the board's lock is a link */
	bool		 unguarded;	/* another could have had the board */
	bool		 hoards;	/* another could not have had the others */

	/* The console: NULL for what the firmware says itself. */
	const char	*says;
	const char	*first_says;	/* at the first opening alone */
	int		 openings;
	int		 other_openings;
	char		 text[1024];
	size_t		 said;
	bool		 was_found;
	bool		 no_console;

	/* While a project's program runs: NULL for a program of no project. */
	const project_t	*project;
	const char	*later;		/* a report after the first */
	int64_t		 gone_at;	/* the board leaves the bus; 0: never */
	bool		 falls_back;	/* and comes back in its loader */
	bool		 is_reset;	/* and comes back running */
	int64_t		 unread_at;	/* nobody reads on; 0: never */
	char		 heard[1024];	/* the words of fares() */
	fault_image_t	 faults;	/* what the image says of its heaps */
} model_t;

static model_t	model;

/* The words of the last outcome. */
static char	words[2048];

static uint8_t	image[3 * ERASE_BYTES + 77];
static uint8_t	earlier[2 * ERASE_BYTES];

/*
 * A file for words, in memory: a test opens hundreds of them, and in a
 * directory for temporary files each would wait for all that others do there.
 */
static FILE *
words_open(void)
{
	return (fmemopen(NULL, sizeof(words), "w+"));
}

/* ---- the stand-in for the firmware --------------------------------------- */

/* The program that the board starts, which its firmware decides as it does. */
typedef enum starts {
	STARTS_NONE,
	STARTS_WHOLE,
	STARTS_DAMAGED,
	STARTS_FOREIGN,
} starts_t;

static starts_t
start_decision(char digest[static DIGEST_TEXT])
{
	uint8_t found[SMLM_SHA256_BYTES];
	smlm_slot_program_t program;

	digest[0] = '\0';
	switch (smlm_slot_read_header(model.slot, ERASE_BYTES,
	    SMLM_SLOT_RP2040_CAPACITY, &program)) {
	case SMLM_SLOT_SLOT_STATE_NONE:
		return (STARTS_NONE);
	case SMLM_SLOT_SLOT_STATE_FOREIGN:
		return (STARTS_FOREIGN);
	case SMLM_SLOT_SLOT_STATE_PRESENT:
		break;
	}
	for (int i = 0; i < SMLM_SHA256_BYTES; i++)
		snprintf(digest + 2 * i, 3, "%02x", program.digest[i]);
	smlm_sha256(model.slot + ERASE_BYTES, program.length, found);
	return (memcmp(found, program.digest, sizeof(found)) == 0 ?
	    STARTS_WHOLE : STARTS_DAMAGED);
}

/*
 * Puts the words on the console, the slot's digest for each @, behind the newline that
 * ends what it had of another line.
 */
static void
send(const char *says, const char *digest)
{
	model.said = 0;
	(void)snprintf(model.text, sizeof(model.text), "\n");
	for (size_t used = 1; *says != '\0'; says++) {
		used += (size_t)snprintf(model.text + used,
		    sizeof(model.text) - used, *says == '@' ? "%s" : "%.1s",
		    *says == '@' ? digest : says);
	}
}

/* The report of the firmware, or the case's words with the slot's digest. */
static void
write_report(void)
{
	char digest[DIGEST_TEXT];
	const starts_t starts = start_decision(digest);
	const char *says = model.says;

	if (model.openings == 1 && model.first_says != NULL)
		says = model.first_says;
	if (says == NULL)
		says = starts == STARTS_NONE ? "\n" IDENTITY "none\nend\n" :
		    starts == STARTS_FOREIGN ? "\n" IDENTITY "foreign\nend\n" :
		    starts == STARTS_DAMAGED ?
		    "\n" IDENTITY "present @\ndamaged\nend\n" :
		    "\n" IDENTITY "present @\napp running 00000000\nend\n";
	send(says, digest);
}

/* ---- another command ------------------------------------------------------- */

/* Whether another command could have the board at the place now. */
static bool
is_free(const char *place)
{
	board_locks_t probe = { .count = 0 };
	const bool taken = board_locks_take(&probe, model.directory, place) == 0;

	board_locks_keep(&probe, NULL);
	return (taken);
}

/* At a use of the command's board: that one is held, and no other for long. */
static void
look_at_locks(void)
{
	model.unguarded = model.unguarded || is_free(model.device.place);
	for (size_t i = 0; i < model.others && model.commands > 0; i++)
		if (model.rival_has == NULL ||
		    strcmp(model.rival_has, model.other[i].place) != 0)
			model.hoards = model.hoards ||
			    !is_free(model.other[i].place);
}

static int
hold(void *context, const char *place)
{
	(void)context;
	return (board_locks_take(&model.locks, model.directory, place));
}

static void
keep(void *context, const char *place)
{
	(void)context;
	board_locks_keep(&model.locks, place);
}

/* Lays what stands in the directory of the locks before the command. */
static void
lay_locks(void)
{
	char path[128];

	if (model.rival_has != NULL && board_locks_take(&model.rival,
	    model.directory, model.rival_has) != 0)
		abort();
	if (!model.linked)
		return;
	snprintf(path, sizeof(path), "%s/" BOARD_LOCK_DIRECTORY, model.directory);
	if (mkdir(path, 0700) == -1)
		abort();
	snprintf(path, sizeof(path), "%s/" BOARD_LOCK_DIRECTORY "/board-2-1",
	    model.directory);
	if (symlink("../image.bin", path) == -1)
		abort();
}

/* Removes the directory of the locks with its files. */
static void
clear_locks(void)
{
	const struct dirent *entry;
	char path[128];
	DIR *d;

	board_locks_keep(&model.locks, NULL);
	board_locks_keep(&model.rival, NULL);
	snprintf(path, sizeof(path), "%s/" BOARD_LOCK_DIRECTORY, model.directory);
	d = opendir(path);
	if (d == NULL)
		return;
	while ((entry = readdir(d)) != NULL)
		(void)unlinkat(dirfd(d), entry->d_name, 0);
	(void)closedir(d);
	(void)rmdir(path);
}

/* ---- the stand-in for picotool ------------------------------------------- */

static void
restart_into(uint16_t product)
{
	model.next_product = product;
	model.listed_from = model.now + RESTART_TAKES_MS;
	model.device.attachment++;
	model.device.address++;
	if (model.now >= model.moves_at)
		snprintf(model.device.place, USB_PLACE, "2-9");
}

/* The argument after the option, or NULL. */
static const char *
after(char *const argv[], const char *option)
{
	for (; *argv != NULL; argv++)
		if (strcmp(*argv, option) == 0)
			return (argv[1]);
	return (NULL);
}

/*
 * Whether the command is for the board that is there.  picotool refuses a
 * command whose device does not come after everything else but -f.
 */
static bool
names_the_board(char *const argv[])
{
	const char *bus = after(argv, "--bus");
	const char *address = after(argv, "--address");
	size_t count = 0;

	while (argv[count] != NULL)
		count++;
	if (strcmp(argv[count - 1], "-f") == 0)
		count--;
	if (count < 6 || strcmp(argv[count - 4], "--bus") != 0)
		return (false);
	for (size_t i = 0; i < model.others && bus != NULL && address != NULL;
	    i++)
		if (atoi(bus) == model.other[i].bus &&
		    atoi(address) == model.other[i].address)
			model.touched = true;
	return (bus != NULL && address != NULL &&
	    atoi(bus) == model.device.bus &&
	    atoi(address) == model.device.address &&
	    model.now >= model.listed_from);
}

/*
 * One change of the range of flash from from to to, where bytes, or erased
 * flash with NULL, is to stand; the case's fault takes its turn here.
 */
static tool_end_t
change(uint32_t from, uint32_t to, const uint8_t *bytes, size_t count)
{
	const fault_t fault = model.changes++ == model.fault_at ?
	    model.fault : FAULT_NONE;
	uint8_t *at;

	if (from < SMLM_SLOT_RP2040_HEADER_ADDRESS || from >= to ||
	    to > SMLM_SLOT_RP2040_HEADER_ADDRESS + SLOT_BYTES) {
		model.strayed = true;
		return (TOOL_DONE);
	}
	if (fault == FAULT_BEFORE)
		return (TOOL_FAILED);
	if (fault == FAULT_HANG)
		return (TOOL_STOPPED);
	at = model.slot + (from - SMLM_SLOT_RP2040_HEADER_ADDRESS);
	memset(at, SMLM_SLOT_ERASED_BYTE, to - from);
	if (bytes != NULL)
		memcpy(at, bytes, count);
	if (fault == FAULT_INSIDE)
		for (uint32_t i = 0; i < to - from; i += 7)
			at[i] ^= (uint8_t)(i / 7 + 1);
	return (fault == FAULT_NONE ? TOOL_DONE : TOOL_FAILED);
}

static tool_end_t
load(char *const argv[])
{
	static uint8_t bytes[SLOT_BYTES + 1];
	const char *to = after(argv, "-o");
	uint32_t from, end;
	size_t count;
	FILE *f;

	/* load ... -v FILE -t bin -o ADDRESS */
	f = fopen(after(argv, "-v"), "rb");
	if (f == NULL || to == NULL)
		return (TOOL_FAILED);
	count = fread(bytes, 1, sizeof(bytes), f);
	fclose(f);
	from = (uint32_t)strtoul(to, NULL, 0);
	end = from + (uint32_t)count + ERASE_BYTES - 1;
	return (change(from, end - end % ERASE_BYTES, bytes, count));
}

static tool_end_t
erase(char *const argv[])
{
	char *const *at = argv;

	while (*at != NULL && strcmp(*at, "-r") != 0)
		at++;
	if (*at == NULL) {
		/* Without a range picotool erases the whole flash. */
		model.strayed = true;
		return (TOOL_DONE);
	}
	return (change((uint32_t)strtoul(at[1], NULL, 0),
	    (uint32_t)strtoul(at[2], NULL, 0), NULL, 0));
}

static tool_end_t
save(char *const argv[])
{
	FILE *f;

	if (model.unreadable)
		return (TOOL_FAILED);
	/* save -r FROM TO FILE */
	f = fopen(argv[5], "wb");
	if (f == NULL)
		return (TOOL_FAILED);
	fwrite(model.identity, 1, sizeof(model.identity), f);
	return (fclose(f) == 0 ? TOOL_DONE : TOOL_FAILED);
}

static tool_end_t
restart(char *const argv[])
{
	const board_chip_t *const chip = board_chip_of(model.device.product);
	const bool loader = model.device.product == chip->loader;

	if (after(argv, "-u") == NULL) {
		if (!loader)
			return (TOOL_FAILED);
		restart_into(model.never_starts ? chip->loader :
		    chip->running);
		return (TOOL_DONE);
	}
	if (loader || model.keeps_running)
		return (TOOL_FAILED);
	restart_into(chip->loader);
	return (model.hangs_obeyed ? TOOL_STOPPED : TOOL_DONE);
}

static tool_end_t
answer(tool_output_t *out, tool_end_t end, const char *text)
{
	out->length = strlen(text);
	memcpy(out->untrusted, text, out->length);
	return (end);
}

static bool
interrupted(void *context)
{
	(void)context;
	return (model.interrupt_at != 0 && model.now >= model.interrupt_at);
}

static tool_end_t
stand_in(void *context, char *const argv[], unsigned seconds,
    tool_output_t *out)
{
	const char *const name = argv[1];
	tool_end_t end = TOOL_FAILED;

	(void)context;
	if (interrupted(NULL))
		model.strayed = true;	/* begun after the interrupt */
	if (model.version == NULL)
		return (answer(out, TOOL_MISSING, ""));
	if (strcmp(name, "version") == 0)
		return (answer(out, TOOL_DONE, model.version));
	model.commands++;
	if (!names_the_board(argv))
		return (answer(out, TOOL_FAILED, "No accessible device\n"));
	look_at_locks();
	model.now += 200;
	if (strcmp(name, "reboot") == 0)
		end = restart(argv);
	else if (strcmp(name, "save") == 0)
		end = save(argv);
	else if (strcmp(name, "erase") == 0)
		end = erase(argv);
	else if (strcmp(name, "load") == 0)
		end = load(argv);
	if (end == TOOL_STOPPED)
		model.now += (int64_t)seconds * 1000;
	return (answer(out, end, end == TOOL_FAILED ?
	    "Writing: 40%\r\nERROR: \x1b[31mno\n\n" : "OK\n"));
}

/* ---- the computer --------------------------------------------------------- */

/* Another device of the vendor's, at a place of its own. */
static void
add_other(uint16_t product, const char *console)
{
	const size_t i = model.others++;

	model.other[i] = (usb_device_t){ .attachment = 1000 + i,
	    .product = product, .bus = 9, .address = (uint8_t)(40 + i) };
	snprintf(model.other[i].place, USB_PLACE, "9-%zu", i + 1);
	model.other_says[i] = console;
}

static bool
list(void *context, usb_devices_t *out)
{
	(void)context;
	*out = (usb_devices_t){ .count = 0 };
	model.listings++;
	if (model.changes >= model.joined_at && model.was_found &&
	    model.others == 0)
		add_other(USB_PRODUCT_LOADER, NULL);
	for (size_t i = 0; i < model.others; i++)
		if (!model.flickers || model.listings % 3 != 0)
			usb_devices_add(out, model.other[i]);
	if (model.listed_from != INT64_MAX && model.now >= model.listed_from) {
		model.device.product = model.next_product;
		usb_devices_add(out, model.device);
		if (model.swapped && model.was_found)
			out->items[out->count - 1].attachment = 99;
	}
	return (!model.unsettled);
}

/* No serial port is attached to this computer. */
static bool
list_ports(void *context, serial_ports_t *out)
{
	(void)context;
	out->count = 0;
	return (true);
}

static bool
open_console(void *context, const usb_device_t *device, board_port_t *out)
{
	(void)context;
	*out = (board_port_t){ .error = 0 };
	for (size_t i = 0; i < model.others; i++)
		if (model.other[i].attachment == device->attachment) {
			model.other_openings++;
			model.unguarded = model.unguarded ||
			    is_free(device->place);
			send(model.other_says[i], "");
			return (true);
		}
	if (model.no_console) {
		out->error = EACCES;
		snprintf(out->group_untrusted, sizeof(out->group_untrusted),
		    "dialout");
		return (false);
	}
	model.openings++;
	look_at_locks();
	write_report();
	return (true);
}

static bool
console_path(void *context, const usb_device_t *device,
    char path[static USB_CONSOLE_PATH])
{
	(void)context;
	snprintf(path, USB_CONSOLE_PATH, "/dev/cu.usbmodem%s", device->place);
	for (size_t i = 0; i < model.others; i++)
		if (model.other[i].attachment == device->attachment)
			return (model.other_says[i] != NULL);
	return (device->product != USB_PRODUCT_LOADER &&
	    device->product != USB_PRODUCT_RP2350_LOADER);
}

/* A person at a terminal who gives the case's answer. */
static int
choose(void *context, const board_outcome_t *outcome, board_watch_t *watch,
    void *watched)
{
	FILE *const f = words_open();

	(void)context;
	model.questions++;
	if (f != NULL) {
		board_say_boards(f, outcome, true, false);
		rewind(f);
		(void)fread(model.question, 1, sizeof(model.question) - 1, f);
		fclose(f);
	}
	if (model.thinks_ms != 0) {
		/* A system may give the address and the number again. */
		model.listed_from = model.now + model.thinks_ms;
		for (int64_t ends = model.now + 2 * model.thinks_ms;
		    model.now < ends; model.now += 100)
			if (!watch(watched))
				return (BOARD_LEFT_MEANWHILE);
	}
	if (model.replaced)
		model.device.attachment++;
	if (model.interrupts)
		model.interrupt_at = model.now;
	return (model.answer);
}

/* At most seven bytes at once, so lines arrive in parts. */
static int
read_console(void *context, uint8_t *bytes, size_t room, int wait_ms)
{
	size_t count = strlen(model.text + model.said);

	(void)context;
	if (model.gone_at != 0 && model.now >= model.gone_at) {
		restart_into(model.falls_back ? USB_PRODUCT_LOADER :
		    USB_PRODUCT_RUNNING);
		if (!model.falls_back && !model.is_reset)
			model.listed_from = INT64_MAX;
		model.gone_at = 0;
		return (BOARD_CONSOLE_LOST);
	}
	if (count == 0) {
		model.now += wait_ms;
		if (model.later != NULL) {
			char digest[DIGEST_TEXT];

			(void)start_decision(digest);
			send(model.later, digest);
			model.later = NULL;
		}
		return (0);
	}
	count = count < 7 ? count : 7;
	count = count < room ? count : room;
	memcpy(bytes, model.text + model.said, count);
	model.said += count;
	return ((int)count);
}

static void
close_console(void *context)
{
	(void)context;
}

static int64_t
now_ms(void *context)
{
	(void)context;
	return (model.now);
}

static void
sleep_ms(void *context, int ms)
{
	(void)context;
	model.now += ms;
}

static void
found(void *context, const smlm_slot_identity_t *identity, bool failed)
{
	(void)context;
	(void)identity;
	(void)failed;
	model.was_found = true;
}

static bool
is_read(void *context)
{
	(void)context;
	return (model.unread_at == 0 || model.now < model.unread_at);
}

/* Adds what the words of f say to what the person was told, and closes it. */
static void
hear_words(FILE *f)
{
	const size_t used = strlen(model.heard);

	rewind(f);
	(void)fread(model.heard + used, 1, sizeof(model.heard) - used - 1, f);
	fclose(f);
}

static void
leaves(void *context, const board_outcome_t *outcome)
{
	FILE *const f = words_open();

	(void)context;
	if (f == NULL)
		return;
	board_say_held(f, outcome);
	hear_words(f);
}

static void
runs(void *context, const board_program_t *program)
{
	FILE *const f = words_open();

	(void)context;
	if (f == NULL)
		return;
	board_say_running(f, program);
	hear_words(f);
}

static void
says_text(void *context, const board_program_t *program,
    const smlm_slot_said_t *said, text_news_t news)
{
	FILE *const f = words_open();

	(void)context;
	if (f == NULL)
		return;
	board_say_said(f, program, said, news);
	hear_words(f);
}

static void
fares(void *context, const board_program_t *program,
    const smlm_slot_report_t *was, const smlm_slot_report_t *report)
{
	FILE *const f = words_open();

	(void)context;
	if (f == NULL)
		return;
	board_say_changes(file_sink(f), &program->faults, program->project,
	    was, report);
	hear_words(f);
}

/* No board of the model has a radio, and no program here asks for one. */
static void
radio(void *context, const board_program_t *program,
    const smlm_slot_radio_t *heard, bool ended)
{
	(void)context;
	(void)program;
	(void)heard;
	(void)ended;
	abort();
}

static void
ended(void *context, const board_outcome_t *outcome)
{
	(void)context;
	(void)outcome;
}

/* ---- the cases' own steps -------------------------------------------------- */

/* Puts a program in the slot, with the header that the writer makes of it. */
static void
fill_slot(const uint8_t *bytes, size_t size)
{
	smlm_slot_header_fields_t header = { .magic = SMLM_SLOT_MAGIC,
	    .format = SMLM_SLOT_FORMAT, .length = (uint32_t)size };

	memset(model.slot, SMLM_SLOT_ERASED_BYTE, sizeof(model.slot));
	smlm_sha256(bytes, size, header.digest);
	smlm_slot_put_header(model.slot, &header);
	memcpy(model.slot + ERASE_BYTES, bytes, size);
}

/* A KB2040 that runs SML/M with an earlier program in its slot. */
static void
begin(void)
{
	for (size_t i = 0; i < sizeof(image); i++)
		image[i] = (uint8_t)(i * 31 + i / 256);
	for (size_t i = 0; i < sizeof(earlier); i++)
		earlier[i] = (uint8_t)(i * 17 + 5);
	model = (model_t){
		.now = 1000,
		.device = { .attachment = 7, .bus = 2, .address = 5,
		    .product = USB_PRODUCT_RUNNING, .place = "2-1" },
		.next_product = USB_PRODUCT_RUNNING,
		.version = "picotool v2.3.1 (Darwin, Release)\n",
		.fault_at = -1,
		.joined_at = INT_MAX,
		.moves_at = INT64_MAX,
		.answer = BOARD_NOBODY_ASKED,
	};
	memset(model.identity, SMLM_SLOT_ERASED_BYTE, sizeof(model.identity));
	memcpy(model.identity, IDENTITY, strlen(IDENTITY));
	fill_slot(earlier, sizeof(earlier));
}

/* One command over the model; its words are then in words. */
static board_end_t
command(const uint8_t *bytes, size_t size)
{
	static const char *const files[] = { "identity.bin", "image.bin",
	    "header.bin" };
	const board_host_t host = {
		.directory = model.directory,
		.list = list,
		.tool = stand_in,
		.console_path = console_path,
		.open_console = open_console,
		.read_console = read_console,
		.close_console = close_console,
		.hold = hold,
		.keep = keep,
		.leaves = leaves,
		.ports = list_ports,
		.now_ms = now_ms,
		.sleep_ms = sleep_ms,
		.interrupted = interrupted,
		.is_read = is_read,
		.choose = choose,
		.found = found,
		.runs = runs,
		.says = says_text,
		.fares = fares,
		.radio = radio,
		.ended = ended,
	};
	const board_program_t program = { .image = bytes, .size = size,
	    .project = model.project, .faults = model.faults };
	board_outcome_t outcome;
	char path[128];
	FILE *f;

	snprintf(model.directory, sizeof(model.directory),
	    "/tmp/smlm-board.XXXXXX");
	if (mkdtemp(model.directory) == NULL)
		return (BOARD_NO_FILE);
	lay_locks();
	board_write_slot(&host, bytes != NULL ? &program : NULL, model.which,
	    &outcome);
	for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
		snprintf(path, sizeof(path), "%s/%s", model.directory,
		    files[i]);
		(void)unlink(path);
	}
	clear_locks();
	(void)rmdir(model.directory);

	memset(words, 0, sizeof(words));
	f = words_open();
	if (f != NULL) {
		board_say(f, &outcome, "0.2");
		rewind(f);
		(void)fread(words, 1, sizeof(words) - 1, f);
		fclose(f);
	}
	return (outcome.end);
}

static board_end_t
load_image(void)
{
	return (command(image, sizeof(image)));
}

static board_end_t
stop(void)
{
	return (command(NULL, 0));
}

static bool
says(const char *text)
{
	if (strcmp(words, text) == 0)
		return (true);
	fprintf(stderr, "said: %s", words);
	return (false);
}

static bool
slot_untouched(void)
{
	return (model.changes == 0 && !model.strayed &&
	    memcmp(model.slot + ERASE_BYTES, earlier, sizeof(earlier)) == 0);
}

/* ---- the cases -------------------------------------------------------------- */

static void
test_load(smlm_unit_t *unit)
{
	char digest[DIGEST_TEXT];

	begin();
	SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
	SMLM_CHECK(unit, says("Running. It starts by itself whenever the board "
	    "has power.\n"));
	SMLM_CHECK(unit, model.was_found && !model.strayed && !model.unguarded);
	SMLM_CHECK_EQ(unit, model.changes, LOAD_CHANGES);
	SMLM_CHECK_EQ(unit, start_decision(digest), STARTS_WHOLE);
	SMLM_CHECK(unit, memcmp(model.slot + ERASE_BYTES, image,
	    sizeof(image)) == 0);
}

/* A board already in its loader is loaded alike, and a full slot as well. */
static void
test_load_from_loader(smlm_unit_t *unit)
{
	static uint8_t largest[BOARD_IMAGE_BYTES];

	begin();
	model.device.product = model.next_product = USB_PRODUCT_LOADER;
	SMLM_CHECK_EQ(unit, command(largest, sizeof(largest)), BOARD_RUNS);
	SMLM_CHECK(unit, !model.strayed);
}

/* An RP2350 under its own two products, running and in its loader. */
static void
test_rp2350(smlm_unit_t *unit)
{
	begin();
	model.device.product = model.next_product = USB_PRODUCT_RP2350_RUNNING;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
	SMLM_CHECK_EQ(unit, model.changes, LOAD_CHANGES);
	SMLM_CHECK(unit, model.was_found && !model.strayed);
	SMLM_CHECK(unit, memcmp(model.slot + ERASE_BYTES, image,
	    sizeof(image)) == 0);

	begin();
	model.device.product = model.next_product = USB_PRODUCT_RP2350_LOADER;
	SMLM_CHECK_EQ(unit, stop(), BOARD_CLEARED);
	SMLM_CHECK_EQ(unit, model.next_product, USB_PRODUCT_RP2350_RUNNING);

	/* It is told from another chip in its loader by its name. */
	begin();
	model.device.product = model.next_product = USB_PRODUCT_RP2350_LOADER;
	add_other(USB_PRODUCT_LOADER, NULL);
	model.which = "rp2350";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
	SMLM_CHECK(unit, !model.touched);

	/* One whose firmware falls back is seen in its loader. */
	begin();
	model.device.product = model.next_product = USB_PRODUCT_RP2350_RUNNING;
	model.never_starts = true;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_BACK_IN_LOADER);

	/* An RP2040's file that was dropped on the drive left nothing there. */
	begin();
	memset(model.identity, SMLM_SLOT_ERASED_BYTE, sizeof(model.identity));
	model.device.product = model.next_product = USB_PRODUCT_RP2350_LOADER;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_EMPTY_LOADER);
	SMLM_CHECK(unit, says("The board is in its loader and holds no "
	    "SML/M. Drag the file for your board, such as "
	    "smlmicro-0.2-pico2.uf2, onto its drive, RP2350. A file for a "
	    "board of another chip than the RP2350 does nothing there.\n"));
	SMLM_CHECK(unit, slot_untouched());

	/* Its SML/M is of another format: the file named is one of its chip. */
	begin();
	memcpy(model.identity, "smlmicro 00000003", 17);
	model.device.product = model.next_product = USB_PRODUCT_RP2350_RUNNING;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_OTHER_FORMAT);
	SMLM_CHECK(unit, strstr(words, "such as smlmicro-0.2-pico2.uf2, onto the "
	    "board") != NULL);

	/* It runs what is not SML/M's, and goes back to it. */
	begin();
	memset(model.identity, 0x5a, sizeof(model.identity));
	model.device.product = model.next_product = USB_PRODUCT_RP2350_RUNNING;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_FOREIGN);
	SMLM_CHECK(unit, says("This board does not run SML/M yet. Hold "
	    "BOOTSEL, plug it in, and drag the file for your board, such as "
	    "smlmicro-0.2-pico2.uf2, onto the drive that appears.\n"));
	SMLM_CHECK(unit, slot_untouched());
	SMLM_CHECK_EQ(unit, model.next_product, USB_PRODUCT_RP2350_RUNNING);
}

static void
test_stop(smlm_unit_t *unit)
{
	char digest[DIGEST_TEXT];

	begin();
	SMLM_CHECK_EQ(unit, stop(), BOARD_CLEARED);
	SMLM_CHECK(unit, says("Stopped. The board has no program and starts "
	    "none at power on.\n"));
	SMLM_CHECK_EQ(unit, model.changes, 1);
	SMLM_CHECK_EQ(unit, start_decision(digest), STARTS_NONE);
}

/*
 * Whatever step is cut, before, inside or after its work, the board starts the
 * earlier program whole, the new one whole, or none; and the words claim
 * neither.  A cut leaves the unit under operation with any bytes, so while a
 * unit of the image is one no header may stand: a digest that differs is not
 * enough, as such a unit can read otherwise the next time.
 */
static void
test_cut_writes(smlm_unit_t *unit)
{
	char digest[DIGEST_TEXT];
	starts_t starts;

	for (int at = 0; at < LOAD_CHANGES; at++)
		for (int f = FAULT_BEFORE; f <= FAULT_HANG; f++) {
			begin();
			model.fault = (fault_t)f;
			model.fault_at = at;
			SMLM_CHECK_EQ(unit, load_image(), BOARD_WRITE_FAILED);
			SMLM_CHECK(unit, strstr(words, "The write did not "
			    "finish. What the board holds is not known until "
			    "it reports: run this again.\n") == words);
			SMLM_CHECK_EQ(unit, model.changes, at + 1);
			starts = start_decision(digest);
			SMLM_CHECK(unit, starts != STARTS_DAMAGED);

			/* The next command finds the board and loads it. */
			model.fault_at = -1;
			SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
		}
}

static void
test_cut_stop(smlm_unit_t *unit)
{
	begin();
	model.fault = FAULT_HANG;
	model.fault_at = 0;
	SMLM_CHECK_EQ(unit, stop(), BOARD_WRITE_FAILED);
	SMLM_CHECK(unit, says("The write did not finish. The program may still "
	    "start at power on. Run smlm stop again.\n"
	    "picotool did not end in time and was stopped.\n"));
}

/* The request into the loader that hangs once it was obeyed is no failure. */
static void
test_hung_request(smlm_unit_t *unit)
{
	begin();
	model.hangs_obeyed = true;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
	SMLM_CHECK(unit, model.now < 1000 + 10000);

	begin();
	model.keeps_running = true;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NO_LOADER);
	SMLM_CHECK(unit, says("The board did not go into its loader. Hold "
	    "BOOTSEL, plug it in, and run this again.\n"
	    "picotool said: ERROR: \\x1b[31mno\n"));
	SMLM_CHECK(unit, slot_untouched());
}

static void
test_board_gone(smlm_unit_t *unit)
{
	begin();
	model.listed_from = INT64_MAX;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NONE);
	SMLM_CHECK(unit, says("No board found. Plug one in with a cable that "
	    "carries data. If it does not run SML/M yet, hold BOOTSEL "
	    "while you plug it in. An nRF52840 Dongle whose light pulses red "
	    "is in its own loader: unplug it and plug it in.\n"));

	begin();
	model.swapped = true;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_EXCHANGED);
	SMLM_CHECK(unit, says("The board was unplugged or restarted in "
	    "between. Nothing was written.\nIf the board is still in its "
	    "loader, unplug it and plug it in.\n"));
	SMLM_CHECK(unit, slot_untouched());

	begin();
	model.unsettled = true;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_UNLISTED);
	SMLM_CHECK_EQ(unit, model.commands, 0);
}

/*
 * A KB2040, another, one in its loader, one that is silent, a Pico 2 in its loader,
 * and a board that runs MicroPython.
 */
static void
lay_several(void)
{
	begin();
	add_other(USB_PRODUCT_RUNNING, "\n" IDENTITY "none\nend\n");
	add_other(USB_PRODUCT_LOADER, NULL);
	add_other(USB_PRODUCT_RUNNING, "uart:~$ \n");
	add_other(USB_PRODUCT_RP2350_LOADER, NULL);
	add_other(0x0005, NULL);
	add_other(USB_PRODUCT_PROBE, NULL);
	add_other(USB_PRODUCT_HUB, NULL);
}

#define	SEVERAL(one, two, three, four, five)				\
	"  " one "/dev/cu.usbmodem9-1: KB2040 running SML/M 0.1\n"		\
	"  " two "USB place 9-2: RP2040 in its loader\n"			\
	"  " three "/dev/cu.usbmodem9-3: a board that did not say what it "	\
	"runs\n"								\
	"  " four "USB place 9-4: RP2350 in its loader\n"			\
	"  " five "/dev/cu.usbmodem2-1: KB2040 running SML/M 0.1\n"	\
	"smlm cannot load these as they are:\n"				\
	"  USB place 9-5: a board that runs something else\n"

/* Without a person nothing is taken; with one, the board of the answer. */
static void
test_several(smlm_unit_t *unit)
{
	lay_several();
	SMLM_CHECK_EQ(unit, load_image(), BOARD_SEVERAL);
	SMLM_CHECK(unit, says("5 boards found:\n" SEVERAL("", "", "", "", "")
	    "Name the one you mean: --board and a part of its name, its port "
	    "or its USB place. Nothing was written.\n"));
	SMLM_CHECK_EQ(unit, model.commands, 0);
	SMLM_CHECK(unit, slot_untouched());

	lay_several();
	model.answer = BOARD_NONE_CHOSEN;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NOT_CHOSEN);
	SMLM_CHECK(unit, says("No board was chosen. Nothing was written.\n"));
	SMLM_CHECK_EQ(unit, model.commands, 0);

	lay_several();
	model.answer = 4;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
	SMLM_CHECK_EQ(unit, model.questions, 1);
	SMLM_CHECK(unit, strcmp(model.question,
	    SEVERAL("1. ", "2. ", "3. ", "4. ", "5. ")) == 0);
	SMLM_CHECK(unit, !model.touched && !model.strayed);
	SMLM_CHECK_EQ(unit, model.changes, LOAD_CHANGES);

	/* One board is no question, whatever else is attached. */
	begin();
	add_other(0x0005, NULL);
	add_other(USB_PRODUCT_HUB_3, NULL);
	SMLM_CHECK_EQ(unit, stop(), BOARD_CLEARED);
	SMLM_CHECK_EQ(unit, model.questions, 0);
	SMLM_CHECK_EQ(unit, model.openings, 1);

	/* A chip in its loader is told by its place, and loaded there. */
	begin();
	model.device.product = model.next_product = USB_PRODUCT_LOADER;
	add_other(USB_PRODUCT_LOADER, NULL);
	model.answer = 1;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
	SMLM_CHECK(unit, !model.touched);

	/* Of more than a list holds none is taken for all. */
	begin();
	while (model.others < OTHERS)
		add_other(USB_PRODUCT_HUB, NULL);
	SMLM_CHECK_EQ(unit, load_image(), BOARD_TOO_MANY);
	SMLM_CHECK_EQ(unit, model.commands, 0);
}

static void
test_named(smlm_unit_t *unit)
{
	static const char *const ones[] = { "2-1", "cu.usbmodem2-1",
	    "/dev/cu.usbmodem2-1" };

	for (size_t i = 0; i < sizeof(ones) / sizeof(ones[0]); i++) {
		lay_several();
		model.which = ones[i];
		SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
		SMLM_CHECK(unit, !model.touched && model.questions == 0);
	}

	lay_several();
	model.which = "kb20";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NOT_FIT);
	SMLM_CHECK(unit, says("2 boards fit \"kb20\":\n"
	    "  /dev/cu.usbmodem9-1: KB2040 running SML/M 0.1\n"
	    "  /dev/cu.usbmodem2-1: KB2040 running SML/M 0.1\n"
	    "Name one by more of its name, its port or its USB place. "
	    "Nothing was written.\n"));
	SMLM_CHECK_EQ(unit, model.commands, 0);

	/* A port or a place fits whole or not at all. */
	lay_several();
	model.which = "usbmodem2-1\x1b[31m";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NOT_FIT);
	SMLM_CHECK(unit, says("No board fits \"usbmodem2-1\\x1b[31m\". These "
	    "are attached:\n" SEVERAL("", "", "", "", "")
	    "Nothing was written.\n"));

	/* One name among several, in any case; and the same with one board. */
	for (size_t others = 0; others < 2; others++) {
		begin();
		if (others > 0)
			add_other(USB_PRODUCT_RUNNING,
			    "\nsmlmicro 00000002 0.1 Pico\nnone\nend\n");
		model.which = "b2040";
		SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
		SMLM_CHECK(unit, !model.touched);
		model.which = "Alif";
		model.commands = 0;
		SMLM_CHECK_EQ(unit, load_image(), BOARD_NOT_FIT);
		SMLM_CHECK_EQ(unit, model.commands, 0);
	}
}

#define	IN_USE(where)							\
	"Another command is using the board, such as an smlm run in another "	\
	"window:\n  " where ": an RP2040\nEnd it with Ctrl-C or wait for it, "	\
	"and run this again. Nothing was written.\n"
#define	LEFT_ALONE							\
	"Another command is using this board, which is left alone:\n"		\
	"  /dev/cu.usbmodem9-1: an RP2040\n"					\
	"To reach it, end the command that is using it with Ctrl-C, and run "	\
	"this again.\n"

/* A KB2040 beside a Pico that another command listens to. */
static void
lay_beside_held(void)
{
	begin();
	add_other(USB_PRODUCT_RUNNING, "\nsmlmicro 00000002 0.1 Pico\nnone\nend\n");
	model.rival_has = "9-1";
}

/* Another command has one board, and this one uses the other all the same. */
static void
test_two_commands(smlm_unit_t *unit)
{
	static const char *const ones[] = { "2-1", "cu.usbmodem2-1" };

	for (size_t i = 0; i < sizeof(ones) / sizeof(ones[0]); i++) {
		lay_beside_held();
		model.which = ones[i];
		SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
		SMLM_CHECK(unit, !model.touched && model.other_openings == 0);
		SMLM_CHECK(unit, !model.unguarded && model.heard[0] == '\0');
	}

	/* By a name that the held board could have as well. */
	lay_beside_held();
	model.which = "b2040";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
	SMLM_CHECK(unit, strcmp(model.heard, LEFT_ALONE) == 0);
	SMLM_CHECK(unit, !model.touched && model.other_openings == 0);

	/* The one that is free is asked for, since the other may be meant. */
	lay_beside_held();
	SMLM_CHECK_EQ(unit, load_image(), BOARD_SEVERAL);
	SMLM_CHECK(unit, says("1 board found:\n"
	    "  /dev/cu.usbmodem2-1: KB2040 running SML/M 0.1\n" LEFT_ALONE
	    "Name the one you mean: --board and a part of its name, its port "
	    "or its USB place. Nothing was written.\n"));
	SMLM_CHECK(unit, model.commands == 0 && model.other_openings == 0);
	lay_beside_held();
	model.answer = 0;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
	SMLM_CHECK(unit, model.questions == 1 && !model.touched);

	/* The locks of boards that were looked at only are given back. */
	lay_several();
	model.answer = 4;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
	SMLM_CHECK(unit, !model.hoards && !model.unguarded);
	SMLM_CHECK_EQ(unit, model.other_openings, 2);
}

/* A board that another command has gets nothing, wherever that has it. */
static void
test_held(smlm_unit_t *unit)
{
	static const char *const ones[] = { NULL, "2-1", "/dev/cu.usbmodem2-1" };

	/* In its loader, where it has no port. */
	begin();
	model.device.product = model.next_product = USB_PRODUCT_LOADER;
	model.rival_has = "2-1";
	SMLM_CHECK_EQ(unit, stop(), BOARD_IN_USE);
	SMLM_CHECK(unit, says(IN_USE("USB place 2-1")));
	SMLM_CHECK_EQ(unit, model.commands, 0);

	for (size_t i = 0; i < sizeof(ones) / sizeof(ones[0]); i++) {
		begin();
		model.rival_has = "2-1";
		model.which = ones[i];
		SMLM_CHECK_EQ(unit, load_image(), BOARD_IN_USE);
		SMLM_CHECK(unit, says(IN_USE("/dev/cu.usbmodem2-1")));
		SMLM_CHECK(unit, slot_untouched() && model.openings == 0);
		SMLM_CHECK_EQ(unit, model.commands, 0);
	}

	/* A free one beside it is not taken in its stead. */
	begin();
	add_other(USB_PRODUCT_RUNNING, "\n" IDENTITY "none\nend\n");
	model.rival_has = "2-1";
	model.which = "2-1";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_IN_USE);
	SMLM_CHECK(unit, model.commands == 0 && model.other_openings == 0);

	/* What fits several is told apart from the one that was not asked. */
	lay_beside_held();
	add_other(USB_PRODUCT_RUNNING, "\n" IDENTITY "none\nend\n");
	model.which = "kb";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NOT_FIT);
	SMLM_CHECK(unit, says("2 boards fit \"kb\":\n"
	    "  /dev/cu.usbmodem9-2: KB2040 running SML/M 0.1\n"
	    "  /dev/cu.usbmodem2-1: KB2040 running SML/M 0.1\n" LEFT_ALONE
	    "Name one by more of its name, its port or its USB place. "
	    "Nothing was written.\n"));

	/* What fits no board says which one was not asked. */
	lay_beside_held();
	model.which = "pico";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NOT_FIT);
	SMLM_CHECK(unit, says("No board fits \"pico\". These are attached:\n"
	    "  /dev/cu.usbmodem2-1: KB2040 running SML/M 0.1\n" LEFT_ALONE
	    "Nothing was written.\n"));
	SMLM_CHECK_EQ(unit, model.commands, 0);
}

/* Two boards in their loaders at once, each a command's: ours is ours alone. */
static void
test_two_loaders(smlm_unit_t *unit)
{
	begin();
	add_other(USB_PRODUCT_LOADER, NULL);
	model.rival_has = "9-1";
	model.which = "2-1";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
	SMLM_CHECK(unit, !model.touched && !model.strayed && !model.unguarded);
	SMLM_CHECK_EQ(unit, model.changes, LOAD_CHANGES);
}

/* A lock that is a link is not followed, and nothing goes on without it. */
static void
test_no_lock(smlm_unit_t *unit)
{
	begin();
	model.linked = true;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NO_LOCK);
	SMLM_CHECK(unit, strstr(words, "The lock of a board, a file in the "
	    "directory .smlm-board of your home directory, could not be taken: ") ==
	    words);
	SMLM_CHECK(unit, model.commands == 0 && model.openings == 0);
}

/* What the locks themselves do, in files of this test's own. */
static void
test_locks(smlm_unit_t *unit)
{
	static const char *const unfit[] = { "", "../x", "a/b", "2-1\n",
	    "0123456789012345678901234567890x" };
	board_locks_t ours = { .count = 0 }, theirs = { .count = 0 };
	int in[2] = { -1, -1 }, out[2] = { -1, -1 }, status = 0;
	char byte;
	pid_t tool;

	begin();
	snprintf(model.directory, sizeof(model.directory),
	    "/tmp/smlm-board.XXXXXX");
	SMLM_CHECK(unit, mkdtemp(model.directory) != NULL);
	for (size_t i = 0; i < sizeof(unfit) / sizeof(unfit[0]); i++)
		SMLM_CHECK_EQ(unit, board_locks_take(&ours, model.directory,
		    unfit[i]), EINVAL);
	SMLM_CHECK_EQ(unit, board_locks_take(&ours, "/nonexistent", "2-1"),
	    ENOENT);

	/* Two ports of one device have one place, which is had once. */
	SMLM_CHECK_EQ(unit, board_locks_take(&ours, model.directory, "2-1"), 0);
	SMLM_CHECK_EQ(unit, board_locks_take(&ours, model.directory, "2-1"), 0);
	SMLM_CHECK(unit, ours.count == 1);
	SMLM_CHECK_EQ(unit, board_locks_take(&theirs, model.directory, "2-1"),
	    EWOULDBLOCK);
	SMLM_CHECK_EQ(unit, board_locks_take(&theirs, model.directory, "2-1.4"),
	    0);
	board_locks_keep(&theirs, NULL);

	/* A tool that was started has it after its command is gone. */
	SMLM_CHECK(unit, pipe(in) == 0 && pipe(out) == 0);
	tool = fork();
	if (tool == 0) {
		(void)dup2(in[0], STDIN_FILENO);
		(void)dup2(out[1], STDOUT_FILENO);
		(void)close(in[1]);
		(void)execlp("cat", "cat", (char *)NULL);
		_exit(1);
	}
	/* Its echo says that it runs. */
	SMLM_CHECK_EQ(unit, write(in[1], "x", 1), 1);
	SMLM_CHECK_EQ(unit, read(out[0], &byte, 1), 1);
	board_locks_keep(&ours, NULL);
	SMLM_CHECK_EQ(unit, board_locks_take(&theirs, model.directory, "2-1"),
	    EWOULDBLOCK);
	(void)close(in[1]);
	SMLM_CHECK_EQ(unit, waitpid(tool, &status, 0), tool);
	SMLM_CHECK_EQ(unit, board_locks_take(&theirs, model.directory, "2-1"), 0);
	(void)close(in[0]);
	(void)close(out[0]);
	(void)close(out[1]);
	board_locks_keep(&theirs, NULL);
	clear_locks();
	(void)rmdir(model.directory);
}

/* The port's path is of the device's making. */
static void
test_held_words(smlm_unit_t *unit)
{
	board_outcome_t o = { .end = BOARD_IN_USE, .held_count = 2,
	    .held = { { .kind = BOARD_KIND_HELD,
	    .port = { .path_untrusted = "/dev/cu.\x1b[2J" } },
	    { .kind = BOARD_KIND_FAMILY,
	    .port = { .path_untrusted = "/dev/cu.b" } } } };
	FILE *const f = words_open();

	memset(words, 0, sizeof(words));
	SMLM_CHECK(unit, f != NULL);
	board_say(f, &o, "0.2");
	rewind(f);
	(void)fread(words, 1, sizeof(words) - 1, f);
	fclose(f);
	SMLM_CHECK(unit, says("Another command is using the boards, such as an smlm "
	    "run in another window:\n  /dev/cu.\\x1b[2J: a board\n"
	    "  /dev/cu.b: an ESP32-S3, or another chip of its family\n"
	    "End it with Ctrl-C or wait for it, and run this again. Nothing was "
	    "written.\n"));
}

/* A port or a place is no name: a board cannot take another's by its name. */
static void
test_false_name(smlm_unit_t *unit)
{
	static const char *const wanted[] = { "9-7", "9-7.1",
	    "/dev/cu.usbmodem9-7", "cu.usbmodem9-7", "ttyACM7" };
	static const char liar[] = "\nsmlmicro 00000002 0.1 9-7 9-7.1 "
	    "/dev/cu.usbmodem9-7 ttyACM7\nnone\nend\n";

	for (size_t i = 0; i < sizeof(wanted) / sizeof(wanted[0]); i++) {
		begin();
		add_other(USB_PRODUCT_RUNNING, liar);
		model.which = wanted[i];
		SMLM_CHECK_EQ(unit, load_image(), BOARD_NOT_FIT);
		SMLM_CHECK_EQ(unit, model.commands, 0);
	}
	begin();
	add_other(USB_PRODUCT_RUNNING, liar);
	model.which = "acm7";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NO_LOADER);
	SMLM_CHECK(unit, model.touched);
}

/* A number stands for the board that had it when the list was written. */
static void
test_changed_while_asked(smlm_unit_t *unit)
{
	lay_several();
	model.answer = 4;
	model.thinks_ms = 1000;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_CHANGED);
	SMLM_CHECK(unit, says("A board of the list was unplugged or restarted "
	    "before you chose. Nothing was written. Run this again.\n"));
	SMLM_CHECK_EQ(unit, model.commands, 0);

	lay_several();
	model.answer = 4;
	model.replaced = true;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_CHANGED);
	SMLM_CHECK_EQ(unit, model.commands, 0);

	lay_several();
	model.answer = BOARD_NONE_CHOSEN;
	model.interrupts = true;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_INTERRUPTED);
	SMLM_CHECK_EQ(unit, model.commands, 0);
}

/* Why a board could not be heard is said where its name is missed. */
static void
test_unheard(smlm_unit_t *unit)
{
	begin();
	model.no_console = true;
	model.which = "kb2040";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NOT_FIT);
	SMLM_CHECK(unit, says("No board fits \"kb2040\". These are attached:\n"
	    "  /dev/cu.usbmodem2-1: a board that could not be heard\n"
	    "The serial port /dev/cu.usbmodem2-1 is open to the group dialout "
	    "alone, and your account is not in it. Add it, log in again and run "
	    "this again.\nNothing was written.\n"));
}

/* Others come and go at every step, and the command is the one board's. */
static void
test_others_come(smlm_unit_t *unit)
{
	for (int at = 0; at <= LOAD_CHANGES; at++) {
		begin();
		model.joined_at = at;
		SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
		SMLM_CHECK(unit, model.others == 1 && !model.touched);
		SMLM_CHECK_EQ(unit, model.changes, LOAD_CHANGES);
	}
	begin();
	add_other(USB_PRODUCT_LOADER, NULL);
	add_other(USB_PRODUCT_RUNNING, "\n" IDENTITY "none\nend\n");
	model.flickers = true;
	model.answer = 2;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
	SMLM_CHECK(unit, !model.touched);
	SMLM_CHECK_EQ(unit, model.changes, LOAD_CHANGES);
}

/* What is at another place, or has another name, is not the chosen board. */
static void
test_another_board(smlm_unit_t *unit)
{
	begin();
	model.moves_at = 0;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_GONE);
	SMLM_CHECK(unit, says("The board was unplugged, or did not come back to "
	    "its socket. Nothing was written.\n"));
	SMLM_CHECK(unit, slot_untouched());

	begin();
	model.device.product = model.next_product = USB_PRODUCT_LOADER;
	model.moves_at = 0;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NO_RESTART);

	begin();
	add_other(USB_PRODUCT_LOADER, NULL);
	model.answer = 1;
	memcpy(model.identity, "smlmicro 00000002 0.1 Pico\n\xff", 28);
	SMLM_CHECK_EQ(unit, load_image(), BOARD_OTHER_NAME);
	SMLM_CHECK(unit, says("The board's loader says that it is Pico, and "
	    "that is not the name that it was chosen by. Nothing was written. "
	    "Run this again.\n"));
	SMLM_CHECK(unit, slot_untouched() && !model.touched);
	SMLM_CHECK_EQ(unit, model.next_product, USB_PRODUCT_RUNNING);

	/* Nor is one whose console gave the name that --board asks for. */
	for (int stops = 0; stops < 2; stops++) {
		begin();
		model.which = "pico";
		model.says = "\nsmlmicro 00000002 0.1 Pico\nnone\nend\n";
		SMLM_CHECK_EQ(unit, stops ? stop() : load_image(),
		    BOARD_OTHER_NAME);
		SMLM_CHECK(unit, slot_untouched());
		SMLM_CHECK_EQ(unit, model.changes, 0);
	}

	/* A firmware of two boards has the words that their names share. */
	for (int same = 0; same < 2; same++) {
		begin();
		add_other(USB_PRODUCT_LOADER, NULL);
		model.answer = 1;
		model.which = same ? "040 w" : NULL;
		model.says = same ?
		    "\nsmlmicro 00000002 0.1 KB2040 W\npresent @\n"
		    "app running 00000000\nend\n" :
		    "\nsmlmicro 00000002 0.1 KB20405\npresent @\n"
		    "app running 00000000\nend\n";
		SMLM_CHECK_EQ(unit, load_image(),
		    same ? BOARD_RUNS : BOARD_OTHER_NAME);
	}
}

/* What smlm can load on no way is said, with what it is. */
static void
test_no_choice(smlm_unit_t *unit)
{
	begin();
	model.listed_from = INT64_MAX;
	add_other(0x0005, NULL);
	add_other(0x1005, NULL);
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NONE);
	SMLM_CHECK(unit, says("No board found.\n"
	    "smlm cannot load these as they are:\n"
	    "  USB place 9-1: a board that runs something else\n"
	    "  USB place 9-2: a board that runs something else\n"));
	SMLM_CHECK_EQ(unit, model.commands, 0);

	/* What was asked for is not there, so nothing is said of flashing. */
	begin();
	model.listed_from = INT64_MAX;
	add_other(0x0005, NULL);
	model.which = "nrf";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NOT_FIT);
	SMLM_CHECK(unit, says("No board fits \"nrf\".\n"
	    "smlm cannot load these as they are:\n"
	    "  USB place 9-1: a board that runs something else\n"
	    "Nothing was written.\n"));
}

static void
test_foreign_board(smlm_unit_t *unit)
{
	begin();
	memset(model.identity, 0x5a, sizeof(model.identity));
	SMLM_CHECK_EQ(unit, load_image(), BOARD_FOREIGN);
	SMLM_CHECK(unit, says("This board does not run SML/M yet. Hold "
	    "BOOTSEL, plug it in, and drag the file for your board, such as "
	    "smlmicro-0.2-kb2040.uf2, onto the drive that appears.\n"));
	SMLM_CHECK(unit, slot_untouched() && !model.was_found);
	/* It ran, so it runs again. */
	SMLM_CHECK_EQ(unit, model.next_product, USB_PRODUCT_RUNNING);

	begin();
	memset(model.identity, SMLM_SLOT_ERASED_BYTE, sizeof(model.identity));
	model.device.product = model.next_product = USB_PRODUCT_LOADER;
	SMLM_CHECK_EQ(unit, stop(), BOARD_EMPTY_LOADER);
	SMLM_CHECK(unit, says("The board is in its loader and holds no "
	    "SML/M. Drag the file for your board, such as "
	    "smlmicro-0.2-kb2040.uf2, onto its drive, RPI-RP2. A file for a "
	    "board of another chip than the RP2040 does nothing there.\n"));
	SMLM_CHECK(unit, slot_untouched());
	SMLM_CHECK_EQ(unit, model.next_product, USB_PRODUCT_LOADER);

	/* A device of the vendor's that is no RP2040 of ours: not a command. */
	begin();
	model.device.product = model.next_product = 0x0005;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_FOREIGN);
	SMLM_CHECK_EQ(unit, model.commands, 0);

	begin();
	model.unreadable = true;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_UNREAD);
	SMLM_CHECK(unit, says("The board could not be read. Nothing was "
	    "written.\npicotool said: ERROR: \\x1b[31mno\n"));
	SMLM_CHECK(unit, slot_untouched());
	SMLM_CHECK_EQ(unit, model.next_product, USB_PRODUCT_RUNNING);
}

static void
test_other_format(smlm_unit_t *unit)
{
	static const char other[] = "smlmicro 00000003 0.1 KB2040\n";

	begin();
	memcpy(model.identity, other, sizeof(other) - 1);
	SMLM_CHECK_EQ(unit, load_image(), BOARD_OTHER_FORMAT);
	SMLM_CHECK(unit, says("The board runs SML/M 0.1 and this smlm "
	    "builds for 0.2. Drag the file for your board, such as "
	    "smlmicro-0.2-kb2040.uf2, onto the board, or use smlm 0.1.\n"));
	SMLM_CHECK(unit, slot_untouched());
	SMLM_CHECK_EQ(unit, model.next_product, USB_PRODUCT_RUNNING);
}

static void
test_no_picotool(smlm_unit_t *unit)
{
	begin();
	model.version = NULL;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NO_PICOTOOL);
	SMLM_CHECK(unit, strstr(words, "picotool is missing. Get it with: ") ==
	    words);

	begin();
	model.version = "picotool v2.2.9 (Darwin)\n";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_OLD_PICOTOOL);
	SMLM_CHECK_EQ(unit, model.commands, 0);
}

static void
test_interrupted(smlm_unit_t *unit)
{
	begin();
	model.interrupt_at = 1300;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_INTERRUPTED);
	SMLM_CHECK(unit, says("Interrupted. Nothing was written.\n"));
	SMLM_CHECK(unit, slot_untouched());

	begin();
	model.interrupt_at = 3000;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_INTERRUPTED);
	SMLM_CHECK(unit, says("Interrupted. What the board holds is not known "
	    "until it reports: run this again.\n"));

	/* Whenever it comes, no command begins after it. */
	for (int64_t at = 1000; at < 4000; at += 50) {
		begin();
		model.interrupt_at = at;
		SMLM_CHECK(unit, load_image() == BOARD_INTERRUPTED ||
		    model.changes == LOAD_CHANGES);
		SMLM_CHECK(unit, !model.strayed);
		SMLM_CHECK(unit, model.changes > 0 ||
		    strncmp(words, "Interrupted. Nothing was written.\n",
		    34) == 0);
		SMLM_CHECK(unit, model.changes > 0 || !model.was_found ||
		    strstr(words, "\nIf the board is still in its loader, "
		    "unplug it and plug it in.\n") != NULL);
	}
}

/* ---- a project's program that runs ----------------------------------------- */

static project_need_t	stay_needs[] = {
	{ .line = 2, .kind_untrusted = "Pin.output", .field_untrusted = "led",
	    .asked_untrusted = "D7" },
	{ .line = 3, .kind_untrusted = "Pin.output", .field_untrusted = "lamp",
	    .asked_untrusted = "D8" },
};
static project_class_t	stay_classes[] = {
	{ .slots = 1, .name_untrusted = "main" },
	{ .slots = 2, .name_untrusted = "worker" },
};
static const project_t	stay_project = { .file_untrusted = "blink.toml",
	.needs = stay_needs, .need_count = 2, .classes = stay_classes,
	.class_count = 2 };

#define	STAY_RUNNING	"Running. led is D7, lamp is D8. It starts by itself "	\
	"whenever the board has power.\n"					\
	"Ctrl-C ends this command and leaves the program running.\n"

#define	STAY_SLOWED	"The program changes what it keeps faster than the board's "	\
	"memory should be written, so the board now saves the newest values once in "	\
	"124 seconds.\n"

static bool
heard(const char *text)
{
	if (strcmp(model.heard, text) == 0)
		return (true);
	fprintf(stderr, "heard: %s", model.heard);
	return (false);
}

/* The person interrupts: nothing is sent, and the program stays as written. */
static void
test_left_running(smlm_unit_t *unit)
{
	char digest[DIGEST_TEXT];
	int commands;

	begin();
	SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
	commands = model.commands;

	begin();
	model.project = &stay_project;
	model.interrupt_at = 60000;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_LEFT);
	SMLM_CHECK(unit, says("\nThe program runs on. To stop it: smlm stop\n"));
	SMLM_CHECK(unit, heard(STAY_RUNNING));
	SMLM_CHECK_EQ(unit, model.changes, LOAD_CHANGES);
	SMLM_CHECK_EQ(unit, model.commands, commands);
	SMLM_CHECK_EQ(unit, start_decision(digest), STARTS_WHOLE);
	SMLM_CHECK(unit, !model.strayed);
}

/* A later report's faults are said once each, and the last ends the command. */
static void
test_stay_faults(smlm_unit_t *unit)
{
	begin();
	model.project = &stay_project;
	model.interrupt_at = 60000;
	model.says = "\n" IDENTITY "present @\napp running 00000000\n"
	    "process 00000000 00000000 live 00000000 00000000\n"
	    "process 00000001 00000001 live 00000001 00000001\n"
	    "faulted divide_by_zero 00000010\nend\n";
	model.later = "\n" IDENTITY "present @\napp running 00000000\n"
	    "process 00000000 00000000 live 00000000 00000000\n"
	    "process 00000001 00000001 stopped 00000001 00000002\n"
	    "faulted heap_limit 00000020\nend\n";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_LEFT);
	SMLM_CHECK(unit, heard(STAY_RUNNING
	    "The process worker stopped: it divided by zero (DivideByZero), at "
	    "code offset 16. It starts again; 1 so far.\n" NO_LINES
	    "The process worker stopped: it ran out of memory (HeapLimit), at "
	    "code offset 32.\n" NO_LINES));

	/* A fault heard while the process waits is not said again once it runs. */
	begin();
	model.project = &stay_project;
	model.interrupt_at = 60000;
	model.says = "\n" IDENTITY "present @\napp running 00000000\n"
	    "process 00000000 00000000 live 00000000 00000000\n"
	    "process 00000001 00000001 restarting 00000000 00000001\n"
	    "faulted divide_by_zero 00000010\nend\n";
	model.later = "\n" IDENTITY "present @\napp running 00000000\n"
	    "process 00000000 00000000 live 00000000 00000000\n"
	    "process 00000001 00000001 live 00000001 00000001\n"
	    "faulted divide_by_zero 00000010\nend\n";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_LEFT);
	SMLM_CHECK(unit, heard(STAY_RUNNING
	    "The process worker stopped: it divided by zero (DivideByZero), at "
	    "code offset 16. It starts again; 0 so far.\n" NO_LINES));

	begin();
	model.project = &stay_project;
	model.later = "\n" IDENTITY "present @\napp stopped 00000000\n"
	    "process 00000000 00000000 stopped 00000000 00000001\n"
	    "faulted divide_by_zero 00000010\nend\n";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_PROGRAM_ENDED);
	SMLM_CHECK(unit, heard(STAY_RUNNING));
	SMLM_CHECK(unit, says("The process main stopped: it divided by zero "
	    "(DivideByZero), at code offset 16.\n" NO_LINES
	    "The program stopped. The board is ready: fix the program and run "
	    "it again.\n"));

	begin();
	model.project = &stay_project;
	model.later = "\n" IDENTITY "present @\napp stopped 00000000\n"
	    "process 00000000 00000000 stopped 00000000 00000000\nreturned\nend\n";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_PROGRAM_ENDED);
	SMLM_CHECK(unit, says("The program came to its end. The board is "
	    "ready.\n"));
}

/* What a report says of a fault that nothing in the last end shows. */
static void
test_restarted_returns(smlm_unit_t *unit)
{
	/* The engine started the process again, which then returned. */
	begin();
	model.project = &stay_project;
	model.later = "\n" IDENTITY "present @\napp stopped 00000000\n"
	    "process 00000001 00000001 stopped 00000001 00000001\nreturned\n"
	    "end\n";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_PROGRAM_ENDED);
	SMLM_CHECK(unit, says(
	    "The process worker stopped by a fault once. Nothing more is "
	    "known of it: it has started again since.\n"
	    "The program came to its end. The board is ready.\n"));

	/* Another fault with no more counted is one of a board that began anew. */
	begin();
	model.project = &stay_project;
	model.interrupt_at = 60000;
	model.says = "\n" IDENTITY "present @\napp running 00000000\n"
	    "process 00000001 00000001 live 00000000 00000001\n"
	    "faulted divide_by_zero 00000010\nend\n";
	model.later = "\n" IDENTITY "present @\napp running 00000000\n"
	    "process 00000001 00000001 live 00000000 00000001\n"
	    "faulted heap_limit 00000020\nend\n";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_LEFT);
	SMLM_CHECK(unit, heard(STAY_RUNNING
	    "The process worker stopped: it divided by zero (DivideByZero), at "
	    "code offset 16.\n" NO_LINES
	    "The process worker stopped: it ran out of memory (HeapLimit), at "
	    "code offset 32.\n" NO_LINES));
}

/*
 * Of the faults in a slot whose program begins the next process there itself, the
 * one that the board still has is said whole and the others by their count; none
 * is said to start again, and one alone means that the program did not fare well.
 */
static void
test_spawned_faults(smlm_unit_t *unit)
{
	begin();
	model.project = &stay_project;
	model.says = "\n" IDENTITY "present @\napp running 00000000\n"
	    "process 00000001 00000001 live 00000000 00000001\n"
	    "faulted divide_by_zero 00000010\nend\n";
	model.later = "\n" IDENTITY "present @\napp stopped 00000000\n"
	    "process 00000001 00000001 stopped 00000000 00000004\n"
	    "faulted divide_by_zero 00000010\nend\n";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_PROGRAM_ENDED);
	SMLM_CHECK(unit, heard(STAY_RUNNING
	    "The process worker stopped: it divided by zero (DivideByZero), at "
	    "code offset 16.\n" NO_LINES));
	SMLM_CHECK(unit, says(
	    "The process worker stopped by a fault 2 times. Nothing more is "
	    "known of these: another process had begun in its place.\n"
	    "The process worker stopped: it divided by zero (DivideByZero), at "
	    "code offset 16.\n" NO_LINES
	    "The program stopped. The board is ready: fix the program and run "
	    "it again.\n"));

	begin();
	model.project = &stay_project;
	model.later = "\n" IDENTITY "present @\napp stopped 00000000\n"
	    "process 00000001 00000001 stopped 00000000 00000001\nreturned\n"
	    "end\n";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_PROGRAM_ENDED);
	SMLM_CHECK(unit, says(
	    "The process worker stopped by a fault once. Nothing more is "
	    "known of it: another process had begun in its place.\n"
	    "The program stopped. The board is ready: fix the program and run "
	    "it again.\n"));
}

#define	STAY_FAULT	"\n" IDENTITY "present @\napp running 00000000\n"		\
	"process 00000000 00000000 stopped 00000000 00000001\n"		\
	"faulted divide_by_zero 00000010\nend\n"
#define	STAY_FAULTED	"The process main stopped: it divided by zero "		\
	"(DivideByZero), at code offset 16.\n" NO_LINES

#define	TEXT(number, slot, words)					\
	"text 00000000 000000000000000" number " 0000000" slot " =" words "\n"
#define	COUNT(number)	"count 00000000 000000000000000" number "\n"

/* The case's words with the checks that their lines have. */
static const char *
checked(char *text)
{
	repair_checked_lines((uint8_t *)text, strlen(text));
	return (text);
}

/*
 * What the program says stands behind the word that it runs and above the fault of the
 * report that carries it, and nothing that was said before a report tells whose it is
 * is shown.
 */
static void
test_stay_texts(smlm_unit_t *unit)
{
	char early[] = "\n" TEXT("7", "0", "of nobody") IDENTITY "present @\n"
	    "app running 00000000\n" TEXT("0", "0", "ready") COUNT("1")
	    "process 00000000 00000000 live 00000000 00000000\nend\n"
	    TEXT("1", "0", "set");
	char later[] = "\n" TEXT("2", "0", "\\xc3\\xa9\\x1b[2J") IDENTITY
	    "present @\napp running 00000000\n" TEXT("4", "0", "last")
	    COUNT("5") "process 00000000 00000000 stopped 00000000 00000001\n"
	    "faulted divide_by_zero 00000010\nend\n";
	char unclear[] = "\n" IDENTITY "present 0?\n" TEXT("2", "0", "of another")
	    IDENTITY "present @\napp running 00000000\n" TEXT("3", "0", "last")
	    COUNT("4") "process 00000000 00000000 live 00000000 00000000\nend\n";
	char ended[] = "\n" IDENTITY "present @\napp stopped 00000000\n"
	    TEXT("0", "0", "only") COUNT("3")
	    "process 00000000 00000000 stopped 00000000 00000001\n"
	    "faulted divide_by_zero 00000010\nend\n";

	begin();
	model.project = &stay_project;
	model.interrupt_at = 60000;
	model.says = checked(early);
	model.later = checked(later);
	SMLM_CHECK_EQ(unit, load_image(), BOARD_LEFT);
	SMLM_CHECK(unit, heard(STAY_RUNNING "process 0: ready\nprocess 0: set\n"
	    "process 0: \xc3\xa9\\x1b[2J\n"
	    "1 line that the program said is missing here.\nprocess 0: last\n"
	    STAY_FAULTED));
	SMLM_CHECK_EQ(unit, model.openings, 1);

	/* Whose the text behind a damaged report is, the one before does not say. */
	begin();
	model.project = &stay_project;
	model.interrupt_at = 60000;
	model.says = checked(early);
	model.later = checked(unclear);
	SMLM_CHECK_EQ(unit, load_image(), BOARD_LEFT);
	SMLM_CHECK(unit, heard(STAY_RUNNING "process 0: ready\nprocess 0: set\n"
	    "1 line that the program said is missing here.\nprocess 0: last\n"));

	/* It faulted before anybody listened, so nobody is told that it runs. */
	begin();
	model.project = &stay_project;
	model.says = checked(ended);
	SMLM_CHECK_EQ(unit, load_image(), BOARD_PROGRAM_ENDED);
	SMLM_CHECK(unit, heard("process 0: only\n2 lines that the program said "
	    "are missing here.\n"));
	SMLM_CHECK(unit, says(STAY_FAULTED "The program stopped. The board is "
	    "ready: fix the program and run it again.\n"));
}

/* A board that goes away ends the command with a line, and with no command. */
static void
test_unplugged(smlm_unit_t *unit)
{
	begin();
	model.project = &stay_project;
	model.gone_at = 60000;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_UNPLUGGED);
	SMLM_CHECK(unit, says("The board was unplugged. The program starts again "
	    "when the board has power.\n"));
	SMLM_CHECK_EQ(unit, model.changes, LOAD_CHANGES);

	begin();
	model.project = &stay_project;
	model.gone_at = 60000;
	model.falls_back = true;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_FELL_BACK);
	SMLM_CHECK(unit, says("The board went into its loader. If nobody pressed "
	    "a button, SML/M itself failed: please report it. Run this "
	    "again.\n"));
	SMLM_CHECK_EQ(unit, model.changes, LOAD_CHANGES);

	/* An interrupt that finds no board does not say that the program runs. */
	begin();
	model.project = &stay_project;
	model.gone_at = 60000;
	model.interrupt_at = 60050;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_UNPLUGGED);

	/* Nobody reads the words any more: the command ends, not the program. */
	begin();
	model.project = &stay_project;
	model.unread_at = 60000;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_LEFT);
	SMLM_CHECK_EQ(unit, model.changes, LOAD_CHANGES);
}

/*
 * A reset is no end: the board is heard again, and the same fault is a new one.
 * What comes back may also be another board.
 */
static void
test_reset(smlm_unit_t *unit)
{
	begin();
	model.project = &stay_project;
	model.says = STAY_FAULT;
	model.gone_at = 60000;
	model.is_reset = true;
	model.interrupt_at = 90000;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_LEFT);
	SMLM_CHECK_EQ(unit, model.openings, 2);
	SMLM_CHECK(unit, heard(STAY_RUNNING STAY_FAULTED STAY_FAULTED));

	/* What the board says of the values that the program keeps is the new start's too. */
	begin();
	model.project = &stay_project;
	model.says = "\n" IDENTITY "present @\napp running 00000000\n"
	    "store waited 0000007c\nend\n";
	model.gone_at = 60000;
	model.is_reset = true;
	model.interrupt_at = 90000;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_LEFT);
	SMLM_CHECK(unit, heard(STAY_RUNNING STAY_SLOWED STAY_SLOWED));

	begin();
	model.project = &stay_project;
	model.later = "\nsmlmicro 00000003 0.3 KB2040\n";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_OTHER_FORMAT);
	SMLM_CHECK_EQ(unit, model.changes, LOAD_CHANGES);

	begin();
	model.project = &stay_project;
	model.later = "\n" IDENTITY "none\nend\n";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NO_PROGRAM);
}

/*
 * A report that is garbled, cut or of nothing is not believed; the console is
 * opened anew, and the firmware's next report counts.
 */
static void
test_garbled_report(smlm_unit_t *unit)
{
	static const char *const garbled[] = {
		"", "app running 00000000\nend\n",
		IDENTITY "present @\napp running 00000000\n",
		IDENTITY "present @\napp runn\x1b[2Jing\nend\n",
		IDENTITY "app running 00000000\nend\n",
		IDENTITY "present 00\napp running 00000000\nend\n",
	};

	for (size_t i = 0; i < sizeof(garbled) / sizeof(garbled[0]); i++) {
		begin();
		model.first_says = garbled[i];
		SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
		SMLM_CHECK_EQ(unit, model.openings, 2);

		begin();
		model.says = garbled[i];
		SMLM_CHECK_EQ(unit, load_image(), BOARD_SILENT);
		SMLM_CHECK(unit, says("The board was written and restarted, "
		    "and has not reported. What the board holds is not known "
		    "until it reports: run this again.\n"));
	}
}

/* Each thing that a whole report can say of the program written. */
static void
test_reports(smlm_unit_t *unit)
{
	static const struct {
		const char	*report;
		board_end_t	 end;
		const char	*words;
	} cases[] = {
		{ IDENTITY "none\nend\n", BOARD_NO_PROGRAM,
		    "The board has no program. Run it again.\n" },
		{ IDENTITY "unfit\nend\n", BOARD_UNFIT,
		    "The SML/M on this board is for a board with more flash, "
		    "so it starts no program. Install the SML/M for this "
		    "board.\n" },
		{ IDENTITY "foreign\nend\n", BOARD_UNREADABLE_SLOT,
		    "The board holds no program that this SML/M can read. "
		    "Run it again.\n" },
		{ IDENTITY "present @\nfailed\nend\n", BOARD_FAILED,
		    "SML/M itself failed on this board: please report it. The "
		    "board holds the program and did not start it. Run it "
		    "again.\n" },
		{ IDENTITY "present @\ndamaged\nend\n", BOARD_DAMAGED,
		    "The program on the board is damaged. Run it again.\n" },
		{ IDENTITY "present 00000000000000000000000000000000"
		    "00000000000000000000000000000000\napp running 00000000\nend\n",
		    BOARD_OTHER_PROGRAM,
		    "The board holds another program than the one written. "
		    "Run it again.\n" },
		{ IDENTITY "present @\nrefused device_absent\nneed 00000001\n"
		    "name D\\2\nname D3\nend\n", BOARD_REFUSED,
		    "The board refused the program: device_absent, need 1. "
		    "It has: D\\\\2 D3\nThe board runs no program until this "
		    "is put right.\n" },
		{ IDENTITY "present @\napp admitted 00000000\nend\n",
		    BOARD_NOT_STARTED,
		    "The board holds the program and has not said that it "
		    "runs.\n" },
		{ IDENTITY "present @\napp escalated 00000000\n"
		    "process 00000000 00000001 stopped 00000004 00000001\n"
		    "faulted Div 0000001c\nend\n", BOARD_PROGRAM_ENDED,
		    "The process 0 stopped: it ended by the fault Div, at "
		    "code offset 28.\n" NO_LINES
		    "The program stopped. The board is ready: fix the program "
		    "and run it again.\n" },
		{ "smlmicro 00000003 0.3 KB2040\n", BOARD_OTHER_FORMAT,
		    "The board runs SML/M 0.3 and this smlm builds for 0.2. "
		    "Drag the file for your board, such as "
		    "smlmicro-0.2-kb2040.uf2, onto the board, or use smlm "
		    "0.3.\n" },
	};

	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		begin();
		model.says = cases[i].report;
		SMLM_CHECK_EQ(unit, load_image(), cases[i].end);
		SMLM_CHECK(unit, says(cases[i].words));
	}

	/* An admitted program that then runs. */
	begin();
	model.says = IDENTITY "present @\napp admitted 00000000\nend\n"
	    IDENTITY "present @\napp running 00000000\nend\n";
	SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);

	begin();
	model.says = IDENTITY "present 00000000000000000000000000000000"
	    "00000000000000000000000000000000\napp running 00000000\nend\n";
	SMLM_CHECK_EQ(unit, stop(), BOARD_STILL_HOLDS);
	SMLM_CHECK(unit, says("The board still holds a program. The program "
	    "may still start at power on. Run smlm stop again.\n"));
}

/* An image of one process that shares the heap, and a report of it. */
static heap_image_t	sharing_image;

static void
begin_sharing(void)
{
	static const heap_class_t one = { 1, 0 };

	begin();
	model.faults = *heap_image_lay(&sharing_image, 88480, 8192, &one, 1);
}

#define	SHARING(state, heap, process)					\
	"\n" IDENTITY "present @\napp " state " " heap "\n"		\
	"process 00000000 00000000 " process "end\n"
#define	LIVE	"live 00000000 00000000\n"
#define	FULL	"stopped 00000000 00000001\nfaulted heap_limit 00000010\n"
#define	OUT_OF_MEMORY	" stopped: it ran out of memory (HeapLimit), at code "	\
	"offset 16.\n" NO_LINES "It needed more than the 68 KB that this board "	\
	"could give its data. Make it keep less at once, for example a shorter "	\
	"list.\n"
#define	RAN_OUT	"The process main" OUT_OF_MEMORY
#define	READY	"The program stopped. The board is ready: fix the program and "	\
	"run it again.\n"

/*
 * A board that gave less than usual is named by the program that ran out of memory there,
 * and no other hears of it: nobody can tell which one ever will.
 */
static void
test_given_heap(smlm_unit_t *unit)
{
	begin_sharing();
	model.project = &stay_project;
	model.says = SHARING("running", "00011140", LIVE);
	model.later = SHARING("stopped", "00011140", FULL);
	SMLM_CHECK_EQ(unit, load_image(), BOARD_PROGRAM_ENDED);
	SMLM_CHECK(unit, heard(STAY_RUNNING));
	SMLM_CHECK(unit, says(RAN_OUT READY));

	/* It has ended before the first report, by a fault or not. */
	begin_sharing();
	model.project = &stay_project;
	model.says = SHARING("stopped", "00011140", FULL);
	SMLM_CHECK_EQ(unit, load_image(), BOARD_PROGRAM_ENDED);
	SMLM_CHECK(unit, heard(""));
	SMLM_CHECK(unit, says(RAN_OUT READY));
	begin_sharing();
	model.says = SHARING("stopped", "00011140",
	    "stopped 00000000 00000000\nreturned\n");
	SMLM_CHECK_EQ(unit, load_image(), BOARD_PROGRAM_ENDED);
	SMLM_CHECK(unit, says("The program came to its end. The board is "
	    "ready.\n"));

	/* Nobody stays with a program of no project. */
	begin_sharing();
	model.says = SHARING("running", "00011140", LIVE);
	SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
	SMLM_CHECK(unit, says("Running. It starts by itself whenever the board "
	    "has power.\n"));
	/* Nor with one whose process ran out and was started again before the report. */
	begin_sharing();
	model.says = SHARING("running", "00011140",
	    "live 00000000 00000001\nfaulted heap_limit 00000010\n");
	SMLM_CHECK_EQ(unit, load_image(), BOARD_RUNS);
	SMLM_CHECK(unit, says("Running. It starts by itself whenever the board "
	    "has power.\nThe process 0" OUT_OF_MEMORY));
}

/* A heap that no load of the image gives makes the report a damaged one. */
static void
test_damaged_heap(smlm_unit_t *unit)
{
	static const char *const damaged[] = {
		SHARING("running", "00000000", LIVE),
		SHARING("running", "00011142", LIVE),
		SHARING("running", "00001ffc", LIVE),
		SHARING("running", "000159a4", LIVE),
		SHARING("running", "ffffffff", LIVE),
	};

	for (size_t i = 0; i < sizeof(damaged) / sizeof(damaged[0]); i++) {
		begin_sharing();
		model.says = damaged[i];
		SMLM_CHECK_EQ(unit, load_image(), BOARD_SILENT);
	}
	/* One where no process shares. */
	begin();
	model.says = SHARING("running", "00011140", LIVE);
	SMLM_CHECK_EQ(unit, load_image(), BOARD_SILENT);
	/* A later one, of a program that runs, is not believed either. */
	begin_sharing();
	model.project = &stay_project;
	model.interrupt_at = 60000;
	model.says = SHARING("running", "00011140", LIVE);
	model.later = SHARING("stopped", "00011142", FULL);
	SMLM_CHECK_EQ(unit, load_image(), BOARD_LEFT);
	SMLM_CHECK(unit, heard(STAY_RUNNING));
}

static void
test_back_in_loader(smlm_unit_t *unit)
{
	begin();
	model.never_starts = true;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_BACK_IN_LOADER);
	SMLM_CHECK(unit, says("The board went back to its loader instead of "
	    "starting. If no button was held, SML/M itself failed: please "
	    "report it.\n"));
	begin();
	model.never_starts = true;
	SMLM_CHECK_EQ(unit, stop(), BOARD_BACK_IN_LOADER);
	SMLM_CHECK(unit, strstr(words, "report it.\nThe program may still "
	    "start at power on. Run smlm stop again.\n") != NULL);
	begin();
	model.says = "smlmicro 00000003 0.3 KB2040\n";
	SMLM_CHECK_EQ(unit, stop(), BOARD_OTHER_FORMAT);
	SMLM_CHECK(unit, strstr(words, "use smlm 0.3.\nThe program may still "
	    "start at power on. Run smlm stop again.\n") != NULL);

	begin();
	model.no_console = true;
	SMLM_CHECK_EQ(unit, load_image(), BOARD_NO_CONSOLE);
}

/* The board's own text goes through the escaping funnel. */
static void
test_found_words(smlm_unit_t *unit)
{
	smlm_slot_identity_t identity = { .format = 1 };
	FILE *const f = words_open();

	SMLM_CHECK(unit, f != NULL);
	strcpy(identity.board.untrusted, "KB\\2040");
	strcpy(identity.version.untrusted, "0.1\x1b");
	board_say_found(f, &identity, false);
	rewind(f);
	memset(words, 0, sizeof(words));
	(void)fread(words, 1, sizeof(words) - 1, f);
	fclose(f);
	SMLM_CHECK(unit, says("Found: KB\\\\2040 running SML/M "
	    "0.1\\x1b.\n"));
}

/* No command but these: picotool also writes the memory that is written once. */
static void
test_command_names(smlm_unit_t *unit)
{
	static const struct {
		picotool_act_t	act;
		const char	*name;
	} made[] = {
		{ PICOTOOL_VERSION, "version" },
		{ PICOTOOL_ENTER_LOADER, "reboot" },
		{ PICOTOOL_READ_IDENTITY, "save" },
		{ PICOTOOL_ERASE_HEADER, "erase" },
		{ PICOTOOL_WRITE_IMAGE, "load" },
		{ PICOTOOL_WRITE_HEADER, "load" },
		{ PICOTOOL_RESTART, "reboot" },
	};
	const usb_device_t device = { .bus = 2, .address = 5,
	    .product = USB_PRODUCT_RP2350_LOADER };
	picotool_command_t c;

	for (size_t i = 0; i < sizeof(made) / sizeof(made[0]); i++) {
		SMLM_CHECK(unit, picotool_command(&c, made[i].act, &device,
		    "/x", 1));
		SMLM_CHECK(unit, strcmp(c.argv[1], made[i].name) == 0);
	}
}

/* Every command that changes a board lies in the slot, or is not made. */
static void
test_command_ranges(smlm_unit_t *unit)
{
	static const picotool_act_t writes[] = { PICOTOOL_WRITE_IMAGE,
	    PICOTOOL_WRITE_HEADER };
	const usb_device_t device = { .bus = 2, .address = 5 };
	picotool_command_t c;
	char path[PICOTOOL_TEXT];

	SMLM_CHECK(unit, picotool_command(&c, PICOTOOL_ERASE_HEADER, &device,
	    NULL, 0));
	SMLM_CHECK(unit, c.count == 9);
	SMLM_CHECK(unit, strcmp(c.argv[1], "erase") == 0 &&
	    strcmp(c.argv[2], "-r") == 0 &&
	    strcmp(c.argv[3], "0x10100000") == 0 &&
	    strcmp(c.argv[4], "0x10101000") == 0 && c.argv[9] == NULL);
	SMLM_CHECK(unit, picotool_command(&c, PICOTOOL_WRITE_IMAGE, &device,
	    "/x", SMLM_SLOT_RP2040_CAPACITY));
	SMLM_CHECK(unit, strcmp(after(c.argv, "-o"), "0x10101000") == 0);

	SMLM_CHECK(unit, !picotool_command(&c, PICOTOOL_WRITE_IMAGE, &device,
	    "/x", SMLM_SLOT_RP2040_CAPACITY + 1));
	SMLM_CHECK(unit, !picotool_command(&c, PICOTOOL_WRITE_HEADER, &device,
	    "/x", ERASE_BYTES + 1));
	memset(path, 'x', sizeof(path) - 1);
	path[sizeof(path) - 1] = '\0';
	for (size_t i = 0; i < 2; i++) {
		SMLM_CHECK(unit, !picotool_command(&c, writes[i], &device,
		    "/x", 0));
		SMLM_CHECK(unit, !picotool_command(&c, writes[i], &device,
		    "/x", SIZE_MAX));
		SMLM_CHECK(unit, !picotool_command(&c, writes[i], &device,
		    path, 1));
	}
}

/* A word of a command is an address of the flash. */
static bool
is_address(const char *word, uint32_t address)
{
	char text[16];

	snprintf(text, sizeof(text), "0x%08x", (unsigned)address);
	return (strcmp(word, text) == 0);
}

/*
 * The commands on the rows' range (spec/slot, cases/rows_requests.dl): whole units of it
 * to read, one to erase, and nothing for a unit outside it or for another chip.
 */
static void
test_rows_commands(smlm_unit_t *unit)
{
	enum {
		FROM = SMLM_SLOT_RP2040_ROWS_ADDRESS,
		UNITS = SMLM_SLOT_RP2040_ROWS_UNITS,
		END = FROM + UNITS * ERASE_BYTES,
	};
	static const struct {
		uint32_t	first, count;
	} past[] = { { 0, UNITS + 1 }, { UNITS, 1 }, { UNITS - 1, 2 }, { 1, UNITS },
	    { 0, 0 }, { UNITS, 0 }, { UINT32_MAX, 1 }, { 1, UINT32_MAX },
	    { UINT32_MAX / ERASE_BYTES + 1, 1 } };
	static const uint32_t products[] = { USB_PRODUCT_RP2350_LOADER,
	    USB_PRODUCT_RUNNING };
	usb_device_t device = { .bus = 2, .address = 5,
	    .product = USB_PRODUCT_LOADER };
	picotool_command_t c;
	char path[PICOTOOL_TEXT];

	SMLM_CHECK(unit, picotool_read_rows(&c, &device, 0, UNITS, "/x"));
	SMLM_CHECK(unit, c.count == 12 && c.argv[12] == NULL &&
	    strcmp(c.argv[1], "save") == 0 && is_address(c.argv[3], FROM) &&
	    is_address(c.argv[4], END) && strcmp(c.argv[5], "/x") == 0 &&
	    strcmp(after(c.argv, "--bus"), "2") == 0 &&
	    strcmp(after(c.argv, "--address"), "5") == 0);
	SMLM_CHECK(unit, picotool_read_rows(&c, &device, UNITS - 1, 1, "/x") &&
	    is_address(c.argv[3], END - ERASE_BYTES) &&
	    is_address(c.argv[4], END));
	SMLM_CHECK(unit, picotool_erase_rows(&c, &device, UNITS - 1) &&
	    strcmp(c.argv[1], "erase") == 0 &&
	    is_address(c.argv[3], END - ERASE_BYTES) &&
	    is_address(c.argv[4], END));
	SMLM_CHECK(unit, picotool_erase_rows(&c, &device, 0) &&
	    is_address(c.argv[3], FROM) &&
	    is_address(c.argv[4], FROM + ERASE_BYTES));

	for (size_t i = 0; i < sizeof(past) / sizeof(past[0]); i++)
		SMLM_CHECK(unit, !picotool_read_rows(&c, &device,
		    past[i].first, past[i].count, "/x"));
	SMLM_CHECK(unit, !picotool_erase_rows(&c, &device, UNITS));
	SMLM_CHECK(unit, !picotool_erase_rows(&c, &device, UINT32_MAX));
	memset(path, 'x', sizeof(path) - 1);
	path[sizeof(path) - 1] = '\0';
	SMLM_CHECK(unit, !picotool_read_rows(&c, &device, 0, UNITS, path));
	for (size_t i = 0; i < 2; i++) {
		device.product = (uint16_t)products[i];
		SMLM_CHECK(unit, !picotool_read_rows(&c, &device, 0, 1, "/x"));
		SMLM_CHECK(unit, !picotool_erase_rows(&c, &device, 0));
	}
}

static const smlm_unit_case_t	cases[] = {
	SMLM_UNIT_CASE(test_load),
	SMLM_UNIT_CASE(test_load_from_loader),
	SMLM_UNIT_CASE(test_rp2350),
	SMLM_UNIT_CASE(test_stop),
	SMLM_UNIT_CASE(test_cut_writes),
	SMLM_UNIT_CASE(test_cut_stop),
	SMLM_UNIT_CASE(test_hung_request),
	SMLM_UNIT_CASE(test_board_gone),
	SMLM_UNIT_CASE(test_several),
	SMLM_UNIT_CASE(test_named),
	SMLM_UNIT_CASE(test_two_commands),
	SMLM_UNIT_CASE(test_held),
	SMLM_UNIT_CASE(test_two_loaders),
	SMLM_UNIT_CASE(test_no_lock),
	SMLM_UNIT_CASE(test_locks),
	SMLM_UNIT_CASE(test_held_words),
	SMLM_UNIT_CASE(test_false_name),
	SMLM_UNIT_CASE(test_changed_while_asked),
	SMLM_UNIT_CASE(test_unheard),
	SMLM_UNIT_CASE(test_others_come),
	SMLM_UNIT_CASE(test_another_board),
	SMLM_UNIT_CASE(test_no_choice),
	SMLM_UNIT_CASE(test_foreign_board),
	SMLM_UNIT_CASE(test_other_format),
	SMLM_UNIT_CASE(test_no_picotool),
	SMLM_UNIT_CASE(test_interrupted),
	SMLM_UNIT_CASE(test_left_running),
	SMLM_UNIT_CASE(test_stay_faults),
	SMLM_UNIT_CASE(test_restarted_returns),
	SMLM_UNIT_CASE(test_spawned_faults),
	SMLM_UNIT_CASE(test_stay_texts),
	SMLM_UNIT_CASE(test_unplugged),
	SMLM_UNIT_CASE(test_reset),
	SMLM_UNIT_CASE(test_garbled_report),
	SMLM_UNIT_CASE(test_reports),
	SMLM_UNIT_CASE(test_given_heap),
	SMLM_UNIT_CASE(test_damaged_heap),
	SMLM_UNIT_CASE(test_back_in_loader),
	SMLM_UNIT_CASE(test_found_words),
	SMLM_UNIT_CASE(test_command_names),
	SMLM_UNIT_CASE(test_command_ranges),
	SMLM_UNIT_CASE(test_rows_commands),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
