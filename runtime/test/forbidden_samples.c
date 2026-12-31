/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The forbidden samples as images: forbidden_samples.h.
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assembly.h"
#include "container_samples.h"
#include "forbidden_samples.h"
#include "smlm_admission_vectors.h"
#include "smlm_image.h"
#include "smlm_isa.h"
#include "units.h"

#define	TABLE(vectors)	{ (vectors), sizeof(vectors) / sizeof((vectors)[0]) }

/* The tables of the suites whose vectors need no device. */
static const struct {
	const smlm_vector_t	*vectors;
	size_t			 count;
} tables[] = {
	TABLE(smlm_vectors),
	TABLE(smlm_shaped_programs),
	TABLE(smlm_shape_vectors),
	TABLE(smlm_constant_vectors),
	TABLE(smlm_root_map_vectors),
	TABLE(smlm_message_vectors),
};

/* The verdict that the specification derives for v; false where it forbids nothing. */
static bool
forbidden(const smlm_vector_t *v, smlm_verdict_t *out)
{
	*out = (smlm_verdict_t){ .kind = SMLM_VERDICT_REFUSED };
	if (v->verdict == SMLM_VECTOR_REFUSED) {
		out->refusal = v->refusal;
		return (true);
	}
	out->unverified = true;
	out->breach = v->breach;
	return (v->verdict == SMLM_VECTOR_ADMITTED && !v->verified);
}

static smlm_sample_t
image_of(const smlm_vector_t *v)
{
	smlm_sample_t s = smlm_sample_image(v->code, (uint32_t)v->code_bytes,
	    v->table, (uint32_t)v->table_bytes, v->shapes,
	    (uint32_t)v->shapes_bytes, v->constants,
	    (uint32_t)v->constants_bytes);

	if (v->speaks)
		smlm_sample_speaks(&s);
	smlm_sample_section(&s, SMLM_IMAGE_SECTION_KIND_ROOT_MAPS, v->root_maps,
	    (uint32_t)v->root_maps_bytes);
	smlm_sample_section(&s, SMLM_IMAGE_SECTION_KIND_MESSAGE_SCHEMAS,
	    v->schemas, (uint32_t)v->schemas_bytes);
	return (s);
}

/* Who sees the samples, and how many it has seen. */
typedef struct audience {
	void	(*visit)(void *ctx, const smlm_forbidden_t *sample);
	void	*ctx;
	size_t	 shown;
} audience_t;

[[noreturn]] static void
no_image(const char *name)
{
	fprintf(stderr, "%s: the sample has no image\n", name);
	exit(2);
}

/* Shows the size bytes at image, which sample lacks yet. */
static void
show(audience_t *to, smlm_forbidden_t sample, const uint8_t *image, size_t size)
{
	/* An allocation of exactly the image, so that a read past it reports. */
	uint8_t *bytes = malloc(size != 0 ? size : 1);

	if (bytes == NULL)
		no_image(sample.name);
	memcpy(bytes, image, size);
	sample.bytes = bytes;
	sample.size = size;
	to->visit(to->ctx, &sample);
	to->shown++;
	free(bytes);
}

static void
show_encoded(audience_t *to, smlm_forbidden_t sample, const smlm_sample_t *s)
{
	const size_t size = s->size != 0 ? s->size : s->total;
	/* A sample shorter than a header is encoded in more room than it takes. */
	const size_t room = size > SMLM_SAMPLE_MAX ? size : SMLM_SAMPLE_MAX;
	uint8_t *encoded = malloc(room);

	if (encoded == NULL || smlm_sample_encode_into(s, encoded, room) != size)
		no_image(sample.name);
	show(to, sample, encoded, size);
	free(encoded);
}

/*
 * An app with a process, whole but for an object that it makes without a reservation:
 * only the checks at build refuse it, and a loader takes it.
 */
static void
show_unreserved(audience_t *to)
{
	/* Two shapes, by words: the function's closure, and an object of one slot. */
	static const uint8_t shapes[] = { 2, 0, 0, 0,
	    SMLM_IMAGE_SHAPE_KIND_CLOSURE, 0, 0, 0, 0, 0, 0, 0,
	    SMLM_IMAGE_SHAPE_KIND_CONSTRUCTOR, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0 };
	enum { OBJECT, TAG, SLOTS, OBJECT_SHAPE = 5 };
	static const uint8_t table[] = { 0, 0, 0, SLOTS - 1 };
	const smlm_class_t class = { .stack_bytes = SLOTS * sizeof(uint32_t),
	    .heap_space_bytes = 512, .scratch_bytes = 128, SMLM_STARTS(1) };
	smlm_asm_t p = { .size = 0 };
	uint8_t image[SMLM_SAMPLE_MAX];
	uint32_t alloc_at, code_bytes;
	size_t size;

	smlm_op_li(&p, TAG, 0);
	alloc_at = smlm_asm_next_pc(&p);
	smlm_op_alloc(&p, OBJECT, TAG, OBJECT_SHAPE);
	smlm_op_ret(&p, 0, 0);
	code_bytes = smlm_asm_finish(&p);
	size = smlm_sample_calling_app(p.bytes, code_bytes, table, sizeof(table),
	    &class, 1, NULL, shapes, sizeof(shapes), image);
	if (size == 0)
		no_image("unreserved");
	show(to, (smlm_forbidden_t){ .name = "unreserved",
	    .role = SMLM_ISA_ROLE_APP,
	    .verdict = { .kind = SMLM_VERDICT_REFUSED, .unverified = true,
	    .breach = { .kind = SMLM_BREACH_INSTRUCTION, .instruction = {
		.rule = SMLM_ISA_VERIFIER_RULE_ALLOCATION_EXCEEDS_RESERVATION,
		.function = smlm_function_id(0),
		.pc = smlm_code_units(alloc_at) } } } }, image, size);
}

