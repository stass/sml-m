/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The program that carries smlm's lines to the watch over Bluetooth, as smlm has
 * it: started from an argument list, with one end of a pair of sockets for its
 * standard input and output.  What it writes is what the watch says, untrusted as
 * a serial port's bytes are.  It ends once the other end is closed.
 */

#ifndef SMLM_WATCH_PORT_H
#define SMLM_WATCH_PORT_H

#include <sys/types.h>

#include <stdbool.h>

#include "watch_end.h"

/* One run of it: pid is 0 before and after, and fd, smlm's end, is then -1. */
typedef struct watch_port watch_port_t;

struct watch_port {
	pid_t		pid;
	int		fd;
	watch_end_t	end;
};

/* Starts argv, found as tool_run() finds a program; false when it does not start. */
bool	watch_port_open(watch_port_t *w, char *const argv[]);

/*
 * Closes smlm's end and waits for the program's own, which end then has.  One that
 * goes on for longer than a second is killed.
 */
void	watch_port_close(watch_port_t *w);

#endif /* !SMLM_WATCH_PORT_H */
