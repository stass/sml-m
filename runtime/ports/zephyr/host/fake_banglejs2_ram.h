/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of the devicetree and of the link as the Bangle.js 2's slot in RAM uses, for
 * its test on a host.  The addresses are the board's; the memory is wherever the host
 * has it.
 */

#ifndef SMLM_FAKE_BANGLEJS2_RAM_H
#define	SMLM_FAKE_BANGLEJS2_RAM_H

#include <assert.h>

#define	DT_NODELABEL(name)	name
#define	DT_CHOSEN(name)		name
#define	DT_REG_ADDR(node)	SMLM_FAKE_REGION_ADDRESS(node)
#define	DT_REG_SIZE(node)	SMLM_FAKE_REGION_BYTES(node)
#define	SMLM_FAKE_REGION_ADDRESS(node)	smlm_fake_##node##_address
#define	SMLM_FAKE_REGION_BYTES(node)	smlm_fake_##node##_bytes

enum {
	smlm_fake_zephyr_sram_address = 0x20000000,
	smlm_fake_zephyr_sram_bytes = 0x2bff0,
	smlm_fake_mark_ram_address = 0x2002bff0,
	smlm_fake_mark_ram_bytes = 16,
	smlm_fake_slot_ram_address = 0x2002c000,
	smlm_fake_slot_ram_bytes = 0x10000,
};

#define	BUILD_ASSERT(condition, text)		static_assert(condition, text)
#define	LINKER_DT_NODE_REGION_NAME(node)	#node
#define	Z_GENERIC_SECTION(name)

#endif /* !SMLM_FAKE_BANGLEJS2_RAM_H */
