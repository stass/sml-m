/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <string.h>

#include "assembly.h"
#include "collector_program.h"
#include "sample_devices.h"
#include "smlm_image.h"
#include "smlm_isa.h"

/* The program being made, and the bytes that are left to decide by. */
typedef struct maker maker_t;

struct maker {
	smlm_asm_t		 code;
	collector_program_t	*program;
	const uint8_t		*bytes;
	size_t			 left;
	size_t			 kept;		/* for the tables */
	uint32_t		 function;
	/* The regions that the function has open at this place. */
	uint32_t		 regions;
	uint32_t		 loops;
	uint32_t		 nested;
	/* One statement in so many is a hostile program's fault. */
	uint32_t		 rate;
	/* Where a hostile program's branch may go. */
	smlm_label_t		 place;
	/* The PCs with a root map, and the work slots that it lists too. */
	struct {
		uint32_t	pc;
		uint32_t	function;
		uint64_t	work;
	}			 maps[COLLECTOR_MAPS];
	uint32_t		 map_count;
};

/* The most regions and blocks one function nests. */
#define	REGIONS_MOST	3
#define	NESTED_MOST	4
/* What one statement takes at most, but for the blocks in it. */
#define	STATEMENT_BYTES	512
#define	STATEMENT_LABELS	8
/* What the end of a function takes at most, and its beginning. */
#define	FUNCTION_BYTES		400
#define	FUNCTION_LABELS		2

#define	COUNT(array)	(sizeof(array) / sizeof((array)[0]))
#define	SHAPE(type)	(SMLM_IMAGE_BUILTIN_SHAPES + (uint32_t)(type))

static void	block(maker_t *m, uint32_t statements);
static void	statement(maker_t *m);

static uint32_t
next(maker_t *m)
{
	if (m->left == 0)
		return (0);
	m->left--;
	return (*m->bytes++);
}

/* ------------------------------------------------------------- types */

typedef struct {
	uint8_t	kind;
	uint8_t	width;
	uint8_t	slots;
	uint8_t	bitmap;		/* the first word of its bitmap */
	uint8_t	link;
} shape_t;

#define	KIND(name)	SMLM_IMAGE_SHAPE_KIND_##name
#define	WIDE_SLOTS	40
/* The most slots of an array's element. */
#define	ELEMENT_SLOTS	12

static const shape_t shapes[TYPE_SHAPES] = {
	[TYPE_CLOSURE] = { KIND(CLOSURE), 0, 2, 1, FUNCTION_CLOSURE },
	[TYPE_PAIR] = { KIND(CONSTRUCTOR), 0, 2, 2, 1 },
	[TYPE_TREE] = { KIND(CONSTRUCTOR), 0, 3, 3, 1 },
	[TYPE_BOX] = { KIND(CONSTRUCTOR), 0, 4, 4, 2 },
	[TYPE_CELL] = { KIND(CELL), 0, 1, 1, 0 },
	[TYPE_WIDE] = { KIND(CELL), 0, WIDE_SLOTS, 5, 0 },
	[TYPE_ARRAY] = { KIND(ARRAY), 0, 1, 1, 0 },
	[TYPE_RUNS] = { KIND(ARRAY), 0, 3, 2, 0 },
	[TYPE_SPARSE] = { KIND(ARRAY), 0, 12, 7, 0 },
	[TYPE_BYTES] = { KIND(ARRAY), 1, 0, 0, 0 },
	[TYPE_HALVES] = { KIND(ARRAY), 2, 0, 0, 0 },
	[TYPE_WORDS] = { KIND(ARRAY), 0, 1, 0, 0 },
	[TYPE_REALS] = { KIND(ARRAY), 0, 2, 0, 0 },
	[TYPE_UNITS] = { KIND(ARRAY), 0, 0, 0, 0 },
	[TYPE_VECTOR] = { KIND(VECTOR), 0, 0, 0, 4 + TYPE_ARRAY },
	[TYPE_VECTOR_RUNS] = { KIND(VECTOR), 0, 0, 0, 4 + TYPE_RUNS },
	[TYPE_VECTOR_BYTES] = { KIND(VECTOR), 0, 0, 0, 4 + TYPE_BYTES },
	[TYPE_CALLBACK] = { KIND(CLOSURE), 0, 0, 0, FUNCTION_CALLBACK },
};

/* The wide shape has two words, with more slots of numbers between its
   references than a step of the collector crosses at once. */
static const uint32_t bitmaps[8] = { 0, 1, 2, 5, 15, 1, 3 << 6, 1 << 7 };

COLLECTOR_CHECK collector_type_t
collector_stated_by(collector_type_t type)
{
	return (shapes[type].kind == KIND(VECTOR) ?
	    (collector_type_t)(shapes[type].link - 4) : type);
}

uint32_t
collector_slots(collector_type_t type)
{
	return (shapes[collector_stated_by(type)].slots);
}

bool
collector_is_array(collector_type_t type)
{
	return (shapes[type].kind == KIND(ARRAY) ||
	    shapes[type].kind == KIND(VECTOR));
}

COLLECTOR_CHECK collector_type_t
collector_field(collector_type_t type, uint32_t index)
{
	static const collector_type_t box[] = { TYPE_ARRAY, TYPE_STRING,
	    TYPE_VECTOR, TYPE_CELL };
	const collector_type_t stated = collector_stated_by(type);
	const uint32_t slots = shapes[stated].slots;
	const uint32_t slot = slots == 0 ? 0 : index % slots;

	if (slots == 0 || (bitmaps[shapes[stated].bitmap + slot / 32] >>
	    slot % 32 & 1) == 0)
		return (TYPE_SCALAR);
	if (stated == TYPE_TREE || stated == TYPE_RUNS)
		return (TYPE_TREE);
	if (stated == TYPE_BOX)
		return (box[slot]);
	if (stated == TYPE_WIDE)
		return (slot == 0 ? TYPE_TREE : slot == 38 ? TYPE_ARRAY :
		    TYPE_CELL);
	return (TYPE_PAIR);
}

