/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The verdict on a whole image: the container reader judges the header and the
 * directory, then admission the sections in a role, then the verifier's checks at
 * build the admitted code (verifier.h), and nothing else judges.  It is what
 * smlm_verify() answers by, and with the rule and its place what the host tools say.
 *
 * The verdict is a pure function of the image, the role and the table of kinds.  Its
 * memory is the caller's, lent for the one call.
 */

#ifndef SMLM_JUDGE_H
#define	SMLM_JUDGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "admission.h"
#include "container.h"
#include "smlm_isa.h"
#include "smlmicro.h"
#include "verifier.h"

typedef enum smlm_verdict_kind {
	SMLM_VERDICT_ADMITTED = 1,
	SMLM_VERDICT_REFUSED,
	/* No verdict: the memory lent is less than judging the image takes. */
	SMLM_VERDICT_UNJUDGED,
} smlm_verdict_kind_t;

/*
 * A verdict.  A refusal is the container reader's rule, when it refused
 * the container; admission's refusal; or, when unverified, the verifier's
 * first breach in code that admission admitted.  An admitted image has
 * passed the verifier too, and has its sections, ranges of the bytes judged,
 * which a host needs to size the load (engine.h, smlm_load_demand).
 */
typedef struct smlm_verdict smlm_verdict_t;

struct smlm_verdict {
	smlm_verdict_kind_t	 kind;
	smlm_container_rule_t	 container;
	smlm_refusal_t		 refusal;
	bool			 unverified;
	smlm_breach_t		 breach;
	smlm_sections_t		 sections;
};

/*
 * Judges the size bytes at bytes, which are untrusted, in role by the count kinds of
 * device at kinds, a table that smlm_init() takes.  The verifier reads again what
 * admission found, so nothing may write the image during the call.
 *
 * The scratch memory shares no byte with the image, and may have any address and any
 * contents.  SMLM_VERIFY_SCRATCH_BYTES(size) bytes are enough for every image of that
 * size; with less the answer may be SMLM_VERDICT_UNJUDGED, never another verdict than
 * with enough.
 */
smlm_verdict_t	smlm_judge(smlm_isa_role_t role, const smlm_kind_t kinds[],
    uint32_t count, const uint8_t *bytes, size_t size, void *scratch,
    size_t scratch_bytes);

#endif /* !SMLM_JUDGE_H */
