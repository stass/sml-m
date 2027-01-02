# SPDX-License-Identifier: BSD-2-Clause
#
# The rp2 port's host tests, built for the machine the build runs on: the
# bound on the USB host's control requests (control.h), whose seeds drop a
# bound; the counts of a PWM wave (pwm_wave.h); what a start copies of the drivers'
# row (copy_row.c); which Pico the firmware runs on (which_pico.c); the start of chance
# (chance.c); the refusal of a board's file that names another chip than the build's;
# what a PWM output keeps (pwm.c); the input pins' interrupts (input.c); and the I2C bus
# (i2c.c).
# Each seed's test must fail.

foreach(variant IN ITEMS plain SEED_DIRECTION_IGNORED SEED_ENDPOINT_IGNORED)
	set(name rp2_control_${variant})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_control.c)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR})
	add_test(NAME ${name} COMMAND ${name})
	if(NOT variant STREQUAL plain)
		target_compile_definitions(${name} PRIVATE SMLM_RP2_${variant})
		set_tests_properties(${name} PROPERTIES WILL_FAIL ON)
	endif()
endforeach()

# The counts of a wave under each chip's clock (pwm_wave.h).  Its seeds make a high
# time one count longer, and, on the chip whose cycle is no whole number of
# nanoseconds, round the cycle to one.
foreach(test IN ITEMS "rp2040|plain" "rp2040|SEED_HIGH_ONE_OFF" "rp2350|plain"
    "rp2350|SEED_HIGH_ONE_OFF" "rp2350|SEED_CYCLE_ROUNDED")
	string(REPLACE "|" ";" test "${test}")
	list(POP_FRONT test chip variant)
	set(name ${chip}_pwm_wave_${variant})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_pwm_wave.c)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/${chip})
	string(TOUPPER SMLM_TEST_${chip} under_test)
	target_compile_definitions(${name} PRIVATE ${under_test})
	add_test(NAME ${name} COMMAND ${name})
	if(NOT variant STREQUAL plain)
		target_compile_definitions(${name} PRIVATE SMLM_RP2_${variant})
		set_tests_properties(${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "another wave: 1500000 high of 20000000")
	endif()
endforeach()

# What a start copies of the drivers' row (copy_row.c).  Its seeds give a kind
# the part before its own, and copy the row's first bytes wherever the copy starts.
foreach(variant IN ITEMS plain SEED_PART_TOO_NEAR SEED_ROW_FROM_ITS_START)
	set(name rp2_copy_row_${variant})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_copy_row.c
	    ${CMAKE_CURRENT_LIST_DIR}/copy_row.c)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${PROJECT_SOURCE_DIR}/include)
	add_test(NAME ${name} COMMAND ${name})
	if(NOT variant STREQUAL plain)
		target_compile_definitions(${name} PRIVATE SMLM_RP2_${variant})
		set_tests_properties(${name} PROPERTIES WILL_FAIL ON)
	endif()
endforeach()

# The look at the start that tells a Pico from a Pico W (which_pico.c), over a
# model of each board; its seeds leave out the pad's pull-up, and the step that
# gives the wireless chip's power pin to the processor.
smlm_need_kinds("the rp2 port's host tests")
foreach(variant IN ITEMS plain SEED_NO_PULL_UP SEED_POWER_NOT_TAKEN)
	set(name rp2040_which_pico_${variant})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_which_pico.c
	    ${CMAKE_CURRENT_LIST_DIR}/which_pico.c)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/rp2040 ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/bus ${PROJECT_SOURCE_DIR}/ports/serial)
	target_link_libraries(${name} PRIVATE smlmicro smlm_kinds smlm_run_lines)
	add_test(NAME ${name} COMMAND ${name})
	if(NOT variant STREQUAL plain)
		target_compile_definitions(${name} PRIVATE SMLM_RP2_${variant})
		set_tests_properties(${name} PROPERTIES WILL_FAIL ON)
	endif()
endforeach()

