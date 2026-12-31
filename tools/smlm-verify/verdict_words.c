/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The words on a verdict (verdict_words.h). */

#include "admission.h"
#include "container.h"
#include "smlm_image.h"
#include "smlm_isa.h"
#include "verdict_words.h"
#include "verifier.h"

/*
 * The container reader's rules by name.  The reader exports none, so they
 * are written here; the switch names every member, so a rule added to the
 * reader fails the build (-Wswitch) until it has a name.
 */
static const char *
container_rule_name(smlm_container_rule_t rule)
{
	switch (rule) {
	case SMLM_CONTAINER_ACCEPTED:
		return ("accepted");
	case SMLM_CONTAINER_HEADER_TRUNCATED:
		return ("header_truncated");
	case SMLM_CONTAINER_MAGIC_NOT_SMLM:
		return ("magic_not_smlm");
	case SMLM_CONTAINER_VERSION_UNSUPPORTED:
		return ("version_unsupported");
	case SMLM_CONTAINER_UNKNOWN_FEATURE:
		return ("unknown_feature");
	case SMLM_CONTAINER_HEADER_BYTES_NOT_HEADER_SIZE:
		return ("header_bytes_not_header_size");
	case SMLM_CONTAINER_TOTAL_NOT_IMAGE_SIZE:
		return ("total_not_image_size");
	case SMLM_CONTAINER_TOTAL_UNALIGNED:
		return ("total_unaligned");
	case SMLM_CONTAINER_DIRECTORY_NOT_AFTER_HEADER:
		return ("directory_not_after_header");
	case SMLM_CONTAINER_TOO_MANY_SECTIONS:
		return ("too_many_sections");
	case SMLM_CONTAINER_DIRECTORY_PAST_END:
		return ("directory_past_end");
	case SMLM_CONTAINER_UNKNOWN_KIND:
		return ("unknown_kind");
	case SMLM_CONTAINER_NONZERO_FLAGS:
		return ("nonzero_flags");
	case SMLM_CONTAINER_MISALIGNED_SECTION:
		return ("misaligned_section");
	case SMLM_CONTAINER_SECTION_IN_HEADER_OR_DIRECTORY:
		return ("section_in_header_or_directory");
	case SMLM_CONTAINER_SECTIONS_NOT_ASCENDING:
		return ("sections_not_ascending");
	case SMLM_CONTAINER_SECTIONS_OVERLAP:
		return ("sections_overlap");
	case SMLM_CONTAINER_SECTION_PAST_END:
		return ("section_past_end");
	case SMLM_CONTAINER_DUPLICATE_KIND:
		return ("duplicate_kind");
	case SMLM_CONTAINER_MISSING_REQUIRED_KIND:
		return ("missing_required_kind");
	case SMLM_CONTAINER_TRAILING_DATA:
		return ("trailing_data");
	case SMLM_CONTAINER_PADDING_NOT_ZERO:
		return ("padding_not_zero");
	case SMLM_CONTAINER_CRC_MISMATCH:
		return ("crc_mismatch");
	case SMLM_CONTAINER_COST_PROFILE_UNSUPPORTED:
		return ("cost_profile_unsupported");
	case SMLM_CONTAINER_IMPORT_ABI_UNSUPPORTED:
		return ("import_abi_unsupported");
	}
	return ("unknown_container_rule");
}

/*
 * The name of a member as the specification spells it, from the generated
 * list macros, so that no name is written here a second time.
 */
#define	NAME_CASE(enumerator, name)	case enumerator: return (#name);

static const char *
form_rule_name(smlm_image_form_rule_t rule)
{
	switch (rule) {
	SMLM_IMAGE_FORM_RULE_LIST(NAME_CASE)
	}
	return ("unknown_form_rule");
}

static const char *
shape_rule_name(smlm_image_shape_rule_t rule)
{
	switch (rule) {
	SMLM_IMAGE_SHAPE_RULE_LIST(NAME_CASE)
	}
	return ("unknown_shape_rule");
}

static const char *
constant_rule_name(smlm_image_constant_rule_t rule)
{
	switch (rule) {
	SMLM_IMAGE_CONSTANT_RULE_LIST(NAME_CASE)
	}
	return ("unknown_constant_rule");
}

static const char *
root_map_rule_name(smlm_image_root_map_rule_t rule)
{
	switch (rule) {
	SMLM_IMAGE_ROOT_MAP_RULE_LIST(NAME_CASE)
	}
	return ("unknown_root_map_rule");
}

static const char *
quota_rule_name(smlm_image_quota_rule_t rule)
{
	switch (rule) {
	SMLM_IMAGE_QUOTA_RULE_LIST(NAME_CASE)
	}
	return ("unknown_quota_rule");
}

static const char *
endpoint_rule_name(smlm_image_endpoint_rule_t rule)
{
	switch (rule) {
	SMLM_IMAGE_ENDPOINT_RULE_LIST(NAME_CASE)
	}
	return ("unknown_endpoint_rule");
}

