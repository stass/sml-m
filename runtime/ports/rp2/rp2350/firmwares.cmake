# SPDX-License-Identifier: BSD-2-Clause
#
# The RP2350's firmwares, which ../CMakeLists.txt includes with what it defines:
# those of the start, in SRAM alone for a board whose flash is not to be written and
# in flash for the Interstate 75 W; the ready-made firmwares of the Pico 2 and of the
# Interstate 75 W, with their checks; and the seeds of the checks.  On the RISC-V
# cores the same but for what is a core's own, its faults, whose seeds are its own too;
# the panel's test firmwares; and the tests on QEMU, which has no machine with this
# core's interrupt controller.

# What a core has of its own here: the cores that the image definition names, what
# follows a board's name in the identity line, and the cases of a fault.
if(SMLM_CORE STREQUAL "hazard3")
	set(smlm_rp2350_cores riscv)
	set(smlm_rp2350_mode " RISC-V")
	set(smlm_rp2350_faults undefined unaligned own_stack main_stack)
else()
	set(smlm_rp2350_cores arm)
	set(smlm_rp2350_mode)
	set(smlm_rp2350_faults undefined stack_limit main_stack)
endif()

# The image definition, read here from the linked file (image_definition.rb).
function(smlm_rp2350_link name source port deadline_us)
	smlm_rp2_link(${name} ${source} ${port} ${deadline_us} ${ARGN})
	smlm_rp2350_definition(${name})
endfunction()
function(smlm_rp2350_definition name)
	add_test(NAME image_definition_${name} COMMAND ${SMLM_RUBY}
	    ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/image_definition.rb
	    ${smlm_rp2350_cores} $<TARGET_FILE:${name}>)
endfunction()

# The console over another start than the plain one, whose link takes the start's
# library from here first.
function(smlm_rp2350_console_over start)
	add_library(smlm_rp2_${start}_console INTERFACE)
	target_link_libraries(smlm_rp2_${start}_console INTERFACE
	    smlm_rp2_${start} smlm_rp2_console)
endfunction()

# The firmwares of the Interstate 75 W turn its panel dark in their first phase; and each
# start with the seed of a hang while the clocks are set up, and the plain one with that
# of a counter that stands.
set(smlm_rp2350_panel_dark SMLM_RP2350_PANEL)
smlm_rp2_start(panel_dark ${smlm_rp2350_panel_dark})
smlm_rp2_start(clocks_hang SMLM_RP2_SEED_CLOCKS_HANG)
smlm_rp2_start(panel_dark_clocks_hang ${smlm_rp2350_panel_dark}
    SMLM_RP2_SEED_CLOCKS_HANG)
smlm_rp2_start(no_counter SMLM_RP2350_SEED_NO_COUNTER)
foreach(start IN ITEMS panel_dark clocks_hang panel_dark_clocks_hang no_counter
    guard_off boot_call reset_on_stack)
	smlm_rp2350_console_over(${start})
endforeach()