# The start of chance (chance.c) over a source that the test plays.  Its seeds wait for
# the source without a bound, and take the stated start though the source answered.
foreach(seed_case IN ITEMS "" "SEED_CHANCE_UNBOUNDED|a wait past the limit"
    "SEED_CHANCE_UNHEARD|the source answered and was not heard")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(POP_FRONT seed_case seed)
	set(name rp2_chance)
	if(seed)
		string(TOLOWER "rp2_chance_${seed}" name)
	endif()
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_chance.c
	    ${CMAKE_CURRENT_LIST_DIR}/chance.c)
	target_compile_options(${name} PRIVATE
	    -include ${CMAKE_CURRENT_LIST_DIR}/chance_model.h)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/rp2040)
	target_link_libraries(${name} PRIVATE smlmicro smlm_run_lines)
	add_test(NAME ${name} COMMAND ${name})
	if(seed)
		target_compile_definitions(${name} PRIVATE SMLM_RP2_${seed})
		set_tests_properties(${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "${seed_case}")
	endif()
endforeach()

# Over a flash that is memory (flash_model.c): the operations on the ranges that a board
# keeps (flash.c), with seeds that leave the interrupts on, let one unit more through, hold
# the store's range to the rows' bound, feed no watchdog, keep what the cache held, go on
# without the way back to reading in place, compare nothing behind a write, and begin beside
# a transfer of the DMA that reads the flash; and the store's operations in the passes of a
# loop (keep.c) and its room (keep_arena.c), with seeds that take a write that reads back
# otherwise for done, and that leave the room in the engine's arena; and the log's beside
# them (keep_rows.c), with seeds that take two operations in a pass and carry
# out the log's on the store's range.
foreach(seed_case IN ITEMS "flash_range" "keep" "keep_rows"
    "flash_range|SEED_FLASH_UNMASKED|an interrupt is on in the span"
    "flash_range|SEED_FLASH_UNIT_BEYOND|a place outside the ranges"
    "flash_range|SEED_FLASH_OTHER_BOUND|an erase past the range is not refused"
    "flash_range|SEED_FLASH_UNFED|the watchdog ends an operation"
    "flash_range|SEED_FLASH_CACHE_KEPT|the cache holds what the flash held"
    "flash_range|SEED_FLASH_NO_RETURN|interrupts are on before the flash is read in place"
    "flash_range|SEED_FLASH_NOT_COMPARED|a write that the flash did not take passes for done"
    "flash_range|SEED_FLASH_BESIDE_DMA|the DMA reads a flash that does not answer"
    "keep|SEED_KEEP_DIFFERENT|a write that reads back otherwise passes for done"
    "keep|SEED_KEEP_IN_ARENA|the arena lies over what a program keeps"
    "keep_rows|SEED_ROWS_TWICE|a pass takes two"
    "keep_rows|SEED_ROWS_ONE_RANGE|an erased range is not read")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(POP_FRONT seed_case test seed)
	set(name rp2_${test})
	if(seed)
		string(TOLOWER "rp2_${test}_${seed}" name)
	endif()
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_${test}.c
	    ${CMAKE_CURRENT_LIST_DIR}/flash.c ${CMAKE_CURRENT_LIST_DIR}/flash_model.c
	    ${CMAKE_CURRENT_LIST_DIR}/held.c)
	if(test MATCHES "^keep")
		target_sources(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/keep.c)
		target_link_libraries(${name} PRIVATE smlm_store_devices)
	endif()
	if(test STREQUAL "keep")
		target_sources(${name} PRIVATE
		    ${CMAKE_CURRENT_LIST_DIR}/keep_arena.c)
		target_include_directories(${name} PRIVATE
		    ${PROJECT_SOURCE_DIR}/ports/pins)
	endif()
	if(test STREQUAL "keep_rows")
		target_sources(${name} PRIVATE
		    ${CMAKE_CURRENT_LIST_DIR}/keep_rows.c)
		target_link_libraries(${name} PRIVATE smlm_range_turn)
	endif()
	target_compile_options(${name} PRIVATE
	    -include ${CMAKE_CURRENT_LIST_DIR}/flash_model.h)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/host
	    ${CMAKE_CURRENT_LIST_DIR} ${CMAKE_CURRENT_LIST_DIR}/rp2040
	    ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_store smlmicro smlm_tables)
	add_test(NAME ${name} COMMAND ${name})
	if(seed)
		target_compile_definitions(${name} PRIVATE SMLM_RP2_${seed})
		set_tests_properties(${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "${seed_case}")
	endif()
endforeach()

# The rig that cuts a Pico's power (cut/README.md), played: the computer's program over the
# firmwares of both boards as they are.  The seed is a Pico that writes a byte more than it
# was asked for, in the page behind; and a byte that the line damages is no breach.
find_package(Threads REQUIRED)
foreach(seed_case IN ITEMS "|no breach" "_seed_spills|breach: confined")
	string(REGEX MATCH "^([^|]*)[|](.*)$" seed_case "${seed_case}")
	set(name rp2_cut_rig${CMAKE_MATCH_1})
	set(wanted "${CMAKE_MATCH_2}")
	add_library(${name}_pico OBJECT ${CMAKE_CURRENT_LIST_DIR}/cut/cut_pico.c)
	target_compile_definitions(${name}_pico PRIVATE
	    smlm_rp2_main=smlm_cut_pico_main
	    smlm_rp2_run_deadline_us=smlm_cut_pico_deadline_us)
	if(CMAKE_MATCH_1)
		target_compile_definitions(${name}_pico PRIVATE
		    SMLM_RP2_SEED_CUT_SPILLS)
	endif()
	add_library(${name}_board OBJECT ${CMAKE_CURRENT_LIST_DIR}/cut/cut_board.c)
	target_compile_definitions(${name}_board PRIVATE
	    smlm_rp2_main=smlm_cut_board_main)
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/cut/test_rig.c
	    ${CMAKE_CURRENT_LIST_DIR}/flash.c ${CMAKE_CURRENT_LIST_DIR}/held.c)
	foreach(part IN ITEMS ${name}_pico ${name}_board ${name})
		target_compile_options(${part} PRIVATE
		    -include ${CMAKE_CURRENT_LIST_DIR}/cut/rig_model.h)
		target_compile_definitions(${part} PRIVATE SMLM_RP2_BUILD=0x1234u
		    SMLM_RP2_RUN_DEADLINE_US=SMLM_NEVER)
		target_include_directories(${part} PRIVATE
		    ${CMAKE_CURRENT_LIST_DIR}/cut ${CMAKE_CURRENT_LIST_DIR}/host
		    ${CMAKE_CURRENT_LIST_DIR} ${CMAKE_CURRENT_LIST_DIR}/rp2040)
		target_link_libraries(${part} PRIVATE smlmicro smlm_run_lines)
	endforeach()
	target_link_libraries(${name} PRIVATE ${name}_pico ${name}_board
	    Threads::Threads)
	add_test(NAME ${name} COMMAND ${SMLM_RUBY}
	    ${CMAKE_CURRENT_LIST_DIR}/cut/test_rig.rb $<TARGET_FILE:${name}> 24)
	set_tests_properties(${name} PROPERTIES TIMEOUT 300
	    PASS_REGULAR_EXPRESSION "${wanted}"
	    FAIL_REGULAR_EXPRESSION "a run that met no operation")