static bool
writable(collector_type_t type)
{
	return (shapes[type].kind == KIND(CELL) ||
	    shapes[type].kind == KIND(ARRAY));
}

/* ---------------------------------------------------------- constants */

/* The first words of the constants, and the bits of the two strings. */
enum { CONSTANT_PAIR = 0, CONSTANT_PAIR_LAST = 3, CONSTANT_TREE = 6,
    CONSTANT_LEAF = 10, CONSTANT_CLOSURE = 14, CONSTANT_VECTOR = 17,
    CONSTANT_BYTES = 21, CONSTANT_BITS = 27, CONSTANT_CALLBACK = 30,
    CONSTANT_VECTOR_BYTES = 31 };
#define	BYTES_BITS	128
#define	BITS_BITS	20

#define	IMAGE(word)	(UINT32_C(1) << 31 | (uint32_t)(word) * 4)
#define	HEADER(shape, words)	((uint32_t)(shape) << 16 | (words))

static const uint32_t constants[COLLECTOR_CONSTANT_WORDS] = {
	HEADER(SHAPE(TYPE_PAIR), 2), 7, IMAGE(CONSTANT_PAIR_LAST),
	HEADER(SHAPE(TYPE_PAIR), 2), 9, 0,
	HEADER(SHAPE(TYPE_TREE), 3), IMAGE(CONSTANT_LEAF), 5, 0,
	HEADER(SHAPE(TYPE_TREE), 3), 0, 6, 0,
	HEADER(SHAPE(TYPE_CLOSURE), 2), IMAGE(CONSTANT_PAIR), 11,
	HEADER(SHAPE(TYPE_VECTOR), 3), IMAGE(CONSTANT_PAIR), 0,
	    IMAGE(CONSTANT_PAIR_LAST),
	HEADER(SMLM_IMAGE_BUILTIN_SHAPE_BYTE_STRING, 5), BYTES_BITS / 8,
	    0x38261301, 0x706B574C, 0xC4A3958E, 0x2AF6E2D9,
	HEADER(SMLM_IMAGE_BUILTIN_SHAPE_BIT_STRING, 2), BITS_BITS, 0x0029B6,
	HEADER(SHAPE(TYPE_CALLBACK), 0),
	HEADER(SHAPE(TYPE_VECTOR_BYTES), 3), 7, 0x04030201, 0x00070605,
};

/* ----------------------------------------------------------- emission */

static void
put_le(uint8_t *at, uint32_t value)
{
	for (int i = 0; i < 4; i++)
		at[i] = (uint8_t)(value >> 8 * i);
}

static uint32_t
field(smlm_image_word_field_t f, uint32_t value)
{
	smlm_image_word_field_info_t info = { .shift = 0 };

	(void)smlm_image_word_field_lookup(f, &info);
	return (value << info.shift);
}

/* A slot of references, noted as one that the function's maps list. */
static uint32_t
reference(maker_t *m, uint32_t slot)
{
	m->program->references[m->function][slot] = true;
	return (slot);
}

static uint32_t
type_slot(maker_t *m, collector_type_t type, bool region)
{
	return (reference(m, collector_slot(type, region)));
}

/* A scalar slot of the bytes' choice. */
static uint32_t
scalar(maker_t *m)
{
	const uint32_t slot = SLOT_SCALARS + next(m) % SCALARS;

	m->program->scalars[m->function][slot] = true;
	return (slot);
}

/* The place, a slot of references of the region or of the heap. */
static bool
in_region(maker_t *m)
{
	return (m->regions > 0 && next(m) % 2 == 1);
}

/*
 * The next instruction can start a collection or follows a call: its place has
 * a root map, which lists the function's slots of references and these of
 * the work slots, a bit for each.
 */
static void
map_here(maker_t *m, uint64_t work)
{
	const uint32_t pc = smlm_asm_next_pc(&m->code);

	if (m->map_count > 0 && m->maps[m->map_count - 1].pc == pc)
		m->map_count--;
	m->maps[m->map_count].pc = pc;
	m->maps[m->map_count].function = m->function;
	m->maps[m->map_count++].work = work;
}

static void
load_image(maker_t *m, uint32_t slot, uint32_t word)
{
	smlm_op_li(&m->code, slot, IMAGE(word) & UINT16_MAX);
	smlm_op_lih(&m->code, slot, IMAGE(word) >> 16);
}

/* A label past what follows, taken when the slot is null or zero. */
static smlm_label_t
unless_zero(maker_t *m, uint32_t slot)
{
	const smlm_label_t past = smlm_asm_label(&m->code);

	smlm_op_jeqi(&m->code, slot, 0, past);
	return (past);
}

/* Copies a value that may go into the word of the type to a work slot. */
static void
fill(maker_t *m, uint32_t to, collector_type_t type, bool region)
{
	if (type != TYPE_SCALAR)
		smlm_op_mov(&m->code, to,
		    type_slot(m, type, region && next(m) % 2 == 1));
	else if (next(m) % 2 == 1)
		smlm_op_mov(&m->code, to, scalar(m));
	else if (m->program->hostile && next(m) % 4 == 1) {
		/* A number that reads as the header of an object. */
		smlm_op_li(&m->code, to, next(m) % 16);
		smlm_op_lih(&m->code, to, next(m) % (TYPE_SHAPES + 4));
	} else
		smlm_op_li(&m->code, to, next(m));
}

/* Moves the words loaded from an object of the type out of the work slots. */
static void
take_out(maker_t *m, uint32_t from, collector_type_t type, uint32_t index,
    uint32_t words, bool region)
{
	for (uint32_t i = 0; i < words; i++) {
		const collector_type_t t = collector_field(type, index + i);

		smlm_op_mov(&m->code, t == TYPE_SCALAR ? scalar(m) :
		    type_slot(m, t, region), from + i);
	}
}

