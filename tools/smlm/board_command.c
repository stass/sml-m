/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * smlm run and smlm stop on this computer (board.h, board_command()): the
 * host's one lock for a board, the signals that end the command, the
 * directory for picotool's files, and the calls of board_host_t over them.
 */

#define	_XOPEN_SOURCE	700
#if defined(__APPLE__)
#define	_DARWIN_C_SOURCE	/* flock, getentropy, mkdtemp */
#elif defined(__FreeBSD__)
#define	__BSD_VISIBLE	1	/* flock, getentropy */
#else
#define	_DEFAULT_SOURCE		/* flock, getentropy */
#endif

#include <sys/types.h>
#include <sys/file.h>
#ifdef __APPLE__
#include <sys/random.h>
#endif
#include <sys/stat.h>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <poll.h>
#include <pwd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "board.h"
#include "board_ask.h"
#include "console.h"
#include "host_loop.h"
#include "output.h"
#include "watch_port.h"
#include "watch_words.h"

/*
 * The one lock for the boards of a computer, under the user's home directory:
 * whatever drives an RP2040 holds it, and each smlm that drives any board.
 */
#define	LOCK_DIRECTORY	".smlm-board"
#define	LOCK_NAME	"board-rp2040"

#define	PATH_ROOM	900

/* The longest that a port takes to take one line. */
#define	WRITE_MS	2000

/* The signals that end the command, once picotool is ended. */
static const int	ending[] = { SIGINT, SIGTERM, SIGHUP, SIGQUIT };
#define	ENDING		(sizeof(ending) / sizeof(ending[0]))

/* The signal that came, or 0. */
static volatile sig_atomic_t	caught;

/*
 * What a command holds on this computer: -1 and "" while it does not; its words' way
 * out; and smlm's exit status, once the command has ended.
 */
typedef struct computer {
	int			lock;
	int			console;
	watch_port_t		watch;
	output_t		output;
	char			directory[PATH_ROOM];
	int			status;
	struct sigaction	before[ENDING];
} computer_t;

static void
on_signal(int signo)
{
	caught = signo;
}

static int
was_interrupted(void)
{
	return (caught != 0);
}

/* ---- the calls of board_host_t ------------------------------------------ */

/*
 * Words for the person, as the calls below make them, each of which has them
 * written whole before it returns.
 */
typedef struct words {
	FILE	*to;
	char	*bytes;
	size_t	 count;
} words_t;

/* Without memory for them the words go to the stream as they are made. */
static void
begin_words(words_t *w, FILE *stream)
{
	/* Opening may set the two already, so nothing clears them behind it. */
	*w = (words_t){ 0 };
	w->to = open_memstream(&w->bytes, &w->count);
	if (w->to == NULL)
		w->to = stream;
}

static void
end_words(computer_t *c, words_t *w, FILE *stream)
{
	(void)fflush(stream);
	if (w->to == stream)
		return;
	if (fclose(w->to) == 0)
		output_write(&c->output, fileno(stream), w->bytes, w->count,
		    was_interrupted);
	free(w->bytes);
}

static bool
list_devices(void *context, usb_devices_t *out)
{
	(void)context;
	return (usb_devices_list(out));
}

static tool_end_t
run_tool(void *context, char *const argv[], unsigned seconds,
    tool_output_t *out)
{
	(void)context;
	return (tool_run(argv, seconds, was_interrupted, out));
}

static bool
console_path(void *context, const usb_device_t *device,
    char path[static USB_CONSOLE_PATH])
{
	(void)context;
	return (usb_devices_console(device, path));
}

static int
read_console(void *context, uint8_t *bytes, size_t room, int wait_ms)
{
	const computer_t *const c = context;
	const int count = console_read(c->console, bytes, room, wait_ms);

	return (count >= 0 ? count : BOARD_CONSOLE_LOST);
}

static void
close_console(void *context)
{
	computer_t *const c = context;

	(void)close(c->console);
	c->console = -1;
}