endforeach()
add_test(NAME rp2_cut_rig_damaged_line COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_LIST_DIR}/cut/test_rig.rb $<TARGET_FILE:rp2_cut_rig> 24 20000)
set_tests_properties(rp2_cut_rig_damaged_line PROPERTIES TIMEOUT 300
    PASS_REGULAR_EXPRESSION "trouble: a line of the Pico's came damaged")

# One source of the port sends flash commands at run time, the operations': no other file
# includes their way to the boot ROM's routines, makes one of its own or names the flash's
# interface, but for the start, whose way is to the loader, and the probe of the flash.
# The seeds are sources that do.
set(smlm_rp2_flash_sources
    flash.c,test_flash_range.c,rp2040/flash_block.h,rp2040/chip_start.h,test_seeds.c)
add_test(NAME rp2_flash_chokepoint COMMAND ${SMLM_RUBY}
    ${PROJECT_SOURCE_DIR}/test/chokepoint_check.rb rp2_flash
    ${CMAKE_CURRENT_LIST_DIR} ${smlm_rp2_flash_sources})
add_test(NAME rp2_flash_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${PROJECT_SOURCE_DIR}/test/chokepoint_check.rb rp2_flash
    ${PROJECT_SOURCE_DIR}/test/chokepoint_seeds/rp2_flash flash.c)
