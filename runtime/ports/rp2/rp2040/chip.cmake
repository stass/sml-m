# SPDX-License-Identifier: BSD-2-Clause
#
# The RP2040's part of the port's build (../CMakeLists.txt), which includes the
# chip's file of this name: the map of a firmware's memory (SMLM_CHIP_MAP), the pads
# that a pin driver counts (SMLM_CHIP_PADS), what the port's libraries are made of on this
# chip, and what begins a firmware in flash, by smlm_chip_image.

set(SMLM_CHIP_MAP ${CMAKE_CURRENT_LIST_DIR}/rp2040.ld)
set(SMLM_CHIP_PADS 30)

# The seeds of the start: phase 1 hanging after arming, before the crystal's start;
# the guard set up with the MPU left disabled; a watchdog whose period is shorter than
# the slowest load; and, refused by the link check, phase 1 calling code that is not in
# SRAM yet and reset linked into SRAM.
set(SMLM_CHIP_START_SEEDS early_hang guard_off short_period boot_call reset_in_sram)
# What the engine takes beside the pins, the board's table that most test firmwares
# have, and the seeds of the engine and the drivers.
set(SMLM_CHIP_DRIVERS pwm.c analog.c temperature.c color_led.c board_kb2040.c)
set(SMLM_CHIP_SHARED_DRIVERS ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/temperature_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/color_led.c
    ${PROJECT_SOURCE_DIR}/ports/store/store_check.c
    ${PROJECT_SOURCE_DIR}/ports/store/store_devices.c)
set(SMLM_CHIP_ENGINE_SEEDS passed_unseen lap_unseen sleep_unbounded engine_hang
    exchange_probed exchange_unmasked)
# The stack of the ready-made firmware, no more than the greatest bound among it and
# its variants, so that the check of the stack's bound refuses a build whose deepest path
# grew, as by a frame that lies there for nothing; and the memory that a program may
# count on (SMLM_CHIP_READY_ARENA).
set(SMLM_CHIP_READY_STACK 2448)
include(${CMAKE_CURRENT_LIST_DIR}/ready_arena.cmake)
# The one list of what runs once: the boards' firmwares have the same drivers.
set(SMLM_CHIP_ONCE_LIST ready)

# The stage 2: the boot ROM copies the first 256 bytes of flash into SRAM
# and runs them only when their CRC-32 holds; they set up the flash for
# execute-in-place and enter the firmware.  pico-sdk's source, which the
# board header points at the W25Q080's, is assembled and linked by the
# SDK's linker script, which places it where the boot ROM runs it and
# refuses code longer than 252 bytes.  The port's generator (stage2.rb)
# pads it and appends the CRC, and its test compares the block with the one
# pico-sdk's own tool made (stage2_w25q080.hex).
set(stage2_dir ${SMLM_PICO_SDK}/src/rp2040/boot_stage2)
add_executable(stage2 ${stage2_dir}/compile_time_choice.S)
target_include_directories(stage2 SYSTEM PRIVATE ${smlm_pico_sdk_includes}
    ${stage2_dir}/include ${stage2_dir}/asminclude)
target_link_options(stage2 PRIVATE -nostdlib --ld-path=${SMLM_LLD}
    -Wl,-T,${stage2_dir}/boot_stage2.ld)
set_target_properties(stage2 PROPERTIES SUFFIX .elf LINKER_LANGUAGE C
    LINK_DEPENDS ${stage2_dir}/boot_stage2.ld)
add_custom_command(OUTPUT stage2_code.bin
    COMMAND ${SMLM_OBJCOPY} -O binary $<TARGET_FILE:stage2> stage2_code.bin
    DEPENDS stage2 VERBATIM)
add_custom_command(OUTPUT stage2_block.bin
    COMMAND ${SMLM_RUBY} ${CMAKE_CURRENT_LIST_DIR}/stage2.rb
        stage2_code.bin stage2_block.bin
    DEPENDS stage2_code.bin ${CMAKE_CURRENT_LIST_DIR}/stage2.rb VERBATIM)
add_custom_target(stage2_block ALL DEPENDS stage2_block.bin)
add_test(NAME stage2 COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_LIST_DIR}/test_stage2.rb
    ${CMAKE_CURRENT_BINARY_DIR}/stage2_block.bin)

# Puts at a firmware's start what the boot ROM asks for there: the stage 2.
function(smlm_chip_image name)
	target_sources(${name} PRIVATE
	    ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/stage2_block.c)
	target_compile_options(${name} PRIVATE
	    --embed-dir=${CMAKE_CURRENT_BINARY_DIR})
	add_dependencies(${name} stage2_block)
endfunction()
