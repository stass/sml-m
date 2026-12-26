/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What apps ask of a board's radio, as test data: the bindings of its two
 * kinds, and boards of them with what a check must answer.
 */

#ifndef SMLM_BLUETOOTH_BINDINGS_H
#define	SMLM_BLUETOOTH_BINDINGS_H

#include <stddef.h>
#include <stdint.h>

#include "smlm_bluetooth.h"
#include "smlm_kind_Bluetooth_advertisement.h"
#include "smlm_kind_Bluetooth_characteristic.h"
#include "smlm_kinds.h"

/* The most parameters of a kind of the radio and the most bytes of its strings. */
enum {
	SMLM_STATED_VALUES = SMLM_KINDS_PARAMETERS_Bluetooth_characteristic,
	SMLM_STATED_BYTES = SMLM_BLUETOOTH_LIST_BYTES +
	    SMLM_BLUETOOTH_NAME_BYTES + SMLM_BLUETOOTH_IDENTIFIER_BYTES
};
static_assert(SMLM_KINDS_PARAMETERS_Bluetooth_advertisement <=
    SMLM_STATED_VALUES);

/* A parameter's value; of a string, its length and its bytes. */
typedef struct {
	int64_t		 number;
	const uint8_t	*bytes;		/* null for a number and for no bytes */
} smlm_stated_value_t;

typedef struct {
	uint32_t	kind;		/* its place in the table of kinds */
	uint32_t	app;		/* from 0, in the order of the loads */
	uint32_t	policy;		/* 1 for policy's, 0 for a request */
	uint32_t	setting;	/* 0 or 1 */
	smlm_stated_value_t values[SMLM_STATED_VALUES];
} smlm_stated_binding_t;

/* A row of the table that a phone finds, and the binding that it is of. */
typedef struct {
	smlm_bluetooth_row_kind_t	kind;
	uint32_t			binding;
} smlm_stated_row_t;

/*
 * The bindings of a board, in the order of the loads and within an app of its
 * needs, the last app being the one that is judged; the number of the rule by
 * which the check refuses it, or 0; the binding that it names; and the rows of the
 * table that the bindings make.
 */
typedef struct {
	const char	*name;
	const smlm_stated_binding_t *bindings;
	uint32_t	 count;
	uint32_t	 apps;
	uint32_t	 rule;
	uint32_t	 binding;
	const smlm_stated_row_t *rows;		/* null for none */
	uint32_t	 row_count;
} smlm_bluetooth_board_t;

/*
 * Lays the values out as a driver is handed them, the strings one behind
 * another, and returns the bytes of these.
 */
uint32_t	smlm_stated_lay(const smlm_stated_binding_t *stated,
		    int64_t values[static SMLM_STATED_VALUES],
		    uint8_t strings[static SMLM_STATED_BYTES]);

#endif /* !SMLM_BLUETOOTH_BINDINGS_H */