set_tests_properties(rp2_flash_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION "interface[.]c: .*routines[.]c: .*table[.]c: ")

# The driver of the PWM outputs over a model of the slices, for the RP2040 and for each
# package of the RP2350: the place of an output, an engine that is given up with loads
# due, and two engines in turn on the pads of one slice.  Its seeds follow the word of
# every slice at the interrupt of one; leave the slice on the pad that the first engine
# held; and give the larger package the smaller one's map of slices, by which GP40 does
# not find GP32.
foreach(test IN ITEMS "rp2040_pwm_places_plain|rp2040||" "rp2350_pwm_places_plain|rp2350||"
    "rp2350b_pwm_places_plain|rp2350||SMLM_RP2350B"
    "rp2040_pwm_places_seed_every_word_followed|rp2040|a pad that the chip has|SMLM_RP2_SEED_EVERY_WORD_FOLLOWED"
    "rp2040_pwm_places_seed_slice_left_on_pad|rp2040|pad carries the next one's wave|SMLM_RP2_SEED_SLICE_LEFT_ON_PAD"
    "rp2350b_pwm_places_seed_rp2040_counters|rp2350|pad at the next one's configuration|SMLM_RP2350B;SMLM_RP2350_SEED_RP2040_COUNTERS")
	string(REPLACE "|" ";" test "${test}")
	list(POP_FRONT test name chip finding)
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_pwm_places.c
	    ${CMAKE_CURRENT_LIST_DIR}/pwm.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c)
	target_compile_options(${name} PRIVATE
	    -include ${CMAKE_CURRENT_LIST_DIR}/pwm_model.h)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/${chip} ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/bus ${PROJECT_SOURCE_DIR}/ports/serial)
	target_compile_definitions(${name} PRIVATE ${test})
	target_link_libraries(${name} PRIVATE smlmicro smlm_kinds smlm_run_lines)
	add_test(NAME ${name} COMMAND ${name})
	if(finding)
		set_tests_properties(${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "${finding}")
	endif()
endforeach()

# The input pins over a model of the GPIO bank: what a wire costs in interrupts, and
# that no change is lost.  Its seeds ask for a level, which is gone with its pulse;
# do not look at the pin once its edges are cleared; leave the edges from before; and
# take back in the handler what came since its look.
foreach(variant IN ITEMS plain SEED_INPUT_LEVEL SEED_INPUT_UNSEEN SEED_INPUT_STALE
    SEED_INPUT_LOOKED_TWICE)
	string(TOLOWER ${variant} name)
	set(name rp2_input_bank_${name})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_input_bank.c
	    ${CMAKE_CURRENT_LIST_DIR}/input.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c)
	target_compile_options(${name} PRIVATE
	    -include ${CMAKE_CURRENT_LIST_DIR}/input_model.h)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/rp2040 ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/bus ${PROJECT_SOURCE_DIR}/ports/serial)
	target_link_libraries(${name} PRIVATE smlmicro smlm_kinds smlm_run_lines)
	add_test(NAME ${name} COMMAND ${name})
	if(NOT variant STREQUAL plain)
		target_compile_definitions(${name} PRIVATE SMLM_RP2_${variant})
		set_tests_properties(${name} PROPERTIES WILL_FAIL ON)
	endif()
endforeach()

