/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The ESP32-S3's part of the floating-point test: an Xtensa core's FPU, and the
 * routines of the chip's ROM.
 */

#include <stddef.h>
#include <stdint.h>

#include "port_test.h"
#include "test_float_core.h"

enum {
	HELD_LOOPS = 100000000,
};

const uint32_t smlm_zephyr_float_registers = 16;
/*
 * One interruption in several hundred falls inside.  An emulator whose interrupts
 * wait for its host has far fewer of them in a second than the timer asks for.
 */
#ifdef SMLM_ZEPHYR_HOST_CLOCK
const uint32_t smlm_zephyr_float_inside = 30;
#else
const uint32_t smlm_zephyr_float_inside = 300;
#endif

/*
 * The compiler has no names for the FPU's registers to be told of.  A call keeps
 * none of them for its caller, and nothing else here computes with a float.  The
 * modes and the flags have no bit in common.
 */
void
smlm_zephyr_float_hold(
    const uint32_t before[static SMLM_ZEPHYR_FLOAT_REGISTERS_MOST],
    smlm_zephyr_float_held_t *held)
{
	uint32_t loops = HELD_LOOPS, fcr, fsr, fcr_after, fsr_after;

	__asm__ volatile (
	    "rur.fcr %[fcr]\n\t"
	    "rur.fsr %[fsr]\n\t"
	    "lsi f0, %[before], 0\n\t"
	    "lsi f1, %[before], 4\n\t"
	    "lsi f2, %[before], 8\n\t"
	    "lsi f3, %[before], 12\n\t"
	    "lsi f4, %[before], 16\n\t"
	    "lsi f5, %[before], 20\n\t"
	    "lsi f6, %[before], 24\n\t"
	    "lsi f7, %[before], 28\n\t"
	    "lsi f8, %[before], 32\n\t"
	    "lsi f9, %[before], 36\n\t"
	    "lsi f10, %[before], 40\n\t"
	    "lsi f11, %[before], 44\n\t"
	    "lsi f12, %[before], 48\n\t"
	    "lsi f13, %[before], 52\n\t"
	    "lsi f14, %[before], 56\n\t"
	    "lsi f15, %[before], 60\n"
	    "1:\n\t"
	    "addi %[loops], %[loops], -1\n\t"
	    "bnez %[loops], 1b\n\t"
	    "ssi f0, %[after], 0\n\t"
	    "ssi f1, %[after], 4\n\t"
	    "ssi f2, %[after], 8\n\t"
	    "ssi f3, %[after], 12\n\t"
	    "ssi f4, %[after], 16\n\t"
	    "ssi f5, %[after], 20\n\t"
	    "ssi f6, %[after], 24\n\t"
	    "ssi f7, %[after], 28\n\t"
	    "ssi f8, %[after], 32\n\t"
	    "ssi f9, %[after], 36\n\t"
	    "ssi f10, %[after], 40\n\t"
	    "ssi f11, %[after], 44\n\t"
	    "ssi f12, %[after], 48\n\t"
	    "ssi f13, %[after], 52\n\t"
	    "ssi f14, %[after], 56\n\t"
	    "ssi f15, %[after], 60\n\t"
	    "rur.fcr %[fcr_after]\n\t"
	    "rur.fsr %[fsr_after]"
	    : [loops] "+r"(loops), [fcr] "=&r"(fcr), [fsr] "=&r"(fsr),
	      [fcr_after] "=&r"(fcr_after), [fsr_after] "=&r"(fsr_after)
	    : [before] "r"(before), [after] "r"(held->after)
	    : "memory");
	held->modes = fcr | fsr;
	held->status = fcr_after | fsr_after;
}

/*
 * The link gives each name an address in the ROM's table of jumps, whose entry
 * loads the routine's own address from the word before it.  The routines lie in
 * three groups, each in a part of the ROM of its own.
 */
extern const uint32_t	__eqdf2[], __gedf2[], __gtdf2[], __ledf2[], __ltdf2[];
extern const uint32_t	__adddf3[], __divdf3[], __extendsfdf2[], __fixdfsi[],
			__subdf3[], __truncdfsf2[];
extern const uint32_t	__divsf3[], __floatsidf[];
/* The chip that the ROM was made for, and its revision. */
extern const uint32_t	_rom_chip_id, _rom_eco_version;

/* Read as a word, as the bus of instructions wants it. */
static uintptr_t
routine_of(const uint32_t *entry)
{
	return (*(const volatile uint32_t *)((uintptr_t)entry -
	    sizeof(uint32_t)));
}

static smlm_zephyr_code_t
range_of(const uint32_t *const entries[], size_t count)
{
	smlm_zephyr_code_t range = { .from = UINTPTR_MAX };

	for (size_t i = 0; i < count; i++) {
		uintptr_t at = routine_of(entries[i]);

		if (at < range.from)
			range.from = at;
		if (at > range.to)
			range.to = at;
	}
	return (range);
}

size_t
smlm_zephyr_float_routines(const char *name,
    smlm_zephyr_code_t ranges[static SMLM_ZEPHYR_DISTURBED_CODE])
{
	static const uint32_t *const compare[] = { __eqdf2, __gedf2, __gtdf2,
	    __ledf2, __ltdf2 };
	static const uint32_t *const compute[] = { __adddf3, __divdf3,
	    __extendsfdf2, __fixdfsi, __subdf3, __truncdfsf2 };
	static const uint32_t *const divide[] = { __divsf3, __floatsidf };

	smlm_port_test_value(name, "rom of chip", _rom_chip_id);
	smlm_port_test_value(name, "rom revision", _rom_eco_version);
	ranges[0] = range_of(compare, sizeof(compare) / sizeof(compare[0]));
	ranges[1] = range_of(compute, sizeof(compute) / sizeof(compute[0]));
	ranges[2] = range_of(divide, sizeof(divide) / sizeof(divide[0]));
	return (3);
}