/* --------------------------------------------------------- statements */

/* One reservation and the one to three objects that take from it. */
static void
make_objects(maker_t *m)
{
	uint32_t count = 1 + next(m) % 3, words = 0;
	collector_type_t types[3];

	for (uint32_t i = 0; i < count; i++) {
		types[i] = (collector_type_t)(next(m) % PARAMETER_TYPES);
		if (types[i] == TYPE_WIDE)
			count = i + 1;
		words += 1 + shapes[types[i]].slots;
	}
	map_here(m, 0);
	smlm_op_reserve(&m->code, words);
	for (uint32_t i = 0; i < count; i++) {
		for (uint32_t w = 0; w < shapes[types[i]].slots; w++)
			fill(m, SLOT_WORK + w, collector_field(types[i], w),
			    false);
		smlm_op_alloc(&m->code, type_slot(m, types[i], false),
		    SLOT_WORK, SHAPE(types[i]));
	}
}

static void
make_in_region(maker_t *m)
{
	const collector_type_t type =
	    (collector_type_t)(next(m) % PARAMETER_TYPES);

	if (m->regions == 0)
		return;
	for (uint32_t w = 0; w < shapes[type].slots; w++)
		fill(m, SLOT_WORK + w, collector_field(type, w),
		    !writable(type));
	smlm_op_allocr(&m->code, type_slot(m, type, true), SLOT_WORK,
	    SHAPE(type));
}

/* The type of the vectors frozen from an array, or none. */
static collector_type_t
vector_of(collector_type_t array)
{
	for (uint32_t t = TYPE_VECTOR; t < TYPE_CALLBACK; t++)
		if (collector_stated_by((collector_type_t)t) == array)
			return ((collector_type_t)t);
	return (TYPE_SCALAR);
}

/* An array of a length of the bytes' choice, frozen where they say so. */
static void
make_array(maker_t *m)
{
	const collector_type_t type =
	    (collector_type_t)(TYPE_ARRAY + next(m) % 8);
	const uint32_t elements = SLOT_WORK + 1, made = SLOT_WORK + 14;
	const collector_type_t vector = vector_of(type);
	const bool region = in_region(m);
	uint32_t length = next(m), choice = next(m), words;
	uint64_t work = 0;

	smlm_op_li(&m->code, SLOT_WORK, length < 224 ? length % 10 : length);
	words = shapes[type].width != 0 ? 1 : shapes[type].slots;
	for (uint32_t w = 0; w < words; w++) {
		const collector_type_t t = collector_field(type, w);

		fill(m, elements + w, t, false);
		if (t != TYPE_SCALAR)
			work |= UINT64_C(1) << (1 + w);
	}
	if (region && choice % 4 == 1) {
		smlm_op_tryallocrn(&m->code, type_slot(m, type, true),
		    SLOT_WORK, SHAPE(type));
		return;
	}
	if (region)
		smlm_op_allocrn(&m->code, made, SLOT_WORK, SHAPE(type));
	else {
		map_here(m, work);
		smlm_op_allocn(&m->code, made, SLOT_WORK, SHAPE(type));
	}
	if (choice % 2 == 0 && vector != TYPE_SCALAR) {
		smlm_op_freeze(&m->code, made, SHAPE(vector));
		smlm_op_mov(&m->code, type_slot(m, vector, region), made);
	} else
		smlm_op_mov(&m->code, type_slot(m, type, region), made);
}

static void
load_field(maker_t *m)
{
	const collector_type_t type =
	    (collector_type_t)(next(m) % PARAMETER_TYPES);
	const bool region = in_region(m);
	const uint32_t slot = type_slot(m, type, region);
	const uint32_t index = next(m) % shapes[type].slots;
	uint32_t words = 1 + next(m) % 3;
	smlm_label_t past;

	if (words > shapes[type].slots - index)
		words = shapes[type].slots - index;
	past = unless_zero(m, slot);
	if (words == 1)
		smlm_op_ldf(&m->code, SLOT_WORK, slot, SHAPE(type), index);
	else if (words == 2)
		smlm_op_ldf2(&m->code, SLOT_WORK, slot, SHAPE(type), index);
	else
		smlm_op_ldf3(&m->code, SLOT_WORK, slot, SHAPE(type), index);
	take_out(m, SLOT_WORK, type, index, words, region);
	smlm_asm_place(&m->code, past);
}

static void
store_field(maker_t *m)
{
	const collector_type_t type = next(m) % 2 == 0 ? TYPE_CELL : TYPE_WIDE;
	const uint32_t slot = type_slot(m, type, in_region(m));
	const uint32_t index = next(m) % shapes[type].slots;
	uint32_t words = 1 + next(m) % 3;
	smlm_label_t past;

	if (words > shapes[type].slots - index)
		words = shapes[type].slots - index;
	past = unless_zero(m, slot);
	if (collector_field(type, index) == TYPE_SCALAR && words == 1) {
		smlm_op_li(&m->code, SLOT_WORK, 1);
		smlm_op_stf(&m->code, SLOT_WORK, slot, SHAPE(type), index);
		smlm_op_addof(&m->code, scalar(m), slot, SHAPE(type), index,
		    -3);
	} else {
		for (uint32_t w = 0; w < words; w++)
			fill(m, SLOT_WORK + w, collector_field(type, index + w),
			    false);
		if (words == 1)
			smlm_op_stf(&m->code, SLOT_WORK, slot, SHAPE(type),
			    index);
		else if (words == 2)
			smlm_op_stf2(&m->code, SLOT_WORK, slot, SHAPE(type),
			    index);
		else
			smlm_op_stf3(&m->code, SLOT_WORK, slot, SHAPE(type),
			    index);
	}
	smlm_asm_place(&m->code, past);
}

