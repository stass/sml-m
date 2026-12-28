/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * smlm-bluetooth: carries the lines between smlm and a Bangle.js 2 over Bluetooth.
 * smlm starts it.  What it reads goes to the watch, what it writes is what the watch
 * says and nothing else, and its exit status is a watch_end_t.
 */

#include <dispatch/dispatch.h>

#include <errno.h>
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>

#include "central.h"

#define	TICK_MS	50

static void
end(watch_end_t why)
{
	exit((int)why);
}

static void
on_input(void *context)
{
	uint8_t bytes[1024];
	const ssize_t count = read(STDIN_FILENO, bytes, sizeof(bytes));

	(void)context;
	if (count >= 0 || (errno != EINTR && errno != EAGAIN))
		central_input(bytes, count > 0 ? (size_t)count : 0);
}

static void
on_tick(void *context)
{
	(void)context;
	central_tick();
}

int
main(void)
{
	const dispatch_queue_t queue = dispatch_get_main_queue();
	const dispatch_source_t input = dispatch_source_create(
	    DISPATCH_SOURCE_TYPE_READ, STDIN_FILENO, 0, queue);
	const dispatch_source_t ticks = dispatch_source_create(
	    DISPATCH_SOURCE_TYPE_TIMER, 0, 0, queue);

	/* That smlm left is told by its side of the input. */
	(void)signal(SIGPIPE, SIG_IGN);
	central_begin(STDOUT_FILENO, end);
	dispatch_source_set_event_handler_f(input, on_input);
	dispatch_source_set_event_handler_f(ticks, on_tick);
	dispatch_source_set_timer(ticks, DISPATCH_TIME_NOW,
	    TICK_MS * NSEC_PER_MSEC, TICK_MS * NSEC_PER_MSEC / 5);
	dispatch_resume(input);
	dispatch_resume(ticks);
	dispatch_main();
}
