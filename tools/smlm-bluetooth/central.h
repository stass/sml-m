/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The radio of watch_link.h over macOS's Bluetooth framework, which is called
 * through the C interface of the Objective-C runtime.  The system calls back on
 * the thread that runs the main queue, and everything here is called there.
 */

#ifndef SMLM_CENTRAL_H
#define SMLM_CENTRAL_H

#include <objc/runtime.h>

#include "watch_link.h"

/*
 * Starts to look for the watch.  What it says is written to the descriptor to, and
 * end is called once with why the work is over.  One call for a process, whose
 * framework it is that has CBCentralManager.
 */
void	central_begin(int to, void (*end)(watch_end_t end));

/* What smlm sent, none being its end. */
void	central_input(const uint8_t *bytes, size_t count);

/* To be called several times a second. */
void	central_tick(void);

/* A method that the framework calls, or one of a class of its own that is called. */
typedef struct central_method central_method_t;

struct central_method {
	const char	*of;		/* the protocol or the class */
	const char	*name;
	const char	*types;		/* the arguments, of a protocol's */
	IMP		 code;
};

/* All of both, each ended by a row without a name; for the tests. */
extern const central_method_t	central_answers[];
extern const central_method_t	central_calls[];

#endif /* !SMLM_CENTRAL_H */