/* A load or a store of an element of an array or a vector that has one. */
static void
use_element(maker_t *m)
{
	const uint32_t index = SLOT_WORK, length = SLOT_WORK + 1;
	const uint32_t value = SLOT_WORK + 2;
	const collector_type_t type =
	    (collector_type_t)(TYPE_ARRAY + next(m) % 11);
	const bool region = in_region(m), narrow = next(m) % 2 == 1;
	const bool store = writable(type) && next(m) % 2 == 1;
	const uint32_t slot = type_slot(m, type, region);
	const uint32_t slots = collector_slots(type);
	const uint32_t width = shapes[collector_stated_by(type)].width;
	const uint32_t words = width != 0 ? 1 : slots;
	smlm_label_t none, null;

	null = unless_zero(m, slot);
	smlm_op_len(&m->code, length, slot, SHAPE(type));
	none = unless_zero(m, length);
	smlm_op_li(&m->code, index, next(m));
	smlm_op_remu(&m->code, index, length);
	if (store) {
		for (uint32_t w = 0; w < words; w++)
			fill(m, value + w, collector_field(type, w), false);
		if (narrow && width == 1)
			smlm_op_steb(&m->code, value, slot, SHAPE(type), index);
		else if (narrow && width == 2)
			smlm_op_steh(&m->code, value, slot, SHAPE(type), index,
			    0);
		else if (narrow && slots == 1)
			smlm_op_stew(&m->code, value, slot, SHAPE(type), index);
		else if (narrow && slots == 2)
			smlm_op_sted(&m->code, value, slot, SHAPE(type), index);
		else
			smlm_op_ste(&m->code, words == 0 ? 0 : value, slot,
			    SHAPE(type), index);
	} else {
		if (narrow && width == 1)
			smlm_op_ldeb(&m->code, value, slot, SHAPE(type), index);
		else if (narrow && width == 2)
			smlm_op_ldehs(&m->code, value, slot, SHAPE(type), index,
			    0);
		else if (narrow && slots == 1)
			smlm_op_ldew(&m->code, value, slot, SHAPE(type), index);
		else if (narrow && slots == 2)
			smlm_op_lded(&m->code, value, slot, SHAPE(type), index);
		else
			smlm_op_lde(&m->code, words == 0 ? 0 : value, slot,
			    SHAPE(type), index);
		take_out(m, value, type, 0, words, region);
	}
	smlm_asm_place(&m->code, none);
	smlm_asm_place(&m->code, null);
}

/* The view's first slot; its owner is a reference. */
static uint32_t
view(maker_t *m, bool region)
{
	return (reference(m, region ? SLOT_REGION_VIEW : SLOT_VIEW));
}

/* Ends a build, whose value becomes the view and where asked the string. */
static void
seal(maker_t *m, bool region)
{
	const uint32_t to = view(m, region);

	smlm_op_seal(&m->code, to);
	if (next(m) % 2 == 1)
		smlm_op_mov(&m->code, type_slot(m, TYPE_STRING, region), to);
}

static void
begin_build(maker_t *m, uint32_t bits, uint32_t shape, bool region)
{
	if (region)
		smlm_op_buildr(&m->code, bits, shape);
	else {
		map_here(m, 0);
		smlm_op_build(&m->code, bits, shape);
	}
}

/* A string of at least a byte, written by integers and by zeros. */
static void
make_string(maker_t *m)
{
	const bool region = in_region(m), whole = next(m) % 2 == 0;
	const uint32_t size = next(m);
	uint32_t nested;
	/* Now and then of so many bytes that a copy takes several steps. */
	uint32_t left = !whole ? 8 + size : 8 * (1 + (size < 224 ? size % 40 :
	    size)), width;

	smlm_op_li(&m->code, SLOT_WORK, left);
	begin_build(m, SLOT_WORK, whole ? SMLM_IMAGE_BUILTIN_SHAPE_BYTE_STRING :
	    SMLM_IMAGE_BUILTIN_SHAPE_BIT_STRING, region);
	/* Nothing that makes, moves or ends an object may run in a build. */
	if (m->program->hostile && next(m) % 4 == 1) {
		nested = m->nested;
		m->nested = NESTED_MOST;
		if (next(m) % 2 == 1)
			make_in_region(m);
		else
			statement(m);
		m->nested = nested;
	}
	for (uint32_t writes = 0; writes < 4 && left > 0; writes++) {
		width = 1 + next(m) % 64;
		if (width > left)
			width = left;
		if (width > 32) {
			fill(m, SLOT_WORK, TYPE_SCALAR, false);
			fill(m, SLOT_WORK + 1, TYPE_SCALAR, false);
			smlm_op_put64(&m->code, SLOT_WORK, width - 1);
		} else {
			fill(m, SLOT_WORK, TYPE_SCALAR, false);
			smlm_op_put(&m->code, SLOT_WORK, width - 1);
		}
		left -= width;
	}
	smlm_op_li(&m->code, SLOT_WORK, left);
	smlm_op_putz(&m->code, SLOT_WORK);
	seal(m, region);
}

/* A copy of a view, whose owner the collection of its reserve may move. */
static void
copy_view(maker_t *m)
{
	const uint32_t from = view(m, in_region(m));
	const bool region = in_region(m);
	const smlm_label_t past = unless_zero(m, from);

	begin_build(m, from + 2, SMLM_IMAGE_BUILTIN_SHAPE_BIT_STRING, region);
	smlm_op_putv(&m->code, from);
	seal(m, region);
	smlm_asm_place(&m->code, past);
}