# A firmware of the start for one case (test_start.c), name, in SRAM or in FLASH, over
# the console that port names.  A case of a fault links the record of it, which has a
# stack of its own, or on a RISC-V core the main one from its top.  The run deadline
# leaves the runner its time.
function(smlm_rp2350_case name place port case)
	smlm_rp2350_link(${name} rp2350/test_start.c ${port} 60000000
	    SMLM_RP2350_CASE_${case} ${ARGN})
	if(place STREQUAL "SRAM")
		set_target_properties(${name} PROPERTIES SMLM_IN_SRAM ON)
	endif()
	target_include_directories(${name} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/arm-m)
	if(NOT case STREQUAL "fault")
		smlm_rp2_bound(${name})
		return()
	endif()
	if(SMLM_CORE STREQUAL "hazard3")
		target_sources(${name} PRIVATE ${smlm_core_dir}/fault.c
		    ${smlm_core_dir}/fault_cases.c)
		target_compile_definitions(${name} PRIVATE
		    SMLM_PORT_STACK_TOP=smlm_rp2_stack_top)
		set(bound ${smlm_rp2_image} ${smlm_rp2_stack}
		    SWITCH smlm_hazard3_exception,smlm_rp2_stack_limit,smlm_rp2_stack_top)
		# What overruns a stack has no bound, which its test says.
		if(NOT "${ARGN}" MATCHES "CASE_[a-z]+_stack")
			smlm_stack_bound(${name} ${bound})
			return()
		endif()
		smlm_stack_bound(${name} ${bound} SEED)
		smlm_building_test(${name}_stack ${name}_stack
		    "stack bound: (unknown_stack_write|unbounded_frame): smlm_fault_provoke")
		return()
	endif()
	target_sources(${name} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/arm-m/fault.c
	    ${PROJECT_SOURCE_DIR}/ports/arm-m/fault_cases.c)
	target_include_directories(${name} SYSTEM PRIVATE
	    ${SMLM_PICO_SDK}/src/rp2_common/cmsis/stub/CMSIS/Core/Include
	    ${SMLM_PICO_SDK}/src/rp2_common/cmsis/stub/CMSIS/Device/RP2350)
	smlm_stack_bound(${name} ${smlm_rp2_image} ${smlm_rp2_stack}
	    SWITCH smlm_hard_fault,smlm_rp2350_fault_stack_limit,smlm_rp2350_fault_stack_top)
endfunction()

# Each case for a board whose flash is not to be written, and for the Interstate.
foreach(place_port IN ITEMS "sram|SRAM|"
    "interstate75w|FLASH|panel_dark_")
	string(REPLACE "|" ";" place_port "${place_port}")
	list(GET place_port 0 board)
	list(GET place_port 1 place)
	list(GET place_port 2 start)
	foreach(case IN ITEMS facts nested hang hang_masked)
		smlm_rp2350_case(rp2350_${board}_${case} ${place} ${start}console
		    ${case})
	endforeach()
	foreach(case IN LISTS smlm_rp2350_faults)
		smlm_rp2350_case(rp2350_${board}_${case} ${place} ${start}console
		    fault SMLM_FAULT_CASE_${case})
	endforeach()
	smlm_rp2350_case(rp2350_${board}_clocks_hang ${place}
	    ${start}clocks_hang_console facts)
endforeach()

# The engine's part of the port over the start that turns the panel dark.
add_library(smlm_rp2_panel_dark_engine INTERFACE)
target_link_libraries(smlm_rp2_panel_dark_engine INTERFACE
    smlm_rp2_panel_dark smlm_rp2_engine)
set(smlm_rp2350_hub75 rp2350/hub75_block.c
    ${PROJECT_SOURCE_DIR}/ports/pins/hub75.c)

# The recorder of timed pulses, in SRAM by its entry in the Pico 2's table, and in flash by
# that of the Interstate 75 W, beside the panel.
smlm_rp2_recorder_tests(rp2350_sram rp2350/board_pico2.c recorder_tests)
set_target_properties(${recorder_tests} PROPERTIES SMLM_IN_SRAM ON)
set(name rp2350_interstate75w_recorder)
smlm_rp2_port_test(${name}
    "test_recorder.c;rp2350/board_interstate75w.c;${smlm_rp2350_hub75}"
    panel_dark_engine SMLM_RP2_RECORDER_PANEL)

# The serial lines of the Pico 2, in SRAM; and over a wire from GP2 to GP3 too, pads that
# have the UART by the chip's second function for one.
smlm_rp2_serial_tests(rp2350_sram rp2350/board_pico2.c serial_tests
    "serial_wire_second|SMLM_RP2_SERIAL_WIRE|SMLM_RP2_SERIAL_WRITER=2|SMLM_RP2_SERIAL_READER=3")
set_target_properties(${serial_tests} PROPERTIES SMLM_IN_SRAM ON)