/*
 * What admission alone finds in an app whose code and tables are whole: its class, the
 * schemas, and what the class takes of them.
 */
static void
show_apps(audience_t *to)
{
	enum { RING = 64 };
#define	CLASS(...)	{ .stack_bytes = 64, .heap_space_bytes = 64,	\
	SMLM_STARTS(1), __VA_ARGS__ }
	const struct {
		const char	*name;
		smlm_class_t	 class;
		uint32_t	 schemas;	/* the one word of the section, or 0 */
		smlm_refusal_t	 refusal;
	} apps[] = {
		{ "class_of_no_stack", { .heap_space_bytes = 64, SMLM_STARTS(1) },
		    0, { .kind = SMLM_REFUSAL_QUOTA, .quota = {
			.rule = SMLM_IMAGE_QUOTA_RULE_CLASS_SIZE_ZERO,
			.names_class = true } } },
		{ "class_of_no_function", CLASS(.entry = 7), 0,
		    { .kind = SMLM_REFUSAL_CLASS, .class = {
			.rule = SMLM_ISA_CLASS_RULE_ENTRY_FUNCTION_MISSING } } },
		{ "schemas_counted_and_absent", CLASS(), 2,
		    { .kind = SMLM_REFUSAL_SCHEMA, .schema = {
			.rule = SMLM_IMAGE_SCHEMA_RULE_DESCRIPTOR_COUNT_DIFFERS } } },
		{ "mailbox_of_no_descriptor",
		    CLASS(.mailbox = 1, .mailbox_bytes = RING), 0,
		    { .kind = SMLM_REFUSAL_ENDPOINT, .endpoint = {
			.rule = SMLM_IMAGE_ENDPOINT_RULE_MAILBOX_DESCRIPTOR_UNKNOWN
		    } } },
	};
#undef	CLASS
	static const uint8_t table[] = { 0, 0, 0, 0 };
	smlm_asm_t p = { .size = 0 };
	uint8_t image[SMLM_SAMPLE_MAX];
	uint32_t code_bytes;
	size_t size;

	smlm_op_ret(&p, 0, 0);
	code_bytes = smlm_asm_finish(&p);
	for (size_t i = 0; i < sizeof(apps) / sizeof(apps[0]); i++) {
		size = smlm_sample_messaging_app(p.bytes, code_bytes, table,
		    sizeof(table), &apps[i].class, 1,
		    apps[i].schemas != 0 ? &apps[i].schemas : NULL, 1, image);
		if (size == 0)
			no_image(apps[i].name);
		show(to, (smlm_forbidden_t){ .name = apps[i].name,
		    .role = SMLM_ISA_ROLE_APP,
		    .verdict = { .kind = SMLM_VERDICT_REFUSED,
		    .refusal = apps[i].refusal } }, image, size);
	}
}

size_t
smlm_each_forbidden(void (*visit)(void *ctx, const smlm_forbidden_t *sample),
    void *ctx)
{
	const smlm_named_sample_t *samples;
	audience_t to = { .visit = visit, .ctx = ctx };
	size_t count;

	samples = smlm_samples(&count);
	for (size_t i = 0; i < count; i++)
		if (samples[i].rule != SMLM_CONTAINER_ACCEPTED)
			show_encoded(&to, (smlm_forbidden_t){
			    .name = samples[i].name, .role = SMLM_ISA_ROLE_APP,
			    .verdict = { .kind = SMLM_VERDICT_REFUSED,
			    .container = samples[i].rule } },
			    &samples[i].sample);
	for (size_t t = 0; t < sizeof(tables) / sizeof(tables[0]); t++) {
		const size_t before = to.shown;

		for (size_t i = 0; i < tables[t].count; i++) {
			const smlm_vector_t *v = &tables[t].vectors[i];
			smlm_forbidden_t sample = { .name = v->name,
			    .role = v->role };
			smlm_sample_t s;

			if (!forbidden(v, &sample.verdict))
				continue;
			s = image_of(v);
			show_encoded(&to, sample, &s);
		}
		if (to.shown == before)
			no_image("a table of vectors");
	}
	show_apps(&to);
	show_unreserved(&to);
	return (to.shown);
}