add_test(NAME rp2040_other_chip_refused COMMAND ${CMAKE_COMMAND}
    "-DCOMMAND=${CMAKE_C_COMPILER}|${SMLM_C_STANDARD}|-fsyntax-only|-I${CMAKE_CURRENT_LIST_DIR}|-I${CMAKE_CURRENT_LIST_DIR}/rp2040|-I${PROJECT_SOURCE_DIR}/ports/pins|-I${PROJECT_SOURCE_DIR}/ports/bus|-I${PROJECT_SOURCE_DIR}/ports/serial|-I${PROJECT_SOURCE_DIR}/include|-I${SMLM_KINDS}"
    -DSOURCE=${CMAKE_CURRENT_LIST_DIR}/seed_other_chip.c
    -DEXPECT=SMLM_CHIP_IS_RP2350
    -P ${PROJECT_SOURCE_DIR}/test/expect_compile_error.cmake)

# The driver of the I2C bus over a model of its hardware, with the cases of every
# I2C driver.  The hardware is the same on every chip of the port but for the count of
# its pads, so the cases run for the RP2040 and for each package of the RP2350, with the
# seed of pads that the controller keeps from the engine before.  The other seeds, on
# the RP2040 alone: more replies
# on their way than the controller holds, a transfer without an end where no stop
# can come, a stop of another controller taken for the transfer's own, a data line that
# is clocked on though it is free, and a clock that outlives its engine; and of the kind's
# driver, the clock of the part that is bound last, and a speed that no controller makes.
function(smlm_rp2_i2c_test_on chip name)
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_i2c_bus.c
	    ${CMAKE_CURRENT_LIST_DIR}/i2c.c ${CMAKE_CURRENT_LIST_DIR}/i2c_model.c
	    ${CMAKE_CURRENT_LIST_DIR}/unit_turn.c ${CMAKE_CURRENT_LIST_DIR}/held.c
	    ${PROJECT_SOURCE_DIR}/test/i2c_cases.c
	    ${PROJECT_SOURCE_DIR}/test/i2c_engine.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c)
	target_compile_options(${name} PRIVATE
	    -include ${CMAKE_CURRENT_LIST_DIR}/i2c_model.h)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/host ${CMAKE_CURRENT_LIST_DIR}/${chip}
	    ${PROJECT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/test)
	target_link_libraries(${name} PRIVATE smlm_container_samples
	    smlm_test_base smlmicro smlm_tables smlm_kinds smlm_bus
	    smlm_run_lines)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
function(smlm_rp2_i2c_test name)
	smlm_rp2_i2c_test_on(rp2040 ${name} ${ARGN})
endfunction()
foreach(test IN ITEMS "rp2040|rp2_i2c_bus|" "rp2350|rp2350_i2c_bus|"
    "rp2350|rp2350b_i2c_bus|SMLM_RP2350B")
	string(REPLACE "|" ";" test "${test}")
	list(POP_FRONT test chip name)
	smlm_rp2_i2c_test_on(${chip} ${name} ${test})
	smlm_rp2_i2c_test_on(${chip} ${name}_seed_pads_kept ${test}
	    SMLM_RP2_SEED_I2C_PADS_KEPT)
	set_tests_properties(${name}_seed_pads_kept PROPERTIES
	    PASS_REGULAR_EXPRESSION "FAIL test_send_in_turn: .*FAIL test_read_in_turn: ")
endforeach()
foreach(seed IN ITEMS REPLIES_OVERRUN STOP_UNBOUNDED ANY_STOP CLOCKED_ON
    STOP_ASKED_LAST FILLED_ON)
	string(TOLOWER ${seed} name)
	smlm_rp2_i2c_test(rp2_i2c_bus_seed_${name} SMLM_RP2_SEED_${seed})
	set_tests_properties(rp2_i2c_bus_seed_${name} PROPERTIES WILL_FAIL ON)
endforeach()
smlm_rp2_i2c_test(rp2_i2c_bus_seed_quiet_unrung SMLM_RP2_SEED_QUIET_UNRUNG)
set_tests_properties(rp2_i2c_bus_seed_quiet_unrung PROPERTIES
    PASS_REGULAR_EXPRESSION "no ring told of the quiet")
