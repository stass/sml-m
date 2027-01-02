# SPDX-License-Identifier: BSD-2-Clause
#
# The ready-made firmware of a board with a USB console of its own: the engine
# and the firmware's loop are in the archive that SMLMICRO_ARCHIVES names first.
cmake_minimum_required(VERSION 3.28)
include(${CMAKE_CURRENT_SOURCE_DIR}/../../vendor_libraries.cmake)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(smlmicro_ready)

# The loop's archive has the entry; Zephyr wants a source of the application's.
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/none.c "")
target_sources(app PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/none.c)
# The records that the bound of the engine thread's stack reads; what is loaded
# is the same without them.
zephyr_ld_options(-Wl,--emit-relocs)
# A source of a module that asserts has its own path in the firmware: it is given from the
# module's name on, since a person's file tells nothing of the computer that built it.
foreach(module IN LISTS ZEPHYR_MODULES)
	string(REGEX REPLACE "^.*/([^/]+)-[0-9a-f]+$" "\\1" name ${module})
	if(NOT name STREQUAL module)
		zephyr_compile_options(-fmacro-prefix-map=${module}=${name})
	endif()
endforeach()
# The Bangle.js 2's firmware on an nRF52840 Dongle: the hand that nobody is near to lend
# it, and measures, each in place of a function of the controller's or of ours that it calls.
if(SMLMICRO_BANGLEJS2_ON_DONGLE)
	set(on_dongle ${CMAKE_CURRENT_SOURCE_DIR}/../banglejs2_dongle)
	target_sources(app PRIVATE ${on_dongle}/hand.c ${on_dongle}/measures.c)
	target_include_directories(app PRIVATE ${on_dongle}/../.. ${on_dongle}/../../banglejs2)
	if(SMLM_ON_DONGLE_SEED)
		target_compile_definitions(app PRIVATE
		    SMLM_ON_DONGLE_SEED_${SMLM_ON_DONGLE_SEED})
	endif()
	foreach(measured IN ITEMS lll_preempt_calc radio_is_ready smlm_analog_count
	    z_impl_k_poll_signal_raise smlm_zephyr_fault_record)
		zephyr_ld_options(-Wl,--wrap=${measured})
	endforeach()
endif()
# What the emulator of the ESP32-S3 cannot show by itself, or a fault: `small_flash` and
# `own_watchdog` give the chip's answer in place of the port's function that the link then
# calls by it, and `deep` is an engine that reaches the end of its stack.  `busy`, `masked`
# and `halted` are ways to fail that a board alone shows, and so are `asserts` and
# `unwatched` on Nordic's.
if(SMLM_READY_SEED)
	set(source ${SMLM_READY_SEED})
	if(SMLM_READY_SEED MATCHES "^(busy|masked|halted|asserts|unwatched)$")
		set(source fails)
		set(replaced_${SMLM_READY_SEED} smlm_zephyr_watchdog_feed)
		if(ARCH STREQUAL "arm")
			list(APPEND replaced_${SMLM_READY_SEED} smlm_zephyr_arena)
			target_include_directories(app PRIVATE
			    ${CMAKE_CURRENT_SOURCE_DIR}/../..
			    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include)
		endif()
		if(SMLM_READY_SEED STREQUAL "unwatched")
			list(APPEND replaced_unwatched smlm_zephyr_watchdog_start)
		endif()
		string(TOUPPER SMLM_FAILS_${SMLM_READY_SEED} fails)
		target_compile_definitions(app PRIVATE ${fails})
	endif()
	target_sources(app PRIVATE ${ARCH}/seed_${source}.c)
	set(replaced_small_flash smlm_zephyr_flash_identity)
	set(replaced_own_watchdog smlm_zephyr_reset_reason)
	set(replaced_deep smlm_zephyr_usb_start)
	foreach(replaced IN LISTS replaced_${SMLM_READY_SEED})
		zephyr_ld_options(-Wl,--wrap=${replaced})
	endforeach()
	if(SMLM_READY_SEED STREQUAL "deep")
		zephyr_ld_options(-Wl,--undefined=smlm_seed_erases)
	endif()
endif()
