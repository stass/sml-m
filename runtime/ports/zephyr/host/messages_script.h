/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The glue of messages between boards for the tests of the rest of the radio's driver:
 * Zephyr does at once whatever it is asked, and no time is kept from the engine.
 */

#ifndef SMLM_MESSAGES_SCRIPT_H
#define	SMLM_MESSAGES_SCRIPT_H

#include <stdint.h>

typedef struct messages_script {
	uint32_t	starts;		/* of a packet, each of which ends within its call */
	bool		listens;
} messages_script_t;

extern messages_script_t messages_script;

#endif /* !SMLM_MESSAGES_SCRIPT_H */
