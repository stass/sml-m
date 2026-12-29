/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The names of a refusal's rule that a reader of a board's report words by
 * themselves.  The firmware that writes them and the reader take them from
 * here; every other name is only shown.
 */

#ifndef SMLM_SLOT_RULES_H
#define SMLM_SLOT_RULES_H

#define	SMLM_SLOT_RULE_NO_SUCH_DEVICE	"request_finds_no_entry"
#define	SMLM_SLOT_RULE_IMAGE		"image"
#define	SMLM_SLOT_RULE_MEMORY		"memory"
#define	SMLM_SLOT_RULE_UNSUPPORTED	"unsupported"
#define	SMLM_SLOT_RULE_VALUE		"requested_value_refused"
#define	SMLM_SLOT_RULE_END		"requested_end_refused"
#define	SMLM_SLOT_RULE_SELECT_END	"requested_pad_end_refused"
#define	SMLM_SLOT_RULE_WHOLE		"requested_whole_has_other_values"
#define	SMLM_SLOT_RULE_CHECK		"unit_check_refused"

#endif /* !SMLM_SLOT_RULES_H */
