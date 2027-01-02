# SPDX-License-Identifier: BSD-2-Clause
#
# What each board that a page draws (page.h) is made of, for the two builds of it: the
# module for WebAssembly (CMakeLists.txt here) and the library for a computer
# (host_tests.cmake).

# The boards by the names of spec/page.  A board's table is board_NAME.c.  Of each, under
# runtime/ports, the directory of its chip's header, chip.h; how many pads that says; the
# file of the arena that the board's own firmware promises a program; and the directory of
# the lists of its contacts.
set(smlm_page_boards pico interstate75w microbit)
set(smlm_page_of_pico rp2/rp2040 30 rp2/rp2040/ready_arena.cmake rp2)
set(smlm_page_of_interstate75w rp2/rp2350 30 rp2/rp2350/ready_arena.cmake rp2/rp2350)
set(smlm_page_of_microbit page/nrf52833 42 zephyr/microbit/ready_arena.cmake zephyr/microbit)

# Adds the board to the target name, with the given definitions for its port.
function(smlm_page_board name board)
	set(page ${CMAKE_CURRENT_FUNCTION_LIST_DIR})
	set(ports ${page}/..)
	list(GET smlm_page_of_${board} 0 chip)
	list(GET smlm_page_of_${board} 1 pads)
	list(GET smlm_page_of_${board} 2 arena)
	list(GET smlm_page_of_${board} 3 lists)
	include(${ports}/${arena})
	target_sources(${name} PRIVATE ${page}/page.c ${page}/light.c
	    ${page}/bench.c ${page}/hand.c ${page}/place.c
	    ${page}/strip.c ${page}/led_line.c
	    ${page}/matrix.c ${page}/panel.c ${page}/panel_line.c ${page}/../pins/hub75.c
	    ${page}/i2c_pair.c ${page}/ssd1306.c
	    ${page}/dht.c ${page}/pulses.c
	    ${page}/microphone.c ${page}/greeting.c ${page}/loudspeaker.c
	    ${smlm_samples_input_sources} ${smlm_samples_output_sources}
	    ${page}/air.c ${page}/parrot.c ${page}/../bluetooth/messages_device.c
	    ${page}/../bluetooth/messages.c
	    ${page}/../bus/bus.c ${page}/../bus/i2c_driver.c
	    ${page}/../bus/pulse_driver.c
	    ${page}/board_${board}.c ${page}/../pins/analog_driver.c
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
	# The page's hub75_list.h stands before the one of the chip's port.
	target_include_directories(${name} PRIVATE ${page} ${page}/../pins ${page}/../bus
	    ${page}/../bluetooth
	    ${page}/../serial ${page}/../readymade ${page}/../rp2
	    ${ports}/${chip} ${ports}/${lists} ${PROJECT_SOURCE_DIR}/src
	    ${smlm_root}/tools/smlm ${smlm_root}/tools/smlm-verify)
	target_include_directories(${name} PUBLIC ${page})
	target_compile_definitions(${name} PRIVATE SMLM_PINS=${pads}
	    SMLM_PAGE_ARENA_BYTES=${SMLM_CHIP_READY_ARENA}
	    "SMLM_READY_RELEASE=\"${SMLM_RELEASE}\"" ${ARGN})
	target_compile_options(${name} PRIVATE ${SMLM_FREESTANDING}
	    -ffunction-sections -fdata-sections)
	smlm_need_kinds("the page's board")
	target_link_libraries(${name} PRIVATE smlm_slot smlmicro smlm_kinds
	    PUBLIC smlm_tables)
endfunction()