static bool
list_ports(void *context, serial_ports_t *out)
{
	(void)context;
	return (serial_ports_list(out));
}

/* The group that may open the port at path, where that is who may. */
static void
name_group(const char *path, board_port_t *out)
{
	const struct group *group;
	struct stat file;

	if (stat(path, &file) == -1 || (file.st_mode & S_IWGRP) == 0)
		return;
	group = getgrgid(file.st_gid);
	if (group != NULL)
		(void)snprintf(out->group_untrusted,
		    sizeof(out->group_untrusted), "%s",
		    group->gr_name);
}

/* Why the port at path did not open, by errno. */
static board_port_t
refusal_of(const char *path)
{
	board_port_t port = { .error = errno };

	if (port.error == EACCES)
		name_group(path, &port);
	return (port);
}

static bool
open_console(void *context, const usb_device_t *device, board_port_t *out)
{
	computer_t *const c = context;
	char path[USB_CONSOLE_PATH];

	*out = (board_port_t){ .error = 0 };
	if (!usb_devices_console(device, path))
		return (false);
	c->console = console_open(path);
	if (c->console == -1)
		*out = refusal_of(path);
	return (c->console != -1);
}

static int
open_port(void *context, const serial_port_t *port, board_port_t *out)
{
	const int fd = console_open_port(port->path_untrusted,
	    port->bridge->baud);

	(void)context;
	*out = fd == -1 ? refusal_of(port->path_untrusted) :
	    (board_port_t){ .error = 0 };
	return (fd);
}

static int
read_port(void *context, int port, uint8_t *bytes, size_t room, int wait_ms)
{
	const int count = console_read(port, bytes, room, wait_ms);

	(void)context;
	return (count >= 0 ? count : BOARD_CONSOLE_LOST);
}

static bool
write_port(void *context, int port, const uint8_t *bytes, size_t count)
{
	(void)context;
	return (console_write(port, bytes, count, WRITE_MS));
}

static bool
set_lines(void *context, int port, bool dtr, bool rts)
{
	(void)context;
	return (console_set_lines(port, dtr, rts));
}

static void
close_port(void *context, int port)
{
	computer_t *const c = context;

	if (c->watch.pid != 0 && port == c->watch.fd)
		watch_port_close(&c->watch);
	else
		(void)close(port);
}

static int
open_watch(void *context)
{
	static char name[] = "smlm-bluetooth";
	computer_t *const c = context;

	if (!watch_port_open(&c->watch, (char *const[]){ name, NULL }))
		return (-1);
	watch_say_search(stdout);
	(void)fflush(stdout);
	return (c->watch.fd);
}

static watch_end_t
watch_end(void *context)
{
	const computer_t *const c = context;

	return (c->watch.end);
}

static uint32_t
draw(void *context)
{
	uint32_t number;

	(void)context;
	return (getentropy(&number, sizeof(number)) == 0 ? number : 0);
}

static int64_t
now_ms(void *context)
{
	const computer_t *const c = context;

	return (output_now_ms(&c->output));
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
	return (was_interrupted() != 0);
}

/*
 * A pipe whose reader has left says so; a file never does.  macOS tells it only
 * of a pipe that is asked for room.
 */
static bool
is_read(void *context)
{
	struct pollfd p = { .fd = STDOUT_FILENO, .events = POLLOUT };

	(void)context;
	return (poll(&p, 1, 0) <= 0 || (p.revents & (POLLERR | POLLHUP)) == 0);
}

static int
choose(void *context, const board_outcome_t *outcome, board_watch_t *watch,
    void *watched)
{
	(void)context;
	return (board_ask(STDIN_FILENO, stdout, outcome, was_interrupted, watch,
	    watched));
}

static void
found(void *context, const smlm_slot_identity_t *identity, bool failed)
{
	words_t w;

	begin_words(&w, stdout);
	board_say_found(w.to, identity, failed);
	end_words(context, &w, stdout);
}

