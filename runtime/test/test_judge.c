/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The verdict on a whole image (judge.h) and smlm_verify() by it: every forbidden
 * sample is refused by its rule and at its place, in memory that begins and ends where
 * the caller's does; with too little memory there is no verdict, and never another one;
 * and what smlm_verify() answers for what no image is.
 */

#include <stdlib.h>
#include <string.h>

#include "assembly.h"
#include "container_samples.h"
#include "forbidden_samples.h"
#include "judge.h"
#include "sample_devices.h"
#include "smlm_image.h"
#include "smlmicro.h"
#include "unit.h"
#include "vectors.h"

/* Whether the two refusals of one kind have one rule and one place. */
static bool
same_refusal(const smlm_refusal_t *a, const smlm_refusal_t *b)
{
	if (a->kind != b->kind)
		return (false);
	switch (a->kind) {
	case SMLM_REFUSAL_FORM:
		return (a->form.rule == b->form.rule &&
		    a->form.names_function == b->form.names_function &&
		    (!a->form.names_function ||
		    a->form.function.raw == b->form.function.raw));
	case SMLM_REFUSAL_SHAPE:
		return (a->shape.rule == b->shape.rule &&
		    a->shape.names_shape == b->shape.names_shape &&
		    (!a->shape.names_shape ||
		    a->shape.shape.raw == b->shape.shape.raw));
	case SMLM_REFUSAL_CONSTANT:
		return (a->constant.rule == b->constant.rule &&
		    a->constant.names_constant == b->constant.names_constant &&
		    (!a->constant.names_constant ||
		    a->constant.offset == b->constant.offset));
	case SMLM_REFUSAL_ROOT_MAP:
		return (a->root_map.rule == b->root_map.rule &&
		    a->root_map.names_entry == b->root_map.names_entry &&
		    (!a->root_map.names_entry ||
		    a->root_map.entry == b->root_map.entry));
	case SMLM_REFUSAL_INSTRUCTION:
		return (a->instruction.rule == b->instruction.rule &&
		    a->instruction.function.raw == b->instruction.function.raw &&
		    a->instruction.pc.raw == b->instruction.pc.raw);
	case SMLM_REFUSAL_QUOTA:
		return (a->quota.rule == b->quota.rule &&
		    a->quota.names_class == b->quota.names_class &&
		    a->quota.class_index == b->quota.class_index &&
		    a->quota.names_restart == b->quota.names_restart &&
		    a->quota.names_need == b->quota.names_need);
	case SMLM_REFUSAL_CLASS:
		return (a->class.rule == b->class.rule &&
		    a->class.class_index == b->class.class_index);
	case SMLM_REFUSAL_SCHEMA:
		return (a->schema.rule == b->schema.rule &&
		    a->schema.names_descriptor == b->schema.names_descriptor &&
		    a->schema.names_word == b->schema.names_word);
	case SMLM_REFUSAL_ENDPOINT:
		return (a->endpoint.rule == b->endpoint.rule &&
		    a->endpoint.class_index == b->endpoint.class_index);
	}
	return (false);
}

static bool
same_breach(const smlm_breach_t *a, const smlm_breach_t *b)
{
	if (a->kind != b->kind)
		return (false);
	if (a->kind == SMLM_BREACH_CONSTANT)
		return (a->constant.rule == b->constant.rule &&
		    a->constant.offset == b->constant.offset);
	return (a->instruction.rule == b->instruction.rule &&
	    a->instruction.function.raw == b->instruction.function.raw &&
	    a->instruction.pc.raw == b->instruction.pc.raw);
}

static bool
same_verdict(const smlm_verdict_t *a, const smlm_verdict_t *b)
{
	if (a->kind != b->kind || a->container != b->container ||
	    a->unverified != b->unverified)
		return (false);
	if (a->kind != SMLM_VERDICT_REFUSED ||
	    a->container != SMLM_CONTAINER_ACCEPTED)
		return (true);
	return (a->unverified ? same_breach(&a->breach, &b->breach) :
	    same_refusal(&a->refusal, &b->refusal));
}

/*
 * The verdict on the image in the role, in scratch bytes that begin past bytes behind an
 * address that anything may lie at, are full of ones and end with their allocation.
 */
static smlm_verdict_t
judged(smlm_isa_role_t role, const uint8_t *image, size_t size,
    size_t scratch_bytes, size_t past)
{
	uint8_t *scratch = smlm_unit_alloc(scratch_bytes + past);
	smlm_verdict_t v;

	memset(scratch, 0xFF, scratch_bytes + past);
	v = smlm_judge(role, sample_kinds, SAMPLE_KINDS, image, size, scratch + past,
	    scratch_bytes);
	free(scratch);
	return (v);
}

static void
refuse(void *ctx, const smlm_forbidden_t *sample)
{
	smlm_unit_t *unit = ctx;
	const size_t enough = SMLM_VERIFY_SCRATCH_BYTES(sample->size);

	for (size_t past = 0; past < sizeof(void *); past += 3) {
		const smlm_verdict_t v = judged(sample->role, sample->bytes,
		    sample->size, enough, past);

		if (!same_verdict(&v, &sample->verdict))
			smlm_unit_fail(unit, __FILE__, __LINE__, sample->name);
	}
}

static void
test_forbidden(smlm_unit_t *unit)
{
	SMLM_CHECK(unit, smlm_each_forbidden(refuse, unit) > 100);
}