# The analog inputs of the Pico 2, in SRAM.
smlm_rp2_analog_tests(rp2350_sram rp2350/board_pico2.c analog_tests)
set_target_properties(${analog_tests} PROPERTIES SMLM_IN_SRAM ON)

# The PWM outputs of the Pico 2, in SRAM.
smlm_rp2_pwm_tests(rp2350_sram rp2350/board_pico2.c pwm_tests)
set_target_properties(${pwm_tests} PROPERTIES SMLM_IN_SRAM ON)

# What a pad of the Pico 2 does through a reset (test_pad_left.c), in SRAM: a firmware for
# each way that the pad is left, and the one behind it, whose start looks at the pad.
smlm_rp2_start(pads_looked_at SMLM_RP2_LOOK_AT_PADS)
add_library(smlm_rp2_pads_looked_at_engine INTERFACE)
target_link_libraries(smlm_rp2_pads_looked_at_engine INTERFACE
    smlm_rp2_pads_looked_at smlm_rp2_engine)
set(pad_tests)
foreach(test IN ITEMS "pad_held|engine|SMLM_RP2_PAD_CASE=1"
    "pad_held_hang|engine|SMLM_RP2_PAD_CASE=2"
    "pad_isolated_hang|engine|SMLM_RP2_PAD_CASE=3"
    "pad_left|pads_looked_at_engine")
	string(REPLACE "|" ";" definitions "${test}")
	list(POP_FRONT definitions test port)
	smlm_rp2_port_test(rp2350_sram_${test}
	    "rp2350/test_pad_left.c;rp2350/board_pico2.c" ${port} ${definitions})
	list(APPEND pad_tests rp2350_sram_${test})
endforeach()
set_target_properties(${pad_tests} PROPERTIES SMLM_IN_SRAM ON)

# The signal of a strip on the Pico 2's edge, in SRAM.
if(SMLM_APP_IMAGES)
	cmake_path(GET SMLM_APP_IMAGES PARENT_PATH images)
	smlm_rp2_color_led_tests(rp2350_sram rp2350/board_pico2.c ${images}/edge_strip
	    color_led_tests)
	set_target_properties(${color_led_tests} PROPERTIES SMLM_IN_SRAM ON)
endif()
foreach(test IN LISTS recorder_tests serial_tests analog_tests pwm_tests pad_tests
    color_led_tests ITEMS ${name})
	smlm_rp2350_definition(${test})
endforeach()

if(NOT SMLM_CORE STREQUAL "hazard3")
# The panel of the Interstate 75 W (test_panel.c), whose fixed picture stands until the
# run deadline: time for a host to start its run, and for that run.
foreach(case IN ITEMS picture picture_hang)
	set(name rp2350_interstate75w_${case})
	smlm_rp2350_link(${name} rp2350/test_panel.c panel_dark_console 110000000
	    SMLM_RP2350_CASE_${case})
	target_sources(${name} PRIVATE rp2350/hub75_block.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/ports/pins)
	smlm_rp2_bound(${name})
endforeach()

# The panel and the board's color LED together, each through the driver that programs
# use (test_generators.c), over the engine's part of the port for the pins and the
# doorbell.
set(name rp2350_interstate75w_generators)
smlm_rp2350_link(${name} rp2350/test_generators.c panel_dark_engine 60000000)
target_sources(${name} PRIVATE ${smlm_rp2350_hub75})
smlm_rp2_bound(${name})

# The looks at twelve pads beside the panel.
set(name rp2350_interstate75w_looks)
smlm_rp2_looks_figures(${name} panel_dark_engine SMLM_RP2_LOOKS_PANEL)
target_sources(${name} PRIVATE ${smlm_rp2350_hub75})
smlm_rp2350_definition(${name})