static void
runs(void *context, const board_program_t *program)
{
	words_t w;

	begin_words(&w, stdout);
	board_say_running(w.to, program);
	end_words(context, &w, stdout);
}

static void
says(void *context, const board_program_t *program, const smlm_slot_said_t *said,
    text_news_t news)
{
	words_t w;

	begin_words(&w, stdout);
	board_say_said(w.to, program, said, news);
	end_words(context, &w, stdout);
}

static void
fares(void *context, const board_program_t *program,
    const smlm_slot_report_t *was, const smlm_slot_report_t *report)
{
	words_t w;

	begin_words(&w, stdout);
	board_say_faults(w.to, program, was, report);
	end_words(context, &w, stdout);
}

static void
radio(void *context, const board_program_t *program,
    const smlm_slot_radio_t *heard, bool ended)
{
	words_t w;

	begin_words(&w, stdout);
	bluetooth_say(w.to, &program->bluetooth, heard, ended);
	end_words(context, &w, stdout);
}

/* How smlm exits when a command that had the board ended so. */
static int
status_of(const board_outcome_t *o)
{
	if (o->end == BOARD_RUNS || o->end == BOARD_CLEARED ||
	    o->end == BOARD_LEFT || (o->end == BOARD_PROGRAM_ENDED &&
	    !board_has_fault(&o->report)))
		return (HOST_EXIT_SUCCESS);
	return (o->changed ? HOST_EXIT_FAILED : HOST_EXIT_REFUSED);
}

static void
ended(void *context, const board_outcome_t *outcome)
{
	computer_t *const c = context;
	FILE *stream;
	words_t w;

	c->status = status_of(outcome);
	stream = c->status == HOST_EXIT_SUCCESS ? stdout : stderr;
	begin_words(&w, stream);
	board_say(w.to, outcome, SMLM_RELEASE);
	end_words(c, &w, stream);
}

/* ---- what the command holds --------------------------------------------- */

/*
 * Takes the lock, which each program started inherits with its descriptor:
 * should smlm be killed, a picotool that is still at work keeps it.
 */
static bool
take_lock(computer_t *c)
{
	const struct passwd *const user = getpwuid(getuid());
	char path[PATH_ROOM];
	int length;

	if (user == NULL)
		return (false);
	length = snprintf(path, sizeof(path), "%s/" LOCK_DIRECTORY,
	    user->pw_dir);
	if (length <= 0 || (size_t)length >= sizeof(path) ||
	    (mkdir(path, 0700) == -1 && errno != EEXIST))
		return (false);
	length = snprintf(path, sizeof(path), "%s/" LOCK_DIRECTORY "/"
	    LOCK_NAME, user->pw_dir);
	if (length <= 0 || (size_t)length >= sizeof(path))
		return (false);
	c->lock = open(path, O_RDWR | O_CREAT | O_NOFOLLOW, 0600);
	return (c->lock != -1);
}

static bool
make_directory(computer_t *c)
{
	const char *base = getenv("TMPDIR");
	int length;

	if (base == NULL || base[0] != '/')
		base = "/tmp";
	length = snprintf(c->directory, sizeof(c->directory),
	    "%s/smlm.XXXXXX", base);
	if (length > 0 && (size_t)length < sizeof(c->directory) &&
	    mkdtemp(c->directory) != NULL)
		return (true);
	c->directory[0] = '\0';
	return (false);
}

/* Removes the directory with the files in it, which are the command's own. */
static void
remove_directory(const char *directory)
{
	const struct dirent *entry;
	DIR *const d = opendir(directory);

	if (d == NULL)
		return;
	while ((entry = readdir(d)) != NULL)
		(void)unlinkat(dirfd(d), entry->d_name, 0);
	(void)closedir(d);
	(void)rmdir(directory);
}

/*
 * A reader of smlm's words that leaves must not end it with the board half
 * way, nor at its exit, so SIGPIPE is ignored to the end of smlm.  A SIGCHLD
 * that the caller had ignored would hide how picotool ended.  SIGTTOU is ignored
 * for smlmc, which writes from a process group that is not the terminal's.
 */
