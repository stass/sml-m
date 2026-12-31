/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The words on a verdict (judge.h), for smlm-verify, for smlm and for the board that a
 * page draws.  Freestanding.
 */

#ifndef SMLM_VERDICT_WORDS_H
#define SMLM_VERDICT_WORDS_H

#include "judge.h"
#include "sink.h"

/*
 * Says the verdict, without a newline: "admitted"; "refused: RULE", then
 * ", function F" where the rule names a function and ", pc P" for an instruction
 * rule, or whatever other place it names; or "no verdict: " and why.  RULE is the
 * rule's name in spec/image or spec/isa, from the generated tables, or for
 * a rule of the container reader its name in container.h in lower case
 * without the prefix (tracker image_spec_container_refusals).  Nothing of
 * the image's bytes is said.
 */
void	verdict_say(sink_t to, const smlm_verdict_t *v);

#endif /* !SMLM_VERDICT_WORDS_H */
