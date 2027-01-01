# SPDX-License-Identifier: BSD-2-Clause
#
# The RP2350's part of the port's build (../CMakeLists.txt), which includes the
# chip's file of this name: the maps of a firmware's memory in flash and in SRAM
# (SMLM_CHIP_MAP, SMLM_CHIP_SRAM_MAP), the pads that a pin driver counts
# (SMLM_CHIP_PADS), what the port's libraries are made of on this chip, and what begins a
# firmware, by smlm_chip_image.  The firmwares and the tests are in firmwares.cmake.

# Where the core enters the image: on the Arm cores by the vector table, whose reset is
# the port's, and on the RISC-V cores by the first bytes, the core's own code.
set(SMLM_IMAGE_ENTRY smlm_rp2_reset)
if(SMLM_CORE_RESET)
	set(SMLM_IMAGE_ENTRY ${SMLM_CORE_RESET})
endif()
foreach(region IN ITEMS FLASH SRAM)
	set(SMLM_IMAGE_IN ${region})
	string(TOLOWER ${region} name)
	configure_file(${CMAKE_CURRENT_LIST_DIR}/rp2350.ld.in
	    ${CMAKE_CURRENT_BINARY_DIR}/rp2350_${name}.ld @ONLY)
endforeach()
set(SMLM_CHIP_MAP ${CMAKE_CURRENT_BINARY_DIR}/rp2350_flash.ld)
set(SMLM_CHIP_SRAM_MAP ${CMAKE_CURRENT_BINARY_DIR}/rp2350_sram.ld)
set(SMLM_CHIP_PADS 30)

# The seeds of the start: the stack's limit not set, and, refused by the link check,
# phase 1 calling code that is not in SRAM yet.
set(SMLM_CHIP_START_SEEDS guard_off boot_call reset_on_stack)
# What the engine takes beside the pins: the waves, the analog inputs, the
# chip's temperature, the color LEDs and a board's table.
set(SMLM_CHIP_DRIVERS pwm.c analog.c temperature.c color_led.c rp2350/board_pico2.c)
set(SMLM_CHIP_SHARED_DRIVERS ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/temperature_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/color_led.c)
set(SMLM_CHIP_ENGINE_SEEDS)
# The stack of the ready-made firmwares, no more than the greatest bound among them, so
# that the check of the stack's bound refuses a build whose deepest path grew, as by a
# frame that lies there for nothing; and the memory that a program may count on, which is
# 6 KiB at least under what the firmwares of both kinds of cores leave: room for three more
# drivers as large as the largest.
set(SMLM_CHIP_READY_STACK 2944)
if(SMLM_CORE STREQUAL "hazard3")
	set(SMLM_CHIP_READY_STACK 2368)
endif()
include(${CMAKE_CURRENT_LIST_DIR}/ready_arena.cmake)
# The list of what runs once for a firmware that names no other, a test's: that of the
# firmware with the panel, which no other has.  The stack bound refuses one that runs a
# function of the list while an engine runs.
set(SMLM_CHIP_ONCE_LIST ready_interstate75w_panel_test)

# What the port asks of pico-sdk for this chip alone, the last for the panel's block.
set(SMLM_CHIP_SDK_INCLUDES
    ${SMLM_PICO_SDK}/src/common/boot_picobin_headers/include
    ${SMLM_PICO_SDK}/src/common/boot_picoboot_headers/include
    ${SMLM_PICO_SDK}/src/rp2_common/hardware_pio/include)

# Puts into a firmware's first bytes what the boot ROM asks for there, the image
# definition.
function(smlm_chip_image name)
	target_sources(${name} PRIVATE
	    ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/image_definition.c)
endfunction()