static const char *
schema_rule_name(smlm_image_schema_rule_t rule)
{
	switch (rule) {
	SMLM_IMAGE_SCHEMA_RULE_LIST(NAME_CASE)
	}
	return ("unknown_schema_rule");
}

static const char *
class_rule_name(smlm_isa_class_rule_t rule)
{
	switch (rule) {
	SMLM_ISA_CLASS_RULE_LIST(NAME_CASE)
	}
	return ("unknown_class_rule");
}

static const char *
reason_name(smlm_isa_reason_t reason)
{
	switch (reason) {
	SMLM_ISA_REASON_LIST(NAME_CASE)
	}
	return ("unknown_reason");
}

static const char *
verifier_rule_name(smlm_isa_verifier_rule_t rule)
{
	switch (rule) {
	SMLM_ISA_VERIFIER_RULE_LIST(NAME_CASE)
	}
	return ("unknown_verifier_rule");
}

/* The words on admission's refusal: its rule and the place that it names. */
static void
say_refusal(sink_t to, const smlm_refusal_t *r)
{
	switch (r->kind) {
	case SMLM_REFUSAL_FORM:
		sink_text(to, form_rule_name(r->form.rule));
		if (r->form.names_function)
			sink_numbered(to, ", function ", r->form.function.raw, "");
		return;
	case SMLM_REFUSAL_CONSTANT:
		sink_text(to, constant_rule_name(r->constant.rule));
		if (r->constant.names_constant)
			sink_numbered(to, ", constant at ", r->constant.offset, "");
		return;
	case SMLM_REFUSAL_ROOT_MAP:
		sink_text(to, root_map_rule_name(r->root_map.rule));
		if (r->root_map.names_entry)
			sink_numbered(to, ", map entry ", r->root_map.entry, "");
		return;
	case SMLM_REFUSAL_QUOTA:
		sink_text(to, quota_rule_name(r->quota.rule));
		if (r->quota.names_class)
			sink_numbered(to, ", process class ", r->quota.class_index,
			    "");
		if (r->quota.names_restart)
			sink_numbered(to, ", restart ", r->quota.restart_index, "");
		if (r->quota.names_need)
			sink_numbered(to, ", need ", r->quota.need_index, "");
		return;
	case SMLM_REFUSAL_CLASS:
		sink_text(to, class_rule_name(r->class.rule));
		sink_numbered(to, ", process class ", r->class.class_index, "");
		return;
	case SMLM_REFUSAL_ENDPOINT:
		sink_text(to, endpoint_rule_name(r->endpoint.rule));
		sink_numbered(to, ", class ", r->endpoint.class_index, "");
		return;
	case SMLM_REFUSAL_SCHEMA:
		sink_text(to, schema_rule_name(r->schema.rule));
		if (r->schema.names_descriptor)
			sink_numbered(to, ", descriptor ", r->schema.descriptor, "");
		if (r->schema.names_word)
			sink_numbered(to, ", word ", r->schema.word, "");
		return;
	case SMLM_REFUSAL_SHAPE:
		sink_text(to, shape_rule_name(r->shape.rule));
		if (r->shape.names_shape)
			sink_numbered(to, ", shape ", r->shape.shape.raw, "");
		return;
	case SMLM_REFUSAL_INSTRUCTION:
		sink_text(to, reason_name(r->instruction.rule));
		sink_numbered(to, ", function ", r->instruction.function.raw, "");
		sink_numbered(to, ", pc ", r->instruction.pc.raw, "");
		return;
	}
	sink_text(to, "unknown_refusal");
}

static void
say_breach(sink_t to, const smlm_breach_t *b)
{
	switch (b->kind) {
	case SMLM_BREACH_CONSTANT:
		sink_text(to, constant_rule_name(b->constant.rule));
		sink_numbered(to, ", constant at ", b->constant.offset, "");
		return;
	case SMLM_BREACH_INSTRUCTION:
		sink_text(to, verifier_rule_name(b->instruction.rule));
		sink_numbered(to, ", function ", b->instruction.function.raw, "");
		sink_numbered(to, ", pc ", b->instruction.pc.raw, "");
		return;
	}
	sink_text(to, "unknown_breach");
}

void
verdict_say(sink_t to, const smlm_verdict_t *v)
{
	switch (v->kind) {
	case SMLM_VERDICT_ADMITTED:
		sink_text(to, "admitted");
		return;
	case SMLM_VERDICT_UNJUDGED:
		sink_text(to, "no verdict: there is no memory to judge it");
		return;
	case SMLM_VERDICT_REFUSED:
		break;
	}
	sink_text(to, "refused: ");
	if (v->unverified)
		say_breach(to, &v->breach);
	else if (v->container != SMLM_CONTAINER_ACCEPTED)
		sink_text(to, container_rule_name(v->container));
	else
		say_refusal(to, &v->refusal);
}