foreach(seed IN ITEMS SMLM_RP2_SEED_CLOCK_KEPT:test_clock
    SMLM_RP2_SEED_HELD_COUNTS:test_flash_erased_meanwhile
    SMLM_I2C_SEED_LAST_SPEED:test_clock
    SMLM_I2C_SEED_ANY_SPEED:test_speeds_refused)
	string(REGEX REPLACE "^(SMLM_[A-Z0-9]+_SEED_([^:]+)):(.*)$" "\\1;\\2;\\3"
	    parts ${seed})
	list(GET parts 0 define)
	list(GET parts 1 name)
	list(GET parts 2 caught)
	string(TOLOWER ${name} name)
	smlm_rp2_i2c_test(rp2_i2c_bus_seed_${name} ${define})
	set_tests_properties(rp2_i2c_bus_seed_${name} PROPERTIES
	    PASS_REGULAR_EXPRESSION "FAIL ${caught}: ")
endforeach()

# The controller of the SPI bus over a model of its hardware, with the cases of every SPI
# driver.  Each seed, whose test or breach on the wire it names, is a fault: a line's clock
# above the fastest of the entry, by which bytes are lost and an exchange never reports; a
# clock above the line's; a select that falls at once behind the last one's rise, clocks at
# once behind that, and a select that rises within the last clock; a reply of which the
# last byte never came; what arrived last sent out in the place of zeros; an interrupt too
# many; a channel that was halted taken for one that is through; the bus's pads taken
# before every select is high; and a turn that ended and grows old.
function(smlm_rp2_spi_test name)
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_spi_bus.c
	    ${CMAKE_CURRENT_LIST_DIR}/spi.c ${CMAKE_CURRENT_LIST_DIR}/spi_model.c
	    ${CMAKE_CURRENT_LIST_DIR}/unit_turn.c
	    ${PROJECT_SOURCE_DIR}/test/spi_cases.c ${PROJECT_SOURCE_DIR}/test/spi_wire.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/spi_driver.c)
	target_compile_options(${name} PRIVATE
	    -include ${CMAKE_CURRENT_LIST_DIR}/spi_model.h)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/host ${CMAKE_CURRENT_LIST_DIR}/rp2040
	    ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/test)
	target_link_libraries(${name} PRIVATE smlm_test_base smlmicro smlm_kinds
	    smlm_bus smlm_run_lines)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
smlm_rp2_spi_test(rp2_spi_bus)
foreach(seed_case IN ITEMS "SMLM_SPI_SEED_ANY_RATE:FAIL test_none_lost"
    "SMLM_RP2_SEED_RATE_ABOVE:FAIL test_clocks"
    "SMLM_RP2_SEED_FALLS_AT_ONCE:SPI_FALLS_SOON"
    "SMLM_RP2_SEED_CLOCKED_AT_ONCE:SPI_CLOCKED_SOON"
    "SMLM_RP2_SEED_LAST_CLOCK_CUT:SPI_RISES_SOON"
    "SMLM_RP2_SEED_ONE_BYTE_SHORT:[0-9]* exchange_and_answer"
    "SMLM_RP2_SEED_SPARE_KEPT:[0-9]* exchange_and_answer"
    "SMLM_RP2_SEED_ONE_INTERRUPT_MORE:FAIL test_interrupts"
    "SMLM_RP2_SEED_HALT_REPORTED:FAIL test_halted"
    "SMLM_RP2_SEED_CLAIMED_FIRST:the bus's pads are taken"
    "SMLM_RP2_SEED_ENDED_TURN_STANDS:FAIL test_turn_stands"
    "SMLM_RP2_SEED_QUIET_UNRUNG:FAIL test_interrupts")
	string(REPLACE ":" ";" seed_case ${seed_case})
	list(GET seed_case 0 seed)
	list(GET seed_case 1 caught)
	string(REGEX REPLACE "^.*_SEED_" "rp2_spi_bus_seed_" name ${seed})
	string(TOLOWER ${name} name)
	smlm_rp2_spi_test(${name} ${seed})
	set_tests_properties(${name} PROPERTIES
	    PASS_REGULAR_EXPRESSION "${caught}")
endforeach()

