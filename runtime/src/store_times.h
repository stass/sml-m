/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * When a save of kept values begins.  One is owed from the first change behind the last
 * save.  It is due once nothing has changed for SMLM_STORE_REST_MS, at the latest
 * SMLM_STORE_LATEST_MS after that first change, and not before the allowance holds a
 * write.
 *
 * The allowance is a count of writes: SMLM_STORE_ALLOWANCE at a start and at the most,
 * one more for each pace, one less for each write that begins.  It is kept as the instant
 * at which it will be full again, which each write puts off by a pace.
 *
 * Instants and spans are in ticks of the engine's clock, which starts anew with the
 * power.  Freestanding, with no static state.
 */

#ifndef SMLM_STORE_TIMES_H
#define	SMLM_STORE_TIMES_H

#include <stdbool.h>
#include <stdint.h>

typedef struct smlm_store_times {
	uint64_t	first_change;	/* of those that are not saved */
	uint64_t	last_change;
	uint64_t	full_at;	/* of the allowance */
	uint64_t	rest;
	uint64_t	latest;
	uint64_t	pace;		/* 0: writes are not counted */
	bool		owed;
	bool		waited;		/* a write began that had waited for the allowance */
} smlm_store_times_t;

/* A start, with a clock of hz ticks a second and pace_ms milliseconds to a write. */
smlm_store_times_t	smlm_store_times_begin(uint32_t hz, uint32_t pace_ms);

/* A value has changed. */
void	smlm_store_times_changed(smlm_store_times_t *times, uint64_t now);

/* When a save is due, which may be past; SMLM_NEVER where none is owed. */
uint64_t	smlm_store_times_due(const smlm_store_times_t *times);

/* The write of the save begins: it is charged, and owes nothing more. */
void	smlm_store_times_write(smlm_store_times_t *times, uint64_t now);

#endif /* !SMLM_STORE_TIMES_H */
