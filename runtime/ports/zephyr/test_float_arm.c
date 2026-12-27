/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* An Arm core's part of the floating-point test. */

#include <stddef.h>
#include <stdint.h>

#include "test_float_core.h"

enum {
	HELD_LOOPS = 2000000,
};

const uint32_t smlm_zephyr_float_registers = 32;
const uint32_t smlm_zephyr_float_inside = 300;

void
smlm_zephyr_float_hold(
    const uint32_t before[static SMLM_ZEPHYR_FLOAT_REGISTERS_MOST],
    smlm_zephyr_float_held_t *held)
{
	uint32_t loops = HELD_LOOPS, modes, status;

	__asm__ volatile (
	    "vmrs %[modes], fpscr\n\t"
	    "vldmia %[before], {s0-s31}\n"
	    "1:\n\t"
	    "subs %[loops], %[loops], #1\n\t"
	    "bne 1b\n\t"
	    "vstmia %[after], {s0-s31}\n\t"
	    "vmrs %[status], fpscr"
	    : [loops] "+r"(loops), [modes] "=&r"(modes), [status] "=&r"(status)
	    : [before] "r"(before), [after] "r"(held->after)
	    : "s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7", "s8", "s9",
	      "s10", "s11", "s12", "s13", "s14", "s15", "s16", "s17", "s18",
	      "s19", "s20", "s21", "s22", "s23", "s24", "s25", "s26", "s27",
	      "s28", "s29", "s30", "s31", "cc", "memory");
	held->modes = modes;
	held->status = status;
}

/* The linker keeps them together, one library's members. */
#define	SMLM_FLOAT_ROUTINES(X)						\
	X(__aeabi_d2f) X(__aeabi_d2iz) X(__aeabi_dadd) X(__aeabi_dcmpeq)	\
	X(__aeabi_dcmpge) X(__aeabi_dcmpgt) X(__aeabi_dcmple)		\
	X(__aeabi_dcmplt) X(__aeabi_ddiv) X(__aeabi_dsub) X(__aeabi_f2d)	\
	X(__aeabi_i2d)

#define	DECLARE(name)	extern const char name[];
SMLM_FLOAT_ROUTINES(DECLARE)

size_t
smlm_zephyr_float_routines(const char *name,
    smlm_zephyr_code_t ranges[static SMLM_ZEPHYR_DISTURBED_CODE])
{
#define	ADDRESS(name)	name,
	static const char *const all[] = { SMLM_FLOAT_ROUTINES(ADDRESS) };

	(void)name;
	ranges[0] = (smlm_zephyr_code_t){ .from = UINTPTR_MAX };
	for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); i++) {
		/* A function's address has the bit of its instruction set. */
		uintptr_t at = (uintptr_t)all[i] & ~(uintptr_t)1;

		if (at < ranges[0].from)
			ranges[0].from = at;
		if (at > ranges[0].to)
			ranges[0].to = at;
	}
	return (1);
}
