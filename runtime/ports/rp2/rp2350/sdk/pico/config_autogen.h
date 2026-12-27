/* SPDX-License-Identifier: BSD-2-Clause */

/*
 * The configuration header pico-sdk's headers include, which its own CMake
 * functions would generate and this port supplies instead: the platform
 * definitions the SDK's CMake would pass for the RP2350 on its Arm cores in
 * their secure state, the chip's package, and the crystal's longer start-up
 * delay, which some boards need and none is hurt by.  No board's header: the
 * firmware's flash is set up by the boot ROM.
 */
#define PICO_NO_HARDWARE	0
#define PICO_ON_DEVICE		1
#define PICO_BUILD		1
#define PICO_RP2040		0
#define PICO_RP2350		1
#ifndef __riscv
#define PICO_RISCV		0
#define PICO_ARM		1
#define PICO_SECURE		1
#else
#define PICO_RISCV		1
#define PICO_ARM		0
#define PICO_SECURE		0
#endif
#define PICO_32BIT		1

#ifndef SMLM_RP2350B
#define PICO_RP2350A		1
#else
#define PICO_RP2350A		0
#endif

#define PICO_XOSC_STARTUP_DELAY_MULTIPLIER	64