static void
catch_signals(computer_t *c)
{
	struct sigaction action = { .sa_handler = on_signal };

	(void)signal(SIGPIPE, SIG_IGN);
	(void)signal(SIGCHLD, SIG_DFL);
	(void)signal(SIGTTOU, SIG_IGN);
	(void)sigemptyset(&action.sa_mask);
	for (size_t i = 0; i < ENDING; i++) {
		(void)sigaction(ending[i], NULL, &c->before[i]);
		/* A signal that the caller had ignored stays ignored. */
		if (c->before[i].sa_handler != SIG_IGN)
			(void)sigaction(ending[i], &action, NULL);
	}
}

static void
release(computer_t *c)
{
	if (c->directory[0] != '\0')
		remove_directory(c->directory);
	if (c->lock != -1)
		(void)close(c->lock);
	for (size_t i = 0; i < ENDING; i++)
		(void)sigaction(ending[i], &c->before[i], NULL);
}

/* The board of this computer; false with a message when it is not had. */
static bool
hold_board(computer_t *c)
{
	if (!take_lock(c)) {
		fputs("The lock of the board, ~/" LOCK_DIRECTORY "/" LOCK_NAME
		    ", could not be opened.\n", stderr);
		return (false);
	}
	if (flock(c->lock, LOCK_EX | LOCK_NB) == -1) {
		if (errno != EWOULDBLOCK) {
			fprintf(stderr, "The lock of the board, ~/"
			    LOCK_DIRECTORY "/" LOCK_NAME ", could not be "
			    "taken: %s.\n", strerror(errno));
			return (false);
		}
		fputs("Another command is using the board, such as an smlm run "
		    "in another window. End it with Ctrl-C or wait for it, and "
		    "run this again.\n", stderr);
		return (false);
	}
	return (true);
}

/* The work on the board, with its words; smlm's exit status. */
static int
work(computer_t *c, const board_program_t *program, const char *which)
{
	const board_host_t host = {
		.context = c,
		.directory = c->directory,
		.list = list_devices,
		.tool = run_tool,
		.console_path = console_path,
		.open_console = open_console,
		.read_console = read_console,
		.close_console = close_console,
		.ports = list_ports,
		.open_port = open_port,
		.read_port = read_port,
		.write_port = write_port,
		.close_port = close_port,
		.open_watch = open_watch,
		.watch_end = watch_end,
		.set_lines = set_lines,
		.draw = draw,
		.now_ms = now_ms,
		.sleep_ms = sleep_ms,
		.interrupted = interrupted,
		.is_read = is_read,
		.choose = choose,
		.found = found,
		.runs = runs,
		.says = says,
		.fares = fares,
		.radio = radio,
		.ended = ended,
	};
	board_outcome_t *outcome;

	if (!hold_board(c))
		return (HOST_EXIT_REFUSED);
	outcome = malloc(sizeof(*outcome));
	if (outcome == NULL) {
		fputs("smlm: out of memory\n", stderr);
		return (HOST_EXIT_REFUSED);
	}
	board_write_slot(&host, program, which, outcome);
	free(outcome);
	return (c->status);
}

int
board_command(board_maker_t *make, void *context, const char *which,
    int *signo)
{
	computer_t computer = { .lock = -1, .console = -1 };
	board_program_t program = { .image = NULL };
	int status = HOST_EXIT_REFUSED;

	caught = 0;
	catch_signals(&computer);
	if (!make_directory(&computer))
		fputs("No directory for temporary files could be made. "
		    "Nothing was written.\n", stderr);
	else if (make == NULL)
		status = work(&computer, NULL, which);
	else if (make(context, computer.directory, was_interrupted, &program,
	    &status))
		status = work(&computer, &program, which);
	release(&computer);
	*signo = (int)caught;
	return (status);
}
