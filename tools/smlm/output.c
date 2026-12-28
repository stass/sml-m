/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Words on a stream that may take nothing for a while (output.h). */

#define	_XOPEN_SOURCE	700

#include <errno.h>
#include <poll.h>
#include <time.h>
#include <unistd.h>

#include "output.h"

enum {
	/* How soon an interrupt that came just ahead of a wait is seen. */
	WAIT_MS = 100,
	/*
	 * What a pipe that says it has room takes without a wait: the least that
	 * POSIX has for PIPE_BUF.
	 */
	PIECE = 512,
};

static int64_t
clock_ms(void)
{
	struct timespec t;

	(void)clock_gettime(CLOCK_MONOTONIC, &t);
	return ((int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

/*
 * Whether fd takes bytes now or after a wait; false once nobody reads it, or the
 * interrupt has come and it takes none.
 */
static bool
has_room(int fd, int (*interrupted)(void))
{
	struct pollfd p = { .fd = fd, .events = POLLOUT };
	int ready;

	for (;;) {
#ifndef SMLM_OUTPUT_SEED_DROPS
		const bool over = interrupted() != 0;
#else
		/* Seeded fault: what is not taken at once is dropped. */
		const bool over = interrupted() != 0 || true;
#endif

		ready = poll(&p, 1, over ? 0 : WAIT_MS);
		if (ready > 0)
			return ((p.revents & (POLLERR | POLLHUP)) == 0);
		/* What cannot be waited for is written to as it is. */
		if (ready == -1 && errno != EINTR)
			return (true);
		if (over && ready == 0)
			return (false);
	}
}

int64_t
output_now_ms(const output_t *output)
{
#ifdef SMLM_OUTPUT_SEED_CLOCK_RUNS
	/* Seeded fault: a paused terminal ends a wait for the board. */
	(void)output;
	return (clock_ms());
#else
	return (clock_ms() - output->held_ms);
#endif
}

void
output_write(output_t *output, int fd, const char *bytes, size_t count,
    int (*interrupted)(void))
{
	const int64_t began = clock_ms();
	ssize_t wrote;

	while (count > 0 && has_room(fd, interrupted)) {
		wrote = write(fd, bytes, count < PIECE ? count : PIECE);
		if (wrote >= 0) {
			bytes += wrote;
			count -= (size_t)wrote;
		} else if (errno != EINTR && errno != EAGAIN) {
			break;
		}
	}
	output->held_ms += clock_ms() - began;
}