# Engines given up while a show of the panel awaits its proof (test_given_up.c).
set(name rp2350_interstate75w_given_up)
smlm_rp2350_link(${name} rp2350/test_given_up.c panel_dark_engine 60000000)
target_sources(${name} PRIVATE ${smlm_rp2350_hub75})
smlm_rp2_bound(${name})

# What the link check refuses: the same with the C library ahead of the port's, whose memory
# functions it then takes.
set(name rp2350_seed_memory_by_bytes)
smlm_rp2350_link(${name} rp2350/test_given_up.c panel_dark_engine 60000000)
target_sources(${name} PRIVATE ${smlm_rp2350_hub75})
target_link_options(${name} PRIVATE ${SMLM_ARM_RUNTIMES}/lib/libc.a)
set_tests_properties(firmware_check_${name} PROPERTIES
    PASS_REGULAR_EXPRESSION "memory_origin: the firmware links libc[.]a[(]memcpy")
endif()

# The seeds: an overrun on a stack whose limit is not set, after which the words
# below have changed; a start that sets no limit, which the facts say, as they do on a
# RISC-V core of one that closes other bytes or half of them; and two that only the
# watchdog ends, a fault before the console and a counter that stands.
if(SMLM_CORE STREQUAL "hazard3")
	smlm_rp2350_case(rp2350_sram_seed_unlocked_guard SRAM console fault
	    SMLM_FAULT_CASE_own_stack SMLM_HAZARD3_SEED_UNLOCKED_GUARD)
	foreach(seed IN ITEMS guard_elsewhere guard_half)
		string(TOUPPER ${seed} definition)
		smlm_rp2_start(${seed} SMLM_HAZARD3_SEED_${definition})
		smlm_rp2350_console_over(${seed})
		smlm_rp2350_case(rp2350_sram_seed_${seed} SRAM ${seed}_console facts)
	endforeach()
else()
	smlm_rp2350_case(rp2350_sram_seed_no_stack_limit SRAM console fault
	    SMLM_FAULT_CASE_stack_limit SMLM_FAULT_SEED_NO_STACK_LIMIT)
endif()
smlm_rp2350_case(rp2350_sram_seed_guard_off SRAM guard_off_console facts)
smlm_rp2350_case(rp2350_sram_seed_early_fault SRAM console fault
    SMLM_FAULT_CASE_undefined SMLM_RP2350_SEED_EARLY_FAULT)
smlm_rp2350_case(rp2350_sram_seed_no_counter SRAM no_counter_console facts)

# A ready-made firmware of a board, with a list of its own of what runs once: the
# boards have different drivers, and a function that a driver of one board runs in an
# interrupt may be called by the start alone in the firmware of another.
function(smlm_rp2350_ready name tables board)
	smlm_rp2_derive_once(${name} "${tables}" "${board}" ${ARGN})
	smlm_rp2_ready(${name} "${tables}" "${board}" ${ARGN})
	set_target_properties(rp2350_${name} PROPERTIES SMLM_ONCE_LIST ${name})
	smlm_rp2350_definition(rp2350_${name}_in_ram)
	smlm_rp2350_definition(rp2350_${name})
	smlm_rp2_once_test(${name})
endfunction()

# The ready-made firmwares.  The Interstate 75 W's start turns the panel dark.  A test
# build of it, which says so in its identity line and has a file of its own name, offers the
# panel to programs too.
set(SMLM_READY_ENGINE panel_dark_engine)
smlm_rp2350_ready(ready_interstate75w_panel_test
    "rp2350/board_interstate75w.c;${smlm_rp2350_hub75}"
    "Interstate 75 W panel test${smlm_rp2350_mode}"
    SMLM_READY_PANEL)
smlm_rp2350_ready(ready_interstate75w rp2350/board_interstate75w.c
    "Interstate 75 W${smlm_rp2350_mode}")
unset(SMLM_READY_ENGINE)
smlm_rp2350_ready(ready_pico2 rp2350/board_pico2.c
    "Raspberry Pi Pico 2${smlm_rp2350_mode}")