# A pad in the role that it has not.
add_test(NAME rp2_wrong_role_refused COMMAND ${CMAKE_COMMAND}
    "-DCOMMAND=${CMAKE_C_COMPILER}|${SMLM_C_STANDARD}|-fsyntax-only|-I${CMAKE_CURRENT_LIST_DIR}|-I${CMAKE_CURRENT_LIST_DIR}/rp2040|-I${PROJECT_SOURCE_DIR}/ports/pins|-I${PROJECT_SOURCE_DIR}/ports/bus|-I${PROJECT_SOURCE_DIR}/ports/serial|-I${PROJECT_SOURCE_DIR}/include|-I${SMLM_KINDS}"
    -DSOURCE=${CMAKE_CURRENT_LIST_DIR}/seed_wrong_role.c
    "-DEXPECT=the role that the chip gives the pad"
    -P ${PROJECT_SOURCE_DIR}/test/expect_compile_error.cmake)

# The recorder of timed pulses over a model of its part of the chip, which executes the
# driver's own program for the state machines.  Its seeds: a pulse that is short; a look
# that comes late, one before the pad can have fallen, and one behind the turn's time;
# the pad of the pulse listened to; a line's own pad driven high, which the model of the
# pad catches; the entries of the times that did not come left out; a report before the
# last transfer has ended, one with the block left as it was, one by an interrupt that
# stayed pending behind another turn, one of the count that was asked for, and one of times
# that a full queue held up; an interrupt for each entry; a block that each line sets up
# anew; and a turn that ended and grows old.
#
# The same recorder under the driver of the kind, held to the cases that every recorder is
# (test_recorder_cases.c), with those of its seeds that the driver's contract forbids, each
# caught by the case or the check that it names.
function(smlm_rp2_recorder_program name sources)
	add_executable(${name} ${sources} ${CMAKE_CURRENT_LIST_DIR}/recorder.c
	    ${CMAKE_CURRENT_LIST_DIR}/recorder_model.c
	    ${CMAKE_CURRENT_LIST_DIR}/unit_turn.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/pulse_driver.c)
	target_compile_options(${name} PRIVATE
	    -include ${CMAKE_CURRENT_LIST_DIR}/recorder_model.h)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/host ${CMAKE_CURRENT_LIST_DIR}/rp2040
	    ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/test)
	target_link_libraries(${name} PRIVATE smlm_test_base smlmicro smlm_kinds
	    smlm_bus smlm_run_lines)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
function(smlm_rp2_recorder_test name)
	smlm_rp2_recorder_program(${name}
	    ${CMAKE_CURRENT_LIST_DIR}/test_recorder_turns.c ${ARGN})
endfunction()
function(smlm_rp2_recorder_cases name)
	smlm_rp2_recorder_program(${name}
	    "${CMAKE_CURRENT_LIST_DIR}/test_recorder_cases.c;${PROJECT_SOURCE_DIR}/test/pulse_cases.c;${PROJECT_SOURCE_DIR}/test/pulse_wire.c"
	    ${ARGN})
endfunction()
smlm_rp2_recorder_test(rp2_recorder)
foreach(seed IN ITEMS SHORT_PULSE COARSE EARLY_LOOK LATE_CUT TRIGGER_RECORDED
    DRIVES_HIGH NOT_FILLED EARLY_REPORT LEFT_RUNNING ANY_END COUNT_ASKED STALL_UNSEEN
    EACH_INTERRUPTS SET_UP_AGAIN ENDED_TURN_STANDS)
	string(TOLOWER ${seed} name)
	smlm_rp2_recorder_test(rp2_recorder_seed_${name} SMLM_RP2_SEED_${seed})
	set_tests_properties(rp2_recorder_seed_${name} PROPERTIES WILL_FAIL ON)
endforeach()
set_tests_properties(rp2_recorder_seed_drives_high PROPERTIES WILL_FAIL OFF
    PASS_REGULAR_EXPRESSION "FAIL.*driven_high")
