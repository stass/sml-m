/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Programs for the collector, made from bytes.  Any bytes at all give a
 * program, so a fuzzing engine that changes the bytes changes what a running
 * process allocates, keeps and drops, not whether it runs.
 *
 * A well typed program is always admitted.  Every slot in it that may hold a
 * reference has a type of its own, a shape, and is null or names an object of
 * that shape; every reference field has a type too; what lives in a region is
 * kept apart from what lives in the heap; and no instruction reads the number
 * of a reference.  So what it computes does not depend on where its objects
 * lie, nor on when they are collected.
 *
 * A hostile program is such a program with faults put in at places the bytes
 * name: slots that hold any word, any instruction, root maps, shapes and
 * constants with other bits.  Admission accepts most; the runner
 * writes NOPs over an instruction that admission refuses and asks again.
 */

#ifndef COLLECTOR_PROGRAM_H
#define COLLECTOR_PROGRAM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The shapes of every program, in the order of its table. */
typedef enum collector_type {
	TYPE_CLOSURE,	/* of FUNCTION_CLOSURE; a pair and a scalar */
	TYPE_PAIR,	/* a scalar and the next pair */
	TYPE_TREE,	/* a tree, a scalar and a tree */
	TYPE_BOX,	/* an array, a string, a vector and a cell */
	TYPE_CELL,	/* a mutable pair */
	TYPE_WIDE,	/* a mutable object of several chunks */
	TYPE_ARRAY,	/* of pairs */
	TYPE_RUNS,	/* an array of a scalar, a tree and a scalar */
	TYPE_SPARSE,	/* an array whose element has one reference in twelve */
	TYPE_BYTES,	/* the arrays without a reference */
	TYPE_HALVES,
	TYPE_WORDS,
	TYPE_REALS,
	TYPE_UNITS,
	TYPE_VECTOR,	/* the vectors of arrays above */
	TYPE_VECTOR_RUNS,
	TYPE_VECTOR_BYTES,
	TYPE_CALLBACK,	/* the closure of FUNCTION_CALLBACK, a constant */
	TYPE_SHAPES,
	TYPE_STRING = TYPE_SHAPES,	/* a byte or a bit string, or a loan */
	TYPES,
	TYPE_SCALAR = TYPES,
} collector_type_t;

/* The functions with a part of their own. */
enum { FUNCTION_MAIN, FUNCTION_CLOSURE, FUNCTION_CALLBACK, FUNCTION_OTHERS,
    FUNCTIONS_MOST = 6 };

/* The slots of a frame. */
enum {
	/* The parameters: the slots of the first six types, and calls left. */
	PARAMETER_TYPES = 6,
	SLOT_CALLS = PARAMETER_TYPES,
	PARAMETERS,
	/* A reference to the heap or a constant for each type, then one that
	   may name an object of an open region. */
	SLOT_REGION = TYPES + 1,
	/* Views: owner, first bit, bits. */
	SLOT_VIEW = SLOT_REGION + TYPES,
	SLOT_REGION_VIEW = SLOT_VIEW + 3,
	SLOT_SCALARS = SLOT_REGION_VIEW + 3,
	SCALARS = 8,
	SLOT_COUNTERS = SLOT_SCALARS + SCALARS,
	COUNTERS = 3,
	SLOT_WORK = SLOT_COUNTERS + COUNTERS,
	WORK = 40,
	SLOT_CALL = SLOT_WORK + WORK,
	/* The least frame.  A function may have spare slots behind it, and then
	   its calls lie at or above SLOT_CALL. */
	COLLECTOR_FRAME = SLOT_CALL + 1 + PARAMETERS,
	COLLECTOR_FRAME_MOST = 256,
	ROOT_WINDOWS = COLLECTOR_FRAME_MOST / 32,
};

/* The slot of a type: in the heap's row or in the regions'. */
static inline uint32_t
collector_slot(collector_type_t type, bool region)
{
	if (region)
		return (SLOT_REGION + type);
	return (type < PARAMETER_TYPES ? type : type + 1);
}

/*
 * For a function that checks what a run left: a fuzzing engine is told nothing
 * of its branches, which say nothing new and would take most of its time.
 */
#define	COLLECTOR_CHECK	__attribute__((no_sanitize("coverage")))

#define	COLLECTOR_CODE_BYTES	8192
#define	COLLECTOR_MAPS		512
#define	COLLECTOR_SHAPE_BYTES	(4 + 8 * TYPE_SHAPES + 4 * 8)
#define	COLLECTOR_CONSTANT_WORDS	35

typedef struct collector_program collector_program_t;

struct collector_program {
	uint8_t		table[4 * FUNCTIONS_MOST];
	uint8_t		code[COLLECTOR_CODE_BYTES];
	uint8_t		shapes[COLLECTOR_SHAPE_BYTES];
	uint8_t		constants[4 * COLLECTOR_CONSTANT_WORDS];
	uint8_t		root_maps[8 * ROOT_WINDOWS * COLLECTOR_MAPS];
	size_t		table_bytes;
	size_t		code_bytes;
	size_t		root_maps_bytes;
	uint32_t	entries[FUNCTIONS_MOST];
	uint32_t	frames[FUNCTIONS_MOST];		/* in slots */
	/* The slots of each shape of the table, which are collector_slots() but in
	   a hostile program. */
	uint32_t	slots[TYPE_SHAPES];
	/* By function and slot: whether the function gives it a reference. */
	bool		references[FUNCTIONS_MOST][COLLECTOR_FRAME];
	/* The same of the scalar slots. */
	bool		scalars[FUNCTIONS_MOST][COLLECTOR_FRAME];
	uint32_t	functions;
	bool		hostile;
	bool		lends;
};

/*
 * Makes the program of the size bytes at bytes in *program, hostile or not,
 * with takes from the bus of the sample devices where lends is set.
 */
void	collector_program_make(collector_program_t *program,
	    const uint8_t *bytes, size_t size, bool hostile, bool lends);

/* The payload words of a well typed program's object with a fixed payload, the
   slots of an array's element, or 0 for a packed one. */
uint32_t	collector_slots(collector_type_t type);

/* The array whose elements a vector has, and any other type itself. */
collector_type_t	collector_stated_by(collector_type_t type);

/* Whether an object of the type is an array or a vector. */
bool	collector_is_array(collector_type_t type);

/* The type of payload word index of an object of a type of the table. */
collector_type_t	collector_field(collector_type_t type, uint32_t index);

#endif