# The Pico 2's firmware whose ways into a reset leave the pads as they are: for the board's
# flash while test_pad_left.c looks at what a hang leaves of a pad, and no longer.
smlm_rp2_start(pads_left SMLM_RP2_SEED_PADS_LEFT)
add_library(smlm_rp2_pads_left_engine INTERFACE)
target_link_libraries(smlm_rp2_pads_left_engine INTERFACE
    smlm_rp2_pads_left smlm_rp2_engine)
set(SMLM_READY_ENGINE pads_left_engine)
smlm_rp2_ready(ready_seed_pads_left rp2350/board_pico2.c
    "Raspberry Pi Pico 2 pads left${smlm_rp2350_mode}")
unset(SMLM_READY_ENGINE)
set_target_properties(rp2350_ready_seed_pads_left PROPERTIES SMLM_ONCE_LIST ready_pico2)
smlm_rp2350_definition(rp2350_ready_seed_pads_left)
# The Interstate 75 W has the panel left out of its table, and its test build has it.
smlm_rp2_figures(rp2350_ready_interstate75w_panel_test)
smlm_rp2_figures(rp2350_ready_interstate75w WITHOUT panel)
smlm_rp2_figures(rp2350_ready_pico2)
if(NOT SMLM_CORE STREQUAL "hazard3")
	set(kinds pins inputs pwm analog temperature color_leds i2c serial spi pulses)
	smlm_rp2_figures_without(rp2350/board_pico2.c "Raspberry Pi Pico 2" ${kinds})
	list(TRANSFORM kinds PREPEND rp2350_ready_without_ OUTPUT_VARIABLE names)
	set_target_properties(${names} PROPERTIES SMLM_ONCE_LIST ready_pico2)
	# The slices' driver with a room of its own, which the figures refuse though the
	# arena keeps its floor.
	set(name rp2350_ready_seed_static_room)
	smlm_rp2_ready_for_check(${name} engine "rp2350/board_pico2.c;pwm.c"
	    "Raspberry Pi Pico 2" SMLM_RP2_SEED_STATIC_ROOM)
	set_target_properties(${name} PROPERTIES SMLM_ONCE_LIST ready_pico2)
	smlm_rp2_figures(${name} SEED)
	smlm_building_test(${name}_memory ${name}_memory
	    "driver_data: pwm[.]c keeps 304 bytes of data in RAM for every program, and its line of pwm states 48")
endif()
smlm_rp2_handler_seeds(rp2350/board_pico2.c
    "Raspberry Pi Pico 2${smlm_rp2350_mode}")
set_target_properties(rp2350_ready_unseeded rp2350_ready_seed_priority_apart
    rp2350_ready_seed_kinds_in_handler PROPERTIES SMLM_ONCE_LIST ready_pico2)

# What the checks refuse: a stack below its bound; a call from the first phase into
# code that is not in SRAM yet; a forced reset that uses the stack; an image in SRAM that puts bytes into flash; and an
# image definition that links to where no block is, one for the other cores, and a
# second opening mark.
smlm_rp2350_link(rp2350_seed_small_stack rp2350/test_start.c console 60000000
    SMLM_RP2350_CASE_hang)
set_target_properties(rp2350_seed_small_stack PROPERTIES SMLM_STACK_BYTES 256)
smlm_rp2_bound(rp2350_seed_small_stack "stack_below_bound: the main stack")
smlm_rp2_link(rp2350_seed_boot_call rp2350/test_start.c boot_call_console
    60000000 SMLM_RP2350_CASE_hang)
set_tests_properties(firmware_check_rp2350_seed_boot_call PROPERTIES
    PASS_REGULAR_EXPRESSION "boot_calls: smlm_rp2_reset calls")
smlm_rp2_link(rp2350_seed_reset_on_stack rp2350/test_start.c reset_on_stack_console
    60000000 SMLM_RP2350_CASE_hang)
