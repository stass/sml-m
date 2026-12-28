# SPDX-License-Identifier: BSD-2-Clause
#
# The ready-made firmware of a board with a USB console of its own: the engine
# and the firmware's loop are in the archive that SMLMICRO_ARCHIVES names first.
cmake_minimum_required(VERSION 3.28)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(smlmicro_ready)

# The loop's archive has the entry; Zephyr wants a source of the application's.
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/none.c "")
target_sources(app PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/none.c)
# The records that the bound of the engine thread's stack reads; what is loaded
# is the same without them.
zephyr_ld_options(-Wl,--emit-relocs)
# What the emulator of the ESP32-S3 cannot show by itself, or a fault: `small_flash` and
# `own_watchdog` give the chip's answer in place of the port's function that the link then
# calls by it, and `deep` is an engine that reaches the end of its stack.
if(SMLM_READY_SEED)
	target_sources(app PRIVATE ${ARCH}/seed_${SMLM_READY_SEED}.c)
	set(replaced_small_flash smlm_zephyr_flash_identity)
	set(replaced_own_watchdog smlm_zephyr_reset_reason)
	set(replaced_deep smlm_zephyr_usb_start)
	zephyr_ld_options(-Wl,--wrap=${replaced_${SMLM_READY_SEED}})
	if(SMLM_READY_SEED STREQUAL "deep")
		zephyr_ld_options(-Wl,--undefined=smlm_seed_erases)
	endif()
endif()
