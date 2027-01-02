/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The runners' STORE: a board's own entries of kept values (ports/store/store_devices.h)
 * over a range in memory, which a run may take from a file and leave there for the next
 * one, as a board keeps it between two starts.  An erase makes every bit of a unit one
 * and a write makes bits zero, so a write into a slot that no erase came before shows.
 *
 * Each call is printed as runner_devices.h states.
 */

#ifndef SMLM_RUNNER_STORE_H
#define SMLM_RUNNER_STORE_H

#include <stdbool.h>
#include <stdint.h>

#include "runner_devices.h"
#include "smlmicro.h"

/* The entries; their kinds are the release's rows, and their unit is the caller's to state. */
extern const smlm_device_t	runner_store[RUNNER_STORE_ENTRIES];

/* A board's check of what it keeps, for the unit of both. */
smlm_unit_check_t		runner_store_check;

/*
 * Takes the range from the file at path, and has it written there by
 * runner_store_close(); one that is absent is an erased range.  Without a call the range
 * is erased, and gone with the run.  False where the file is none that was written here.
 */
bool	runner_store_open(const char *path);

/* A start: no value, with a clock of hz ticks a second. */
void	runner_store_begin(uint32_t hz);

/*
 * The holder of the value at a place, in the order of the image's needs.  False where a
 * board keeps no such number of values.
 */
bool	runner_store_hold(uint32_t place, const runner_device_state_t *held);

/* Carries out what the store asks for at the instant now: a start's reads, then saves. */
void	runner_store_turn(uint64_t now);

/* Saves what is owed, however long that waits.  False where the file is not written. */
bool	runner_store_close(void);

#endif /* !SMLM_RUNNER_STORE_H */