set_tests_properties(firmware_check_rp2350_seed_reset_on_stack PROPERTIES
    PASS_REGULAR_EXPRESSION "reset_stackless: smlm_rp2_force_reset uses the stack")
smlm_rp2_link(rp2350_seed_flash_bytes rp2350/test_start.c console 60000000
    SMLM_RP2350_CASE_hang SMLM_RP2350_SEED_FLASH_BYTES)
set_target_properties(rp2350_seed_flash_bytes PROPERTIES SMLM_IN_SRAM ON)
set_tests_properties(firmware_check_rp2350_seed_flash_bytes PROPERTIES
    PASS_REGULAR_EXPRESSION "one_memory: an image in SRAM puts bytes at 0x10100000")
foreach(seed_finding IN ITEMS "links_elsewhere|the block links to 0x"
    "other_cores|the block is no executable for the"
    "second_mark|the word that opens a block stands at")
	string(REPLACE "|" ";" seed_finding "${seed_finding}")
	list(GET seed_finding 0 seed)
	list(GET seed_finding 1 finding)
	string(TOUPPER ${seed} definition)
	smlm_rp2350_link(rp2350_seed_${seed} rp2350/test_start.c console 60000000
	    SMLM_RP2350_CASE_hang SMLM_RP2350_SEED_${definition})
	set_tests_properties(image_definition_rp2350_seed_${seed} PROPERTIES
	    PASS_REGULAR_EXPRESSION "${finding}")
endforeach()

# An interrupts' entry that takes more of the stack than the one that ships.
if(SMLM_CORE STREQUAL "hazard3")
	smlm_rp2_start(large_entry SMLM_HAZARD3_SEED_LARGE_ENTRY)
	add_library(smlm_rp2_large_entry_engine INTERFACE)
	target_link_libraries(smlm_rp2_large_entry_engine INTERFACE
	    smlm_rp2_large_entry smlm_rp2_engine)
	set(name rp2350_ready_seed_large_entry)
	smlm_rp2_ready_overfull(${name} rp2350_ready_unseeded large_entry_engine
	    rp2350/board_pico2.c "Raspberry Pi Pico 2${smlm_rp2350_mode}")
	set_target_properties(${name} PROPERTIES SMLM_ONCE_LIST ready_pico2)
	return()
endif()

