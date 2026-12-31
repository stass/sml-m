# SPDX-License-Identifier: BSD-2-Clause
#
# What the board that a page draws (page.h) is made of, for the two builds of it: the
# module for WebAssembly (CMakeLists.txt here) and the library for a computer
# (host_tests.cmake).

# The arena is what the board's own firmware promises a program.
include(${CMAKE_CURRENT_LIST_DIR}/../rp2/rp2040/ready_arena.cmake)

# Adds the board to the target name, with the given definitions for its port.  A Pico
# has the 30 GPIOs of its chip.
function(smlm_page_board name)
	set(page ${CMAKE_CURRENT_FUNCTION_LIST_DIR})
	target_sources(${name} PRIVATE ${page}/page.c ${page}/light.c
	    ${page}/bench.c ${page}/hand.c ${page}/place.c
	    ${page}/strip.c ${page}/led_line.c
	    ${page}/i2c_pair.c ${page}/ssd1306.c
	    ${page}/dht.c ${page}/pulses.c
	    ${page}/../bus/bus.c ${page}/../bus/i2c_driver.c
	    ${page}/../bus/pulse_driver.c
	    ${page}/board_pico.c ${page}/../pins/analog_driver.c
	    ${page}/../pins/color_led.c ${page}/../pins/input_driver.c
	    ${page}/../pins/pin_driver.c
	    ${page}/../pins/pwm_driver.c
	    ${page}/../readymade/start.c)
	# smlm's words, by the report of a board's firmware.
	target_sources(${name} PRIVATE ${page}/page_words.c
	    ${page}/../readymade/report.c)
	foreach(source IN ITEMS smlm/fault_words.c smlm/heap_words.c smlm/places.c
	    smlm/program_words.c smlm/source_map.c smlm-verify/sink.c
	    smlm-verify/untrusted_text.c smlm-verify/verdict_words.c)
		target_sources(${name} PRIVATE ${smlm_root}/tools/${source})
	endforeach()
	target_include_directories(${name} PRIVATE ${page}/../pins ${page}/../bus
	    ${page}/../serial ${page}/../readymade ${page}/../rp2
	    ${page}/../rp2/rp2040 ${PROJECT_SOURCE_DIR}/src
	    ${smlm_root}/tools/smlm ${smlm_root}/tools/smlm-verify)
	target_include_directories(${name} PUBLIC ${page})
	target_compile_definitions(${name} PRIVATE SMLM_PINS=30
	    SMLM_PAGE_ARENA_BYTES=${SMLM_CHIP_READY_ARENA}
	    "SMLM_READY_RELEASE=\"${SMLM_RELEASE}\"" ${ARGN})
	target_compile_options(${name} PRIVATE ${SMLM_FREESTANDING}
	    -ffunction-sections -fdata-sections)
	smlm_need_kinds("the page's board")
	target_link_libraries(${name} PRIVATE smlm_slot smlmicro smlm_kinds
	    PUBLIC smlm_tables)
endfunction()