static void
read_view(maker_t *m)
{
	const uint32_t from = view(m, in_region(m));
	const uint32_t width = 1 + next(m) % 64, choice = next(m);
	const smlm_label_t past = unless_zero(m, from);
	const smlm_label_t few = smlm_asm_label(&m->code);

	smlm_op_jlti(&m->code, from + 2, width, few);
	smlm_op_ldw(&m->code, SLOT_WORK, from, width, 0);
	smlm_op_mov(&m->code, scalar(m), SLOT_WORK);
	if (choice % 2 == 1 && width > 16) {
		/* Without its first bits, and still of a byte or more. */
		smlm_op_li(&m->code, SLOT_WORK, 1 + choice % 7);
		smlm_op_add(&m->code, from + 1, SLOT_WORK);
		smlm_op_sub(&m->code, from + 2, SLOT_WORK);
	}
	smlm_asm_place(&m->code, few);
	smlm_asm_place(&m->code, past);
}

/* The first byte of the string's own bytes, through its reference alone. */
static void
read_string(maker_t *m)
{
	const uint32_t slot = type_slot(m, TYPE_STRING, in_region(m));
	const smlm_label_t past = unless_zero(m, slot);

	smlm_op_li(&m->code, SLOT_WORK, 0);
	smlm_op_ldby(&m->code, scalar(m), slot, SLOT_WORK, 0);
	smlm_asm_place(&m->code, past);
}

static void
load_constant(maker_t *m)
{
	const uint32_t choice = next(m) % 8, to = SLOT_VIEW;

	switch (choice) {
	case 0:
		load_image(m, type_slot(m, TYPE_PAIR, false), CONSTANT_PAIR);
		break;
	case 1:
		load_image(m, type_slot(m, TYPE_TREE, false), CONSTANT_TREE);
		break;
	case 2:
	case 3:
		load_image(m, type_slot(m, TYPE_CLOSURE, false),
		    CONSTANT_CLOSURE);
		break;
	case 4:
		load_image(m, type_slot(m, TYPE_VECTOR, false),
		    CONSTANT_VECTOR);
		break;
	case 5:
		load_image(m, type_slot(m, TYPE_VECTOR_BYTES, false),
		    CONSTANT_VECTOR_BYTES);
		break;
	default:
		load_image(m, view(m, false), choice == 6 ? CONSTANT_BYTES :
		    CONSTANT_BITS);
		smlm_op_li(&m->code, to + 1, 0);
		smlm_op_li(&m->code, to + 2, choice == 6 ? BYTES_BITS :
		    BITS_BITS);
		break;
	}
}

/* Drops a reference, or reads the tag of its object. */
static void
drop_or_tag(maker_t *m)
{
	const uint32_t choice = next(m);
	const bool region = in_region(m);
	smlm_label_t past;
	uint32_t slot;

	if (choice % 4 != 0) {
		smlm_op_li(&m->code, type_slot(m, (collector_type_t)
		    (choice / 4 % TYPES), region), 0);
		return;
	}
	slot = type_slot(m, (collector_type_t)(TYPE_PAIR + choice / 4 % 3),
	    region);
	past = unless_zero(m, slot);
	smlm_op_tag(&m->code, scalar(m), slot);
	smlm_asm_place(&m->code, past);
}

static void
compute(maker_t *m)
{
	const uint32_t a = SLOT_WORK, b = SLOT_WORK + 2;

	for (uint32_t w = 0; w < 4; w++)
		fill(m, a + w, TYPE_SCALAR, false);
	switch (next(m) % 8) {
	case 0:
		smlm_op_fadd(&m->code, a, b);
		break;
	case 1:
		smlm_op_fmul64(&m->code, a, b);
		break;
	case 2:
		smlm_op_i2d(&m->code, a, b);
		break;
	case 3:
		smlm_op_mul64(&m->code, a, b);
		break;
	case 4:
		smlm_op_xor(&m->code, a, b);
		break;
	case 5:
		smlm_op_shl(&m->code, a, 7);
		break;
	case 6:
		smlm_op_yield(&m->code);
		break;
	default:
		smlm_op_add(&m->code, a, b);
		break;
	}
	smlm_op_mov(&m->code, scalar(m), a);
	smlm_op_mov(&m->code, scalar(m), a + 1);
}

/* The parameters of a call in the slots from to on. */
static void
arguments(maker_t *m, uint32_t to)
{
	for (uint32_t t = 0; t < PARAMETER_TYPES; t++)
		smlm_op_mov(&m->code, to + t,
		    type_slot(m, (collector_type_t)t, false));
	smlm_op_li(&m->code, SLOT_WORK + WORK - 1, 1);
	smlm_op_mov(&m->code, to + SLOT_CALLS, SLOT_CALLS);
	smlm_op_sub(&m->code, to + SLOT_CALLS, SLOT_WORK + WORK - 1);
}

/* The slot of a call's record; every slot below it is the function's own. */
static uint32_t
call_slot(maker_t *m)
{
	return (SLOT_CALL + next(m) % (m->program->frames[m->function] -
	    COLLECTOR_FRAME + 1));
}

/* A call of one of the four forms, while the process may make one. */
static void
call(maker_t *m)
{
	const bool tail = next(m) % 8 == 1 && m->regions == 0 &&
	    m->function != FUNCTION_MAIN;
	const bool closure = next(m) % 2 == 1;
	const uint32_t callee = FUNCTION_OTHERS + next(m) %
	    (m->program->functions - FUNCTION_OTHERS);
	const uint32_t record = call_slot(m), result = record + 1;
	const smlm_label_t enough = unless_zero(m, SLOT_CALLS);
	smlm_label_t null = { .program = NULL };

	if (closure)
		null = unless_zero(m, type_slot(m, TYPE_CLOSURE, false));
	arguments(m, tail ? SLOT_WORK : result);
	if (tail && closure)
		smlm_op_tailcallc(&m->code, SLOT_WORK, PARAMETERS);
	else if (tail)
		smlm_op_tailcall(&m->code, SLOT_WORK, PARAMETERS, callee);
	else {
		if (closure)
			smlm_op_callc(&m->code, record);
		else
			smlm_op_call(&m->code, record, callee);
		map_here(m, 0);
		smlm_op_mov(&m->code, type_slot(m, TYPE_PAIR, false), result);
		smlm_op_mov(&m->code, type_slot(m, TYPE_TREE, false),
		    result + 1);
		smlm_op_mov(&m->code, scalar(m), result + 2);
	}
	if (closure)
		smlm_asm_place(&m->code, null);
	smlm_asm_place(&m->code, enough);
}

