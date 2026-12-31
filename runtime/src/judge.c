/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The verdict on a whole image (judge.h).  The container reader, admission and the
 * verifier are the judges: this only lays out the memory that they ask for in the
 * caller's, and passes on what they found.
 */

#include <stdbool.h>
#include <stdckdint.h>
#include <stddef.h>
#include <stdint.h>

#include "admission.h"
#include "container.h"
#include "devices.h"
#include "judge.h"
#include "schemas.h"
#include "smlm_image.h"
#include "smlm_isa.h"
#include "smlmicro.h"
#include "verifier.h"

/*
 * SMLM_VERIFY_SCRATCH_BYTES is enough.  Beside the image, judging it takes an address
 * for each need, a bit for each word of the constants, and one region that admission
 * and then the verifier use, of a bit for each byte of the code or the room of the pass
 * over the schemas.  Those are sections that share no byte, so the image that takes the
 * most is of needs alone.  What is left of the constant part is for the rounding: up to
 * a word of the constants' bits, a byte of the code's, less than an address of the
 * needs', and up to an address before each of the three regions.
 */
#define	BYTES_FOR(image_bytes)						\
	(SMLM_VERIFY_SCRATCH_BYTES(image_bytes) - SMLM_VERIFY_SCRATCH_BYTES(0))
static_assert(BYTES_FOR(1024 * SMLM_IMAGE_PROCESS_NEED_SIZE) >=
    1024 * sizeof(void *),
    "a need takes more memory than SMLM_VERIFY_SCRATCH_BYTES counts");
static_assert(BYTES_FOR(8 * 1024) >= 1024,
    "a byte of code takes more memory than SMLM_VERIFY_SCRATCH_BYTES counts");
static_assert(SMLM_VERIFY_SCRATCH_BYTES(0) >= SMLM_SCHEMAS_SCRATCH_BYTES +
    sizeof(uint32_t) + 1 + sizeof(void *) + 3 * alignof(void *),
    "the pass over the schemas takes more than SMLM_VERIFY_SCRATCH_BYTES counts");

/* What is left of the memory that the caller lent. */
typedef struct room {
	uint8_t	*at;
	size_t	 left;
} room_t;

/* Drops the bytes before the next one that an address may lie at. */
static bool
align(room_t *room)
{
	const size_t past = (uintptr_t)room->at % alignof(void *);
	const size_t skipped = past == 0 ? 0 : alignof(void *) - past;

	if (room->left < skipped)
		return (false);
	room->at += skipped;
	room->left -= skipped;
	return (true);
}

/* Takes count parts of bytes each, or gives NULL where they do not fit. */
static void *
take(room_t *room, size_t count, size_t bytes)
{
	void *taken;

	if (!align(room) || count > room->left / bytes)
		return (NULL);
	taken = room->at;
	room->at += count * bytes;
	room->left -= count * bytes;
	return (taken);
}

/* The verdict on code that admission admitted, by the verifier's checks at build. */
static smlm_verdict_t
verified(const smlm_code_t *admitted, const smlm_container_t *image, room_t room)
{
	smlm_verdict_t v = { .kind = SMLM_VERDICT_REFUSED, .unverified = true };

	switch (smlm_verify_code(admitted, room.at, room.left, &v.breach)) {
	case SMLM_BREACHED:
		return (v);
	case SMLM_VERIFIED:
		return ((smlm_verdict_t){ .kind = SMLM_VERDICT_ADMITTED,
		    .sections = smlm_image_sections(image) });
	case SMLM_VERIFIER_SCRATCH_TOO_SMALL:
		break;
	}
	return ((smlm_verdict_t){ .kind = SMLM_VERDICT_UNJUDGED });
}

smlm_verdict_t
smlm_judge(smlm_isa_role_t role, const smlm_kind_t kinds[], uint32_t count,
    const uint8_t *bytes, size_t size, void *scratch, size_t scratch_bytes)
{
	const smlm_verdict_t unjudged = { .kind = SMLM_VERDICT_UNJUDGED };
	smlm_verdict_t v = { .kind = SMLM_VERDICT_REFUSED };
	room_t room = { .at = scratch, .left = scratch_bytes };
	smlm_container_t image;
	smlm_code_storage_t storage;
	const smlm_code_t *admitted;
	smlm_sections_t sections;

	/* The image's sections are ranges of bytes. */
	v.container = smlm_container_read(bytes, size, &image);
	if (v.container != SMLM_CONTAINER_ACCEPTED)
		return (v);
	if (scratch == NULL)
		return (unjudged);

	sections = smlm_image_sections(&image);
	sections.kinds = kinds;
	sections.kind_count = count;
	sections.need_room = (uint32_t)(sections.quotas_bytes /
	    SMLM_IMAGE_PROCESS_NEED_SIZE);
	sections.needs = take(&room, sections.need_room, sizeof(*sections.needs));
	sections.start_words =
	    smlm_admission_start_words(sections.constants_bytes);
	sections.starts = take(&room, sections.start_words,
	    sizeof(*sections.starts));
	if (sections.needs == NULL || sections.starts == NULL || !align(&room))
		return (unjudged);

	/* What is left serves admission, and once it is done the verifier. */
	switch (smlm_admit(role, &sections, room.at, room.left, &storage,
	    &admitted, &v.refusal)) {
	case SMLM_ADMITTED:
		return (verified(admitted, &image, room));
	case SMLM_REFUSED:
		return (v);
	case SMLM_SCRATCH_TOO_SMALL:
	case SMLM_STARTS_TOO_SMALL:
	case SMLM_NEEDS_TOO_SMALL:
		break;
	}
	return (unjudged);
}

/* Whether the two ranges share a byte, or one of them wraps. */
static bool
overlap(const void *a, size_t a_bytes, const void *b, size_t b_bytes)
{
	const uintptr_t a_at = (uintptr_t)a, b_at = (uintptr_t)b;
	uintptr_t a_end, b_end;

	if (ckd_add(&a_end, a_at, a_bytes) || ckd_add(&b_end, b_at, b_bytes))
		return (true);
	return (a_bytes != 0 && b_bytes != 0 && a_at < b_end && b_at < a_end);
}

smlm_err
smlm_verify(const smlm_image_t *image, const smlm_kind_t kinds[],
    uint32_t kind_count, void *scratch, size_t scratch_bytes)
{
	smlm_image_t judged;

	if (!smlm_device_tables_whole(&(smlm_config_t){ .kinds = kinds,
	    .kind_count = kind_count }))
		return (SMLM_ERR_CONFIG);
	if (image == NULL)
		return (SMLM_ERR_IMAGE);
	/* Read once: the host's descriptor is not checked and then reread. */
	judged = *image;
	if (judged.bytes == NULL)
		return (SMLM_ERR_IMAGE);
	if (scratch != NULL &&
	    overlap(judged.bytes, judged.size, scratch, scratch_bytes))
		return (SMLM_ERR_ARENA_OVERLAP);
	switch (smlm_judge(SMLM_ISA_ROLE_APP, kinds, kind_count, judged.bytes,
	    judged.size, scratch, scratch_bytes).kind) {
	case SMLM_VERDICT_ADMITTED:
		return (SMLM_OK);
	case SMLM_VERDICT_REFUSED:
		return (SMLM_ERR_IMAGE);
	case SMLM_VERDICT_UNJUDGED:
		break;
	}
	return (SMLM_ERR_MEMORY);
}
