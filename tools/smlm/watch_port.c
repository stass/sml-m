/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The program that reaches the watch (watch_port.h). */

#define	_XOPEN_SOURCE	700

#include <sys/socket.h>
#include <sys/wait.h>

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <unistd.h>

#include "tool_run.h"
#include "watch_port.h"

/* How often the program is asked whether it has ended, and for how long. */
enum {
	LOOKS = 100,
	LOOK_MS = 10,
};

bool
watch_port_open(watch_port_t *w, char *const argv[])
{
	int ends[2];
	bool open;

	*w = (watch_port_t){ .fd = -1, .end = WATCH_END_FAILED };
	if (socketpair(AF_UNIX, SOCK_STREAM, 0, ends) == -1)
		return (false);
	open = fcntl(ends[0], F_SETFD, FD_CLOEXEC) != -1 &&
	    fcntl(ends[1], F_SETFD, FD_CLOEXEC) != -1 &&
	    fcntl(ends[0], F_SETFL, O_NONBLOCK) != -1 &&
	    tool_start(&w->pid, argv, ends[1], ends[1]) == 0;
	(void)close(ends[1]);
	if (open) {
		w->fd = ends[0];
	} else {
		w->pid = 0;
		(void)close(ends[0]);
	}
	return (open);
}

/*
 * By the status.  macOS ends a program by SIGABRT that asks for Bluetooth under an
 * application that does not say what for.
 */
static watch_end_t
end_of(int status)
{
	if (WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT)
		return (WATCH_END_REFUSED);
	if (!WIFEXITED(status))
		return (WATCH_END_FAILED);
	switch (WEXITSTATUS(status)) {
	case WATCH_END_CLOSED:
	case WATCH_END_REFUSED:
	case WATCH_END_OFF:
	case WATCH_END_NONE:
	case WATCH_END_SEVERAL:
	case WATCH_END_GONE:
		return ((watch_end_t)WEXITSTATUS(status));
	}
	return (WATCH_END_FAILED);
}

void
watch_port_close(watch_port_t *w)
{
	pid_t ended = 0;
	int status = 0;

	if (w->pid == 0)
		return;
	(void)close(w->fd);
	for (int i = 0; i < LOOKS && ended == 0; i++) {
		ended = waitpid(w->pid, &status, WNOHANG);
		if (ended == 0)
			(void)poll(NULL, 0, LOOK_MS);
	}
	if (ended == 0) {
		(void)kill(w->pid, SIGKILL);
		do
			ended = waitpid(w->pid, &status, 0);
		while (ended == -1 && errno == EINTR);
	}
	w->end = ended == w->pid ? end_of(status) : WATCH_END_FAILED;
	w->pid = 0;
	w->fd = -1;
}