/* A take from one of two devices, whose callback sees the lent bytes. */
static void
borrow(maker_t *m)
{
	uint32_t record;

	if (!m->program->lends || m->function == FUNCTION_CALLBACK)
		return;
	record = call_slot(m);
	load_image(m, record + 1, CONSTANT_CALLBACK);
	smlm_op_li(&m->code, SLOT_WORK, next(m) % 2);
	smlm_op_open(&m->code, record, SLOT_WORK, BUS, BUS_TAKE);
	smlm_op_callc(&m->code, record);
	map_here(m, 0);
	smlm_op_close(&m->code, record, BUS, BUS_TAKE);
}

/*
 * A region around a block.  What it held is gone after it, so every slot that
 * may name an object of a region is null then.
 */
static void
region(maker_t *m)
{
	if (m->regions == REGIONS_MOST)
		return;
	smlm_op_li(&m->code, SLOT_WORK, 64 + 4 * next(m));
	smlm_op_enter(&m->code, SLOT_WORK);
	m->regions++;
	block(m, 1 + next(m) % 6);
	m->regions--;
	smlm_op_leave(&m->code);
	for (uint32_t slot = SLOT_REGION; slot < SLOT_SCALARS; slot++)
		if (slot != SLOT_VIEW &&
		    m->program->references[m->function][slot])
			smlm_op_li(&m->code, slot, 0);
}

static void
loop(maker_t *m)
{
	const uint32_t counter = SLOT_COUNTERS + m->loops;
	smlm_label_t again;

	if (m->loops == COUNTERS)
		return;
	smlm_op_li(&m->code, counter, 1 + next(m) % 24);
	again = smlm_asm_here(&m->code);
	m->loops++;
	block(m, 1 + next(m) % 5);
	m->loops--;
	smlm_op_li(&m->code, SLOT_WORK, 1);
	smlm_op_sub(&m->code, counter, SLOT_WORK);
	smlm_op_jnz(&m->code, counter, again);
}

static void
branch(maker_t *m)
{
	const smlm_label_t past = unless_zero(m, scalar(m));

	block(m, 1 + next(m) % 3);
	smlm_asm_place(&m->code, past);
}

/* ------------------------------------------------------------ faults */

/* A word that a hostile program takes for a reference, or for a number. */
static void
forge(maker_t *m, uint32_t which)
{
	const uint32_t choice = next(m), value = next(m);
	/* Mostly a slot that the maps list. */
	const uint32_t slot = which >= 192 ? which % SLOT_CALL :
	    type_slot(m, (collector_type_t)(which % TYPES), which >= 128);

	switch (choice % 8) {
	case 0:		/* a word of the block, an object's start or not */
		smlm_op_li(&m->code, slot, 4 * value);
		break;
	case 1:		/* one farther on, aligned or not */
		smlm_op_li(&m->code, slot, choice << 8 | value);
		break;
	case 2:
		load_image(m, slot, value);
		break;
	case 3:		/* no offset of the block */
		smlm_op_li(&m->code, slot, value);
		smlm_op_lih(&m->code, slot, choice << 7 | value);
		break;
	case 4:		/* the regions' objects, into the heap's slots */
		make_in_region(m);
		for (uint32_t t = 0; t < PARAMETER_TYPES; t++)
			smlm_op_mov(&m->code,
			    type_slot(m, (collector_type_t)t, false),
			    type_slot(m, (collector_type_t)t, true));
		break;
	case 5:		/* another slot's, of another type */
	case 6:
		smlm_op_mov(&m->code, slot, value < 192 ?
		    type_slot(m, (collector_type_t)(value % TYPES),
		    value >= 96) : value % SLOT_CALL);
		break;
	default:	/* an interior word of an object */
		smlm_op_li(&m->code, SLOT_WORK, 4 * (value % 16));
		smlm_op_add(&m->code, slot, SLOT_WORK);
		break;
	}
}

/* Whether the first unit behind the operands is a shape. */
static bool
names_shape(smlm_isa_trailing_t trailing)
{
	return (trailing == SMLM_ISA_TRAILING_SHAPE ||
	    trailing == SMLM_ISA_TRAILING_FIELD ||
	    trailing == SMLM_ISA_TRAILING_FIELD_ADDEND ||
	    trailing == SMLM_ISA_TRAILING_INDEXED ||
	    trailing == SMLM_ISA_TRAILING_INDEXED_ADDEND);
}

/*
 * Whether an instruction asks for something outside its process, which the
 * target does not have: a mailbox, a clock, a registration, a call of a driver.
 */
static bool
asks_outside(const smlm_isa_opcode_info_t *opcode)
{
	static const uint8_t numbers[] = { SMLM_ISA_OPCODE_SELF,
	    SMLM_ISA_OPCODE_WHEREIS, SMLM_ISA_OPCODE_DUE,
	    SMLM_ISA_OPCODE_CANCEL, SMLM_ISA_OPCODE_EXPECT,
	    SMLM_ISA_OPCODE_SLEEP, SMLM_ISA_OPCODE_CHANCE,
	    SMLM_ISA_OPCODE_LOG };

	return (opcode->trailing == SMLM_ISA_TRAILING_DESCRIPTOR ||
	    opcode->trailing == SMLM_ISA_TRAILING_OPERATION ||
	    memchr(numbers, opcode->number, sizeof(numbers)) != NULL);
}

/*
 * Any instruction that stays inside its process.  Its slots are the frame's,
 * its shape and its function are ones that exist, a branch goes to a place
 * that is an instruction's, and the rest is any number; admission says
 * whether it may stand here.
 */