# Tests on the QEMU machine that qualifies the core's floating-point helpers, each with
# its seeds: the chip's maps and the order of the arming's writes (test_chip.c), for each
# of the two packages, with a watchdog armed before the power manager's clock is switched
# and, under the pads of the larger package, the RP2040's map of PWM counters; and the
# panel's list, its stop and the port's quiesce (test_hub75_block.c), with a stop that does
# not wait until both channels rest, one that looks only once, a quiesce that leaves
# the list going round, and a port that is quiet while the list is sent; and the place of
# a strip of color LEDs (test_strip_block.c), with a clearing by the longest strip that the
# generator takes and a quiesce that turns off the line of a frame that is out or of a
# turn of timed pulses; and the pads of a serial line (test_uart_block.c), with one that
# is pulled down behind the UART; and the PWM outputs (test_pwm_block.c), for both
# packages, with a load that writes the level before the counter, one that does not stop
# the slice, a word followed whose load nobody waits for, a quiesce that leaves a load due,
# and a slice left on the pad that the engine before held; and the analog inputs and the
# chip's temperature (test_analog_block.c), for both packages, with a wait for the
# converter's flag, which meets the test's deadline, a conversion's word without the
# sensor's bias, and a claim that does not wait for the converter; and the pads at each reset that the firmware makes
# (test_forced_reset.c), for both packages and a board with a panel, with a reset that
# leaves the pads as they were and one that lets a handler in behind their rest.
foreach(test IN ITEMS "chip|chip||" "chip_larger|chip||SMLM_RP2350B"
    "chip_seed_powman_late|chip|armed before the power manager left|SMLM_RP2350_SEED_POWMAN_LATE"
    "chip_seed_rp2040_counters|chip|a pad's PWM counter is another|SMLM_RP2350B;SMLM_RP2350_SEED_RP2040_COUNTERS"
    "hub75_block|hub75_block||"
    "hub75_block_seed_stop_unconfirmed|hub75_block|moves after the stop|SMLM_HUB75_SEED_STOP_UNCONFIRMED"
    "hub75_block_seed_one_pass|hub75_block|moves after the stop|SMLM_HUB75_SEED_ONE_PASS"
    "hub75_block_seed_panel_walks|hub75_block|moves after the quiesce|SMLM_RP2_SEED_PANEL_WALKS"
    "hub75_block_seed_panel_unasked|hub75_block|a channel reads memory that was handed on|SMLM_RP2_SEED_PANEL_UNASKED"
    "strip_block|strip_block||"
    "strip_block_seed_longest_cleared|strip_block|a word outside the place changed|SMLM_RP2_SEED_LONGEST_CLEARED"
    "strip_block_seed_frame_cut|strip_block|quiet while a frame is out|SMLM_RP2_SEED_FRAME_CUT"
    "strip_block_seed_turn_cut|strip_block|quiet while a driver has the arena|SMLM_RP2_SEED_TURN_CUT"
    "uart_block|uart_block||"
    "uart_block_seed_pad_falls|uart_block|falls behind the UART|SMLM_RP2_SEED_PAD_FALLS"
    "pwm_block|pwm_block||" "pwm_block_larger|pwm_block||SMLM_RP2350B"
    "pwm_block_seed_level_first|pwm_block|a write of a load raises the pad|SMLM_RP2_SEED_LEVEL_FIRST"
    "pwm_block_seed_slice_runs_on|pwm_block|a load writes to a slice that runs|SMLM_RP2_SEED_SLICE_RUNS_ON"
    "pwm_block_seed_every_word_followed|pwm_block|leads into a given-up arena was followed|SMLM_RP2_SEED_EVERY_WORD_FOLLOWED"
    "pwm_block_seed_load_left_due|pwm_block|asked for its wrap behind the quiesce|SMLM_RP2_SEED_LOAD_LEFT_DUE"
    "pwm_block_seed_slice_left_on_pad|pwm_block|has the slice behind the next one's configuration|SMLM_RP2_SEED_SLICE_LEFT_ON_PAD"
    "analog_block|analog_block||" "analog_block_larger|analog_block||SMLM_RP2350B"
    "analog_block_seed_wait_unbounded|analog_block|a sensor that never answers|SMLM_RP2_SEED_WAIT_UNBOUNDED"
    "analog_block_seed_no_bias|analog_block|a word of the converter without the sensor's bias|SMLM_RP2_SEED_NO_BIAS"
    "analog_block_seed_cold|analog_block|a converter is claimed as it comes on|SMLM_RP2_SEED_CONVERTER_COLD"
    "forced_reset|forced_reset||" "forced_reset_larger|forced_reset||SMLM_RP2350B"
    "forced_reset_panel|forced_reset||SMLM_RP2350_PANEL"
    "forced_reset_seed_pads_left|forced_reset|a pad is not at rest|SMLM_RP2_SEED_PADS_LEFT"
    "forced_reset_seed_handler_behind_rest|forced_reset|a handler ran behind the rest|SMLM_RP2_SEED_HANDLER_BEHIND_REST")
	string(REPLACE "|" ";" test "${test}")
	list(POP_FRONT test name source finding)
	set(name rp2350_test_${name})
	add_executable(${name} rp2350/test_${source}.c)
	target_compile_options(${name} PRIVATE ${SMLM_FREESTANDING})
	target_compile_definitions(${name} PRIVATE ${test})
	target_include_directories(${name} SYSTEM PRIVATE ${smlm_rp2_includes}
	    ${SMLM_PICO_SDK}/src/rp2_common/hardware_pwm/include)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
	    ${smlm_chip_dir} ${smlm_core_dir} ${PROJECT_SOURCE_DIR}/ports/arm-m
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/ports/bus
	    ${PROJECT_SOURCE_DIR}/ports/serial
	    ${PROJECT_SOURCE_DIR}/include)
	target_link_libraries(${name} PRIVATE smlm_run_lines)
	set(scripts ${smlm_core_dir}/an505.ld
	    ${PROJECT_SOURCE_DIR}/ports/arm-m/qualify_float_helpers.ld)
	if(source MATCHES "_block$")
		if(source STREQUAL "hub75_block")
			target_sources(${name} PRIVATE
			    ${PROJECT_SOURCE_DIR}/ports/pins/hub75.c)
		elseif(source STREQUAL "pwm_block")
			# The pins' driver is held to the package's count of pads.
			set(pads 30)
			if("SMLM_RP2350B" IN_LIST test)
				set(pads 48)
			endif()
			target_sources(${name} PRIVATE
			    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c)
			target_compile_definitions(${name} PRIVATE SMLM_PINS=${pads})
		endif()
		target_sources(${name} PRIVATE
		    ${PROJECT_SOURCE_DIR}/ports/pins/color_led.c
		    ${PROJECT_SOURCE_DIR}/ports/arm-m/memory.c)
		target_link_libraries(${name} PRIVATE smlmicro smlm_kinds)
		list(INSERT scripts 1
		    ${CMAKE_CURRENT_SOURCE_DIR}/rp2350/test_block.ld)
	endif()
	if(source STREQUAL "forced_reset")
		target_sources(${name} PRIVATE console.c)
		target_include_directories(${name} SYSTEM PRIVATE ${SMLM_TINYUSB}/src
		    ${SMLM_PICO_SDK}/src/common/pico_usb_reset_interface_headers/include)
	endif()
	set(end --timeout 60)
	if(name STREQUAL "rp2350_test_analog_block_seed_wait_unbounded")
		# It gets as far as the finding, and the runner ends it.
		set(end --timeout 10 --expect-status 124 --expect-text "${finding}")
		set(finding)
	endif()
	list(JOIN scripts ",-T," flags)
	target_link_options(${name} PRIVATE -nostdlib --ld-path=${SMLM_LLD}
	    -Wl,-T,${flags} -Wl,--gc-sections)
	set_target_properties(${name} PROPERTIES SUFFIX .elf
	    LINK_DEPENDS "${scripts}")
	add_test(NAME qemu_${name} COMMAND ${SMLM_RUBY}
	    ${PROJECT_SOURCE_DIR}/ports/an547/qemu_run.rb
	    --qemu ${SMLM_QEMU} --machine mps2-an505 ${end}
	    --log ${CMAKE_CURRENT_BINARY_DIR}/${name}.log
	    $<TARGET_FILE:${name}>)
	if(finding)
		set_tests_properties(qemu_${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "${finding}")
	endif()
endforeach()

# The half of the rig that cuts a Pico's power (cut/README.md), on a Pico 2: in SRAM, so
# that it leaves the board's flash as it was.
if(NOT SMLM_CORE STREQUAL "hazard3")
	smlm_rp2350_link(rp2350_cut_board cut/cut_board.c console SMLM_NEVER)
	target_sources(rp2350_cut_board PRIVATE analog.c)
	target_include_directories(rp2350_cut_board PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/arm-m ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/bus ${PROJECT_SOURCE_DIR}/ports/serial
	    ${PROJECT_SOURCE_DIR}/ports/store)
	target_link_libraries(rp2350_cut_board PRIVATE smlm_kinds smlm_store)
	set_target_properties(rp2350_cut_board PROPERTIES SMLM_IN_SRAM ON)
	smlm_rp2_bound(rp2350_cut_board)
endif()
