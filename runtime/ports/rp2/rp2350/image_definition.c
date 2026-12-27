/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The image definition, which the boot ROM looks for within a firmware's
 * first 4 KB: an executable for this chip's Arm cores in their secure state,
 * whose vector table is the firmware's first bytes.  One block of metadata, a
 * list of itself: the link to the next is an offset of 0.  No signature, no
 * hash and no partition table.
 */

#include <stdint.h>

#include "boot/picobin.h"

enum {
	/* The items between the marks are one, of one word. */
	ITEM_WORDS = 1,
	EXECUTABLE = PICOBIN_IMAGE_TYPE_IMAGE_TYPE_AS_BITS(EXE) |
	    PICOBIN_IMAGE_TYPE_EXE_SECURITY_AS_BITS(S) |
	    PICOBIN_IMAGE_TYPE_EXE_CPU_AS_BITS(ARM) |
	    PICOBIN_IMAGE_TYPE_EXE_CHIP_AS_BITS(RP2350),
	RISCV_EXECUTABLE = PICOBIN_IMAGE_TYPE_IMAGE_TYPE_AS_BITS(EXE) |
	    PICOBIN_IMAGE_TYPE_EXE_CPU_AS_BITS(RISCV) |
	    PICOBIN_IMAGE_TYPE_EXE_CHIP_AS_BITS(RP2350),
};

#ifdef SMLM_RP2350_SEED_LINKS_ELSEWHERE
/* The seed: a link to where no block is. */
#define NEXT_BLOCK	64u
#else
#define NEXT_BLOCK	0u
#endif

#ifdef SMLM_RP2350_SEED_OTHER_CORES
/* The seed: the kind of the other mode's cores. */
#define KIND	RISCV_EXECUTABLE
#else
#define KIND	EXECUTABLE
#endif

[[gnu::section(".image_definition"), gnu::used]]
static const uint32_t image_definition[] = {
	PICOBIN_BLOCK_MARKER_START,
	(uint32_t)KIND << 16 | ITEM_WORDS << 8 | PICOBIN_BLOCK_ITEM_1BS_IMAGE_TYPE,
	ITEM_WORDS << 8 | PICOBIN_BLOCK_ITEM_2BS_LAST,
	NEXT_BLOCK,
	PICOBIN_BLOCK_MARKER_END,
};

#ifdef SMLM_RP2350_SEED_SECOND_MARK
/* The seed: the word that opens a block, among the firmware's constants. */
[[gnu::section(".image_definition"), gnu::used]]
static const uint32_t second_mark = PICOBIN_BLOCK_MARKER_START;
#endif

#ifdef SMLM_RP2350_SEED_FLASH_BYTES
/* The seed: bytes of an image in SRAM at a place in flash. */
[[gnu::section(".slot_header"), gnu::used]] static const uint32_t stray = 0;
#endif