static void
any_instruction(maker_t *m)
{
	const uint8_t number = (uint8_t)next(m);
	const uint32_t frame = m->program->frames[m->function];
	const uint32_t start = m->code.size;
	smlm_isa_opcode_info_t opcode = { .cost = 0 };
	smlm_isa_trailing_info_t trailing = { .bytes = 0 };

	if (!smlm_isa_opcode_lookup(number, &opcode) || asks_outside(&opcode))
		return;
	if (opcode.collection_point)
		map_here(m, next(m));
	smlm_asm_put(&m->code, number, 1);
	if (opcode.a != SMLM_ISA_OPERAND_NONE)
		smlm_asm_put(&m->code, next(m) % frame, 1);
	if (opcode.b != SMLM_ISA_OPERAND_NONE)
		smlm_asm_put(&m->code, next(m) % frame, 1);
	(void)smlm_isa_trailing_lookup(opcode.trailing, &trailing);
	if (names_shape(opcode.trailing)) {
		smlm_asm_put(&m->code, next(m) % SHAPE(TYPE_SHAPES), 2);
		trailing.bytes -= 2;
	} else if (opcode.trailing == SMLM_ISA_TRAILING_FN) {
		smlm_asm_put(&m->code, next(m) % m->program->functions, 2);
		trailing.bytes -= 2;
	} else if (opcode.trailing == SMLM_ISA_TRAILING_S ||
	    opcode.trailing == SMLM_ISA_TRAILING_COUNTED_BRANCH) {
		smlm_asm_put_delta(&m->code, m->place, start, 2);
		trailing.bytes -= 2;
	}
	for (uint32_t i = 0; i < trailing.bytes; i++)
		smlm_asm_put(&m->code, next(m), 1);
	if (opcode.number == SMLM_ISA_OPCODE_CALL ||
	    opcode.number == SMLM_ISA_OPCODE_CALLC)
		map_here(m, 0);
}

/* ------------------------------------------------------------- program */

static void
statement(maker_t *m)
{
	static void (*const plain[])(maker_t *) = { make_objects, make_objects,
	    make_objects, make_array, make_array, make_in_region, load_field,
	    store_field, use_element, use_element, make_string, copy_view,
	    read_view, read_string, load_constant, drop_or_tag, compute, call,
	    call, borrow };
	static void (*const nesting[])(maker_t *) = { region, region, loop,
	    branch };
	const uint32_t choice = next(m);

	if (m->program->hostile && next(m) % m->rate == 1) {
		if (choice % 16 == 1)
			m->place = smlm_asm_here(&m->code);
		if (choice % 4 == 0)
			any_instruction(m);
		else
			forge(m, next(m));
	} else if (choice % 5 == 0 && m->nested < NESTED_MOST) {
		m->nested++;
		nesting[choice / 5 % COUNT(nesting)](m);
		m->nested--;
	} else
		plain[choice / 5 % COUNT(plain)](m);
}

static bool
has_room(const maker_t *m)
{
	/* Blocks end behind this statement, and other functions follow. */
	const uint32_t bytes = STATEMENT_BYTES * (2 + m->nested) +
	    FUNCTION_BYTES * FUNCTIONS_MOST;
	const uint32_t labels = STATEMENT_LABELS + FUNCTION_LABELS *
	    FUNCTIONS_MOST;

	return (m->code.size + bytes < COLLECTOR_CODE_BYTES &&
	    m->code.labels + labels < SMLM_ASM_LABELS &&
	    m->code.branches + labels < SMLM_ASM_BRANCHES &&
	    m->map_count + STATEMENT_LABELS < COLLECTOR_MAPS);
}

/* Statements until as many are made, no byte is left or no room is. */
static void
block(maker_t *m, uint32_t statements)
{
	for (uint32_t i = 0; i < statements && m->left > 0 && has_room(m); i++)
		statement(m);
}

/*
 * What a function does first, once it is known what it uses: its slots of
 * references are null but for its parameters, and its scalars zero.  The one
 * that sees lent bytes has only the closure and a view in its first slots.
 */
static void
clear_slots(maker_t *m)
{
	const bool callback = m->function == FUNCTION_CALLBACK;
	const collector_program_t *p = m->program;
	uint32_t slot;

	if (callback)
		for (uint32_t i = 0; i < 3; i++)
			smlm_op_mov(&m->code, SLOT_REGION_VIEW + i, 1 + i);
	for (slot = callback || m->function == FUNCTION_MAIN ? 0 : PARAMETERS;
	    slot < SLOT_COUNTERS; slot++)
		if ((p->references[m->function][slot] ||
		    p->scalars[m->function][slot]) &&
		    !(callback && slot == SLOT_REGION_VIEW))
			smlm_op_li(&m->code, slot, 0);
	if (callback || m->function == FUNCTION_MAIN)
		smlm_op_li(&m->code, SLOT_CALLS, callback ? 2 : 12);
}

/* The slots of a frame: mostly as few as may be, else also as many as fill whole
   words of a root map, or as there may be. */
static uint32_t
frame_size(uint32_t choice)
{
	if (choice % 2 == 0)
		return (COLLECTOR_FRAME);
	if (choice % 8 == 1)
		return (128);
	return (choice % 8 == 3 ? COLLECTOR_FRAME_MOST :
	    COLLECTOR_FRAME + choice / 2);
}

