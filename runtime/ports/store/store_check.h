/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The check of the unit in which a board keeps values without power: whether the values
 * bound at its entries can be kept beside each other.  A build judges a project file by
 * the same rules, so an image that breaks one is none that smlmc made, or a policy binds
 * values of its own.
 */

#ifndef SMLM_STORE_CHECK_H
#define	SMLM_STORE_CHECK_H

#include "smlmicro.h"

/* What the check answers, and a refusal holds; the first that is broken counts. */
typedef enum smlm_store_rule {
	SMLM_STORE_RULE_NONE,		/* all fit */
	SMLM_STORE_RULE_ONE_APP,	/* an app before this one has a kept value */
	SMLM_STORE_RULE_ROOM,		/* with this value, more than a snapshot holds */
	SMLM_STORE_RULE_KEY_TWICE,	/* a value before this one has its key */
	SMLM_STORE_RULE_COUNT,
} smlm_store_rule_t;

smlm_unit_check_t	smlm_store_check;

#endif /* !SMLM_STORE_CHECK_H */
