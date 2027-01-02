/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Another board that is a parrot: parrot.h.
 *
 * Seeded fault: SMLM_PAGE_SEED_KEEPS_WHAT_IT_SAID has it say the same again and again.
 */

#include "parrot.h"

void
smlm_page_parrot_begin(smlm_page_parrot_t *parrot, uint32_t pause, uint32_t number)
{
	parrot->pause = pause;
	parrot->number = number;
	parrot->count = parrot->said = 0;
	parrot->answers = false;
}

void
smlm_page_parrot_hears(smlm_page_parrot_t *parrot, const smlm_message_t *block, uint64_t now)
{
	if (parrot->answers || (parrot->count > 0 &&
	    parrot->blocks[0].header.number != block->header.number))
		parrot->count = parrot->said = 0;
	parrot->answers = false;
	parrot->last_at = now;
	if (parrot->count < SMLM_PAGE_PARROT_BLOCKS)
		parrot->blocks[parrot->count++] = *block;
}

bool
smlm_page_parrot_says(smlm_page_parrot_t *parrot, uint64_t now, smlm_message_t *block)
{
	if (parrot->count == 0)
		return (false);
	if (!parrot->answers && parrot->last_at + parrot->pause <= now) {
		parrot->answers = true;
		parrot->last_at += parrot->pause;
		parrot->number++;
	}
	if (!parrot->answers || parrot->last_at + SMLM_BLUETOOTH_VOICE_PACE_MS > now)
		return (false);
	parrot->last_at += SMLM_BLUETOOTH_VOICE_PACE_MS;
	*block = parrot->blocks[parrot->said++];
	block->header.number = parrot->number;
	if (parrot->said == parrot->count) {
		parrot->said = 0;
#ifndef SMLM_PAGE_SEED_KEEPS_WHAT_IT_SAID
		parrot->count = 0;
#endif
		parrot->answers = false;
	}
	return (true);
}

uint64_t
smlm_page_parrot_due(const smlm_page_parrot_t *parrot)
{
	if (parrot->count == 0)
		return (UINT64_MAX);
	return (parrot->last_at + (parrot->answers ? 0 : parrot->pause) +
	    SMLM_BLUETOOTH_VOICE_PACE_MS);
}