static void
function(maker_t *m, uint32_t number)
{
	const smlm_label_t clear = smlm_asm_label(&m->code);
	smlm_label_t body;

	m->function = number;
	m->loops = m->nested = 0;
	/* The callback runs in the region of the loan. */
	m->regions = number == FUNCTION_CALLBACK ? 1 : 0;
	m->program->frames[number] = frame_size(next(m));
	m->program->entries[number] = smlm_asm_next_pc(&m->code);
	if (number == FUNCTION_CALLBACK)
		(void)view(m, true);
	smlm_op_jmp(&m->code, clear);
	body = smlm_asm_here(&m->code);
	m->place = body;
	block(m, number == FUNCTION_MAIN ? 8 + next(m) % 32 : 1 + next(m) % 12);
	if (number == FUNCTION_MAIN)
		smlm_op_halt(&m->code, scalar(m));
	else {
		smlm_op_mov(&m->code, SLOT_WORK,
		    type_slot(m, TYPE_PAIR, false));
		smlm_op_mov(&m->code, SLOT_WORK + 1,
		    type_slot(m, TYPE_TREE, false));
		smlm_op_mov(&m->code, SLOT_WORK + 2, scalar(m));
		smlm_op_ret(&m->code, SLOT_WORK, 3);
	}
	smlm_asm_place(&m->code, clear);
	clear_slots(m);
	smlm_op_jmp(&m->code, body);
}

/* Now and then a map lists another slot, one less, all or none of a window. */
static void
change_map(maker_t *m, uint32_t bits[ROOT_WINDOWS])
{
	const uint32_t choice = next(m), window = next(m) % ROOT_WINDOWS;

	if (choice % 8 == 1)
		bits[window] = 0;
	else if (choice % 8 == 2)
		bits[window] = UINT32_MAX;
	else if (choice % 4 == 3)
		bits[window] ^= UINT32_C(1) << choice / 8;
}

/* The root maps, a hostile program's with other bits here and there. */
static void
root_maps(maker_t *m)
{
	collector_program_t *p = m->program;
	uint32_t bits[ROOT_WINDOWS], n = 0;

	for (uint32_t i = 0; i < m->map_count; i++) {
		memset(bits, 0, sizeof(bits));
		for (uint32_t slot = 0; slot < COLLECTOR_FRAME; slot++)
			if (p->references[m->maps[i].function][slot] ||
			    (slot >= SLOT_WORK && slot < SLOT_WORK + WORK &&
			    (m->maps[i].work >> (slot - SLOT_WORK) & 1) != 0))
				bits[slot / 32] |= UINT32_C(1) << slot % 32;
		if (p->hostile)
			change_map(m, bits);
		for (uint32_t w = 0; w < ROOT_WINDOWS; w++) {
			if (bits[w] == 0)
				continue;
			put_le(p->root_maps + n,
			    field(SMLM_IMAGE_WORD_FIELD_MAP_PC, m->maps[i].pc) |
			    field(SMLM_IMAGE_WORD_FIELD_MAP_WINDOW, w));
			put_le(p->root_maps + n + 4, bits[w]);
			n += 8;
		}
	}
	p->root_maps_bytes = n;
}

static void
tables(maker_t *m, const uint32_t *constant_words)
{
	collector_program_t *p = m->program;
	uint8_t *at = p->shapes + 4;
	uint32_t word;

	put_le(p->shapes, TYPE_SHAPES);
	for (uint32_t t = 0; t < TYPE_SHAPES; t++) {
		p->slots[t] = shapes[t].slots;
		/* No constant has a shape of these. */
		if (p->hostile && (t == TYPE_BOX || t == TYPE_CELL ||
		    t == TYPE_WIDE || t == TYPE_RUNS || t == TYPE_SPARSE) &&
		    next(m) % 8 == 7)
			p->slots[t] = 1 + next(m) % (t == TYPE_WIDE ? WORK :
			    ELEMENT_SLOTS);
		put_le(at, field(SMLM_IMAGE_WORD_FIELD_KIND, shapes[t].kind) |
		    field(SMLM_IMAGE_WORD_FIELD_WIDTH, shapes[t].width) |
		    field(SMLM_IMAGE_WORD_FIELD_BITMAP_INDEX,
		    shapes[t].bitmap));
		put_le(at + 4, field(SMLM_IMAGE_WORD_FIELD_SLOTS,
		    p->slots[t]) |
		    field(SMLM_IMAGE_WORD_FIELD_LINK, shapes[t].link));
		at += 8;
	}
	for (uint32_t w = 0; w < 8; w++, at += 4) {
		word = bitmaps[w];
		if (p->hostile && w > 0 && next(m) % 16 == 15)
			word ^= UINT32_C(1) << next(m) % 32;
		put_le(at, word);
	}
	for (uint32_t w = 0; w < COLLECTOR_CONSTANT_WORDS; w++) {
		word = constant_words[w];
		if (p->hostile && next(m) % 32 == 31)
			word ^= next(m) << next(m) % 25;
		put_le(p->constants + 4 * w, word);
	}
	for (uint32_t f = 0; f < p->functions; f++)
		put_le(p->table + 4 * f,
		    field(SMLM_IMAGE_WORD_FIELD_ENTRY, p->entries[f]) |
		    field(SMLM_IMAGE_WORD_FIELD_LAST_SLOT,
		    p->frames[f] - 1));
	p->table_bytes = (size_t)4 * p->functions;
}

void
collector_program_make(collector_program_t *program, const uint8_t *bytes,
    size_t size, bool hostile, bool lends)
{
	/* Large, and one test program makes one at a time. */
	static maker_t m;

	memset(&m, 0, sizeof(m));
	memset(program, 0, sizeof(*program));
	m.program = program;
	m.bytes = bytes;
	m.kept = hostile ? size / 4 : 0;
	m.left = size - m.kept;
	program->hostile = hostile;
	program->lends = lends;
	program->functions = FUNCTION_OTHERS + 1 + next(&m) % 3;
	if (hostile)
		m.rate = 4u << next(&m) % 4;
	for (uint32_t f = 0; f < program->functions; f++)
		function(&m, f);
	program->code_bytes = smlm_asm_finish(&m.code);
	memcpy(program->code, m.code.bytes, program->code_bytes);
	/* What the functions left unread is not what the tables take. */
	m.bytes += m.left;
	m.left = m.kept / 2;
	tables(&m, constants);
	m.left += m.kept - m.kept / 2;
	root_maps(&m);
}
