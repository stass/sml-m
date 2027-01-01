/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A snapshot's bytes written and read by a test, apart from src/store.c and its tables:
 * a check of 4 bytes over all that follow it, the format 1 in 2, the bytes of the entries
 * in 2, the turn in 4, and entries of a key in 8, a kind in 1, a length in 1 and a value.
 */

#ifndef STORE_BYTES_H
#define	STORE_BYTES_H

#include <stdbool.h>
#include <stdint.h>

#include "store.h"

/* The most entries that a slot has room for, each of a value of no bytes. */
#define	STORE_BYTES_ENTRIES	24

typedef struct store_entry {
	uint64_t	 key;
	const uint8_t	*value;		/* where it lies in the slot */
	uint32_t	 kind;
	uint32_t	 length;
} store_entry_t;

typedef struct store_content {
	store_entry_t	entries[STORE_BYTES_ENTRIES];
	uint32_t	count;
	uint32_t	turn;
} store_content_t;

/* Makes slot's check that of its other bytes. */
void	store_bytes_seal(smlm_store_slot_t *slot);

/* A snapshot without an entry, and then entries behind one another, which must have room. */
void	store_bytes_begin(smlm_store_slot_t *slot, uint32_t turn);
void	store_bytes_add(smlm_store_slot_t *slot, const store_entry_t *entry);

/* Whether slot is whole, and what it holds then; a slot that is not whole holds nothing. */
bool	store_bytes_read(const smlm_store_slot_t *slot, store_content_t *content);

#endif /* !STORE_BYTES_H */