/* The image of an app of one process with a need, which a table of kinds decides. */
static size_t
needing(uint8_t image[SMLM_SAMPLE_MAX])
{
	const smlm_sample_need_t needs[] = {
		{ .kind = PIN_BYTES, .field = "led", .asked = "D7", .end = 4 } };
	const smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = 64,
	    SMLM_STARTS(1), .needs = 1 };
	const uint8_t table[] = { 0, 0, 0, 15 };
	smlm_asm_t code = { .size = 0 };

	smlm_op_ret(&code, 0, 0);
	return (smlm_sample_devices_app(code.bytes, smlm_asm_finish(&code), table,
	    sizeof(table), &class, 1, needs, image));
}

/*
 * From no memory to enough: no verdict, up to some size, and from there on the one that
 * there is with enough.  smlm_verify() says the same.
 */
static void
less_and_less(smlm_unit_t *unit, const uint8_t *bytes, size_t size)
{
	const smlm_image_t image = { .bytes = bytes, .size = size };
	const size_t enough = SMLM_VERIFY_SCRATCH_BYTES(size);
	const smlm_verdict_t whole = judged(SMLM_ISA_ROLE_APP, bytes, size, enough,
	    0);
	const smlm_err answer = whole.kind == SMLM_VERDICT_ADMITTED ? SMLM_OK :
	    SMLM_ERR_IMAGE;
	bool judging = false;
	uint8_t *scratch;

	SMLM_CHECK(unit, whole.kind != SMLM_VERDICT_UNJUDGED);
	for (size_t n = 0; n <= enough; n++) {
		const smlm_verdict_t v = judged(SMLM_ISA_ROLE_APP, bytes, size, n, 0);

		if (v.kind == SMLM_VERDICT_UNJUDGED)
			SMLM_CHECK(unit, !judging);
		else
			SMLM_CHECK(unit, same_verdict(&v, &whole));
		judging = v.kind != SMLM_VERDICT_UNJUDGED;
		scratch = smlm_unit_alloc(n);
		SMLM_CHECK_EQ(unit, smlm_verify(&image, sample_kinds, SAMPLE_KINDS,
		    scratch, n), judging ? answer : SMLM_ERR_MEMORY);
		free(scratch);
		SMLM_CHECK(unit, n > 0 || !judging);
	}
	SMLM_CHECK(unit, judging);
}

static void
test_scratch(smlm_unit_t *unit)
{
	const smlm_vector_t *short_of = smlm_vector_named(
	    "isa/allocation/reservation_loop");
	const smlm_vector_t *golden = smlm_vector_named(
	    "isa/golden/golden");
	uint8_t image[SMLM_SAMPLE_MAX];
	size_t size;

	less_and_less(unit, image, needing(image));
	size = smlm_sample_program(golden->code, golden->code_bytes, golden->table,
	    golden->table_bytes, image);
	less_and_less(unit, image, size);
	size = smlm_sample_program(short_of->code, short_of->code_bytes,
	    short_of->table, short_of->table_bytes, image);
	less_and_less(unit, image, size);
}

/* What is wrong with the call, and what is no image. */
static void
test_verify(smlm_unit_t *unit)
{
	uint8_t bytes[SMLM_SAMPLE_MAX];
	const smlm_image_t image = { .bytes = bytes, .size = needing(bytes) };
	const smlm_kind_t twice[] = { sample_kinds[PIN], sample_kinds[PIN] };
	static uint8_t scratch[SMLM_VERIFY_SCRATCH_BYTES(SMLM_SAMPLE_MAX)];

#define	ANSWERS(answer, image, kinds, count, scratch, bytes)		\
	SMLM_CHECK_EQ(unit, smlm_verify((image), (kinds), (count), (scratch), \
	    (bytes)), (answer))
	ANSWERS(SMLM_OK, &image, sample_kinds, SAMPLE_KINDS, scratch,
	    sizeof(scratch));
	ANSWERS(SMLM_ERR_IMAGE, &image, NULL, 0, scratch, sizeof(scratch));
	ANSWERS(SMLM_ERR_CONFIG, &image, NULL, 1, scratch, sizeof(scratch));
	ANSWERS(SMLM_ERR_CONFIG, &image, twice, 2, scratch, sizeof(scratch));
	ANSWERS(SMLM_ERR_MEMORY, &image, sample_kinds, SAMPLE_KINDS, NULL,
	    sizeof(scratch));
	/* The last byte of the one is the first of the other, and then none is. */
	ANSWERS(SMLM_ERR_ARENA_OVERLAP, (&(smlm_image_t){ .bytes = scratch,
	    .size = 128 }), NULL, 0, &scratch[127], 64);
	ANSWERS(SMLM_ERR_IMAGE, (&(smlm_image_t){ .bytes = scratch,
	    .size = 128 }), NULL, 0, &scratch[128], 64);
	ANSWERS(SMLM_ERR_ARENA_OVERLAP, &image, NULL, 0, scratch, SIZE_MAX);
	/* No bytes share none. */
	ANSWERS(SMLM_ERR_MEMORY, &image, NULL, 0, &bytes[4], 0);
	ANSWERS(SMLM_ERR_IMAGE, NULL, NULL, 0, scratch, sizeof(scratch));
	ANSWERS(SMLM_ERR_IMAGE, (&(smlm_image_t){ .size = image.size }), NULL, 0,
	    scratch, sizeof(scratch));
	ANSWERS(SMLM_ERR_IMAGE, (&(smlm_image_t){ .bytes = bytes }), NULL, 0,
	    scratch, sizeof(scratch));
#undef	ANSWERS
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_forbidden),
	SMLM_UNIT_CASE(test_scratch),
	SMLM_UNIT_CASE(test_verify),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
