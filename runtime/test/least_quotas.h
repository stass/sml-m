/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The quota section of an app without a process class, for a test that hands
 * admission its sections one by one: a message limit of 64 bytes alone, and the
 * same of an app with a text queue, of the least ring, whose sections say that it
 * speaks.
 */

#ifndef SMLM_LEAST_QUOTAS_H
#define SMLM_LEAST_QUOTAS_H

#include <stdint.h>

#include "smlm_image.h"

static const uint8_t smlm_least_quotas[SMLM_IMAGE_APP_QUOTA_SIZE] = { 64 };
static const uint8_t smlm_speaking_quotas[SMLM_IMAGE_APP_QUOTA_SIZE +
    SMLM_IMAGE_APP_TEXT_SIZE] = { 64,
    [SMLM_IMAGE_APP_QUOTA_SIZE] = SMLM_IMAGE_LEAST_TEXT_RING_BYTES };

#endif
