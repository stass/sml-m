/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The start of the ready-made firmware on a chip whose loader in ROM writes the slot,
 * whatever the firmware does.  So it has one mode, reads nothing that a computer sends
 * and has no mark.  A start behind the firmware's own watchdog has no program: the
 * failure would else come again at each start, and nobody read of it.
 *
 * SMLM_READY_BOARD is the board's name, and SMLM_READY_RELEASE the version.
 */

#include "esp32s3/chip_start.h"
#include "serve.h"
#include "smlm_slot.h"
#include "smlm_zephyr_ready.h"
#include "start.h"

/* The boot image's first bytes behind its headers, where the ROM's loader is asked for them. */
[[gnu::section(".smlm_identity")]]
const char smlm_ready_identity[] = SMLM_SLOT_IDENTITY_START " " SMLM_READY_RELEASE
    " " SMLM_READY_BOARD "\n";

smlm_ready_start_t
smlm_ready_rom_start(smlm_ready_withheld_t *why)
{
	smlm_zephyr_slot_t slot;

	if (!smlm_esp32s3_flash_reaches(smlm_zephyr_flash_identity(),
	    SMLM_SLOT_ESP32S3_IMAGE_ADDRESS + SMLM_SLOT_ESP32S3_CAPACITY)) {
		why->unfit = true;
		return ((smlm_ready_start_t){ 0 });
	}
	slot = smlm_zephyr_slot();
	if (!smlm_esp32s3_failed(smlm_zephyr_reset_reason()))
		return (smlm_ready_start(slot.base, slot.unit_bytes,
		    slot.base + slot.unit_bytes, slot.capacity));
	why->failed = true;
	return (smlm_ready_look(slot.base, slot.unit_bytes, slot.capacity));
}

void
smlm_zephyr_main(void)
{
	if (!smlm_zephyr_watchdog_start())
		smlm_ready_fail();
	smlm_zephyr_start_parts();
	smlm_ready_serve(NULL, SMLM_SLOT_NO_NUMBER);
}