smlm_rp2_recorder_cases(rp2_recorder_cases)
foreach(seed_case IN ITEMS SHORT_PULSE:exchange_and_answer
    COARSE:exchange_and_answer LATE_CUT:ends_at_its_time
    TRIGGER_RECORDED:exchange_and_answer DRIVES_HIGH:exchange_and_answer
    EARLY_LOOK:high_at_the_start "EARLY_REPORT:at work behind the end"
    "LEFT_RUNNING:at work behind the end" "ANY_END:a transfer that nothing ends"
    COUNT_ASKED:ends_at_its_time STALL_UNSEEN:loss_told)
	string(REPLACE ":" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 caught)
	string(TOLOWER rp2_recorder_cases_seed_${seed} name)
	smlm_rp2_recorder_cases(${name} SMLM_RP2_SEED_${seed})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION "${caught}")
endforeach()

# A pad in the list of the half that it is not.
add_test(NAME rp2_wrong_half_refused COMMAND ${CMAKE_COMMAND}
    "-DCOMMAND=${CMAKE_C_COMPILER}|${SMLM_C_STANDARD}|-fsyntax-only|-I${CMAKE_CURRENT_LIST_DIR}|-I${CMAKE_CURRENT_LIST_DIR}/rp2040|-I${PROJECT_SOURCE_DIR}/ports/pins|-I${PROJECT_SOURCE_DIR}/ports/bus|-I${PROJECT_SOURCE_DIR}/ports/serial|-I${PROJECT_SOURCE_DIR}/include|-I${SMLM_KINDS}"
    -DSOURCE=${CMAKE_CURRENT_LIST_DIR}/seed_wrong_half.c
    "-DEXPECT=the half that the chip gives the pad"
    -P ${PROJECT_SOURCE_DIR}/test/expect_compile_error.cmake)

# The serial lines over a model of the two UARTs, and the alarm that the port's drivers
# share, with the cases of every stream's driver.  Each seed, whose test it names, is a
# fault: a second half that sets the UART up again; a divider without its fraction; the
# two queues emptied together, as a reader's holder ends and as a transfer is
# stopped; a damaged byte handed over; an overrun told twice, or untold where no byte
# follows; a report of bytes that have not left; a reader that is written behind its
# engine's end; pads that a UART keeps from the engine before; a pad that is pulled down
# between two engines; and an alarm that forgets the user whose time comes first.
function(smlm_rp2_uart_test name)
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_uart.c
	    ${CMAKE_CURRENT_LIST_DIR}/uart.c ${CMAKE_CURRENT_LIST_DIR}/uart_model.c
	    ${CMAKE_CURRENT_LIST_DIR}/shared_alarm.c
	    ${PROJECT_SOURCE_DIR}/test/stream_cases.c)
	target_compile_options(${name} PRIVATE
	    -include ${CMAKE_CURRENT_LIST_DIR}/uart_model.h)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/rp2040 ${PROJECT_SOURCE_DIR}/ports/cortex-m0plus
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/ports/bus ${PROJECT_SOURCE_DIR}/test)
	target_link_libraries(${name} PRIVATE smlm_serial smlm_test_base smlmicro
	    smlm_kinds smlm_run_lines)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
smlm_rp2_uart_test(rp2_uart)
foreach(seed_case IN ITEMS SECOND_HALF_RESETS:test_units
    DIVIDER_CUT:test_speed DISCARD_RESETS:reader_ends_amid_output
    STOP_RESETS:test_dropped DAMAGED_KEPT:test_damaged TOLD_TWICE:test_overrun
    TAIL_UNTOLD:test_overrun REPORTS_QUEUED:test_transfer
    STILL_LISTENS:test_given_up LAST_TIME_TAKEN:test_shared_alarm
    PADS_KEPT:test_other_pads PAD_FALLS:test_level QUIET_UNRUNG:test_given_up)
	string(REPLACE ":" ";" seed_case ${seed_case})
	list(GET seed_case 0 seed)
	list(GET seed_case 1 caught)
	string(TOLOWER ${seed} name)
	smlm_rp2_uart_test(rp2_uart_seed_${name} SMLM_RP2_SEED_${seed})
	set_tests_properties(rp2_uart_seed_${name} PROPERTIES
	    PASS_REGULAR_EXPRESSION "FAIL.*${caught}")
endforeach()
