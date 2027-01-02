# SPDX-License-Identifier: BSD-2-Clause
#
# The Zephyr port's checks that need no Zephyr: its clock over a fake of the
# kernel, and which sources include Zephyr's headers and a device's,
# and which name its flash
# interface (chokepoint_check.rb).  Each rule's seed tree holds
# the allowed source beside one that breaks it.
add_executable(zephyr_clock ${CMAKE_CURRENT_LIST_DIR}/host/test_clock.c
    ${CMAKE_CURRENT_LIST_DIR}/glue/clock.c)
target_include_directories(zephyr_clock PRIVATE ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/host)
add_test(NAME zephyr_clock COMMAND zephyr_clock)
# The start of chance, by the call that never waits, by the ESP32's, and by the
# nRF54L15's generator itself.  The seeds: a
# device that is asked without a bound, and one that answered and was not heard.
foreach(seed_case IN ITEMS "" "_esp32" "_nrf54l15"
    "_seed_chance_unbounded|now <= began . LIMIT_TICKS"
    "_seed_chance_unheard|start_of.*== 0x04030201")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(POP_FRONT seed_case seed)
	set(name zephyr_chance${seed})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/host/test_chance.c
	    ${CMAKE_CURRENT_LIST_DIR}/glue/chance.c)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/host)
	target_compile_definitions(${name} PRIVATE CONFIG_SMLMICRO_CHANCE
	    SMLM_FAKE_ENTROPY)
	add_test(NAME ${name} COMMAND ${name})
	if(seed STREQUAL "_esp32")
		target_compile_definitions(${name} PRIVATE CONFIG_ENTROPY_ESP32_RNG)
	elseif(seed STREQUAL "_nrf54l15")
		target_compile_definitions(${name} PRIVATE CONFIG_SOC_SERIES_NRF54L)
	elseif(seed)
		string(TOUPPER "SMLM_ZEPHYR${seed}" seed)
		target_compile_definitions(${name} PRIVATE ${seed})
		set_tests_properties(${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "line [0-9]+: ${seed_case}")
	endif()
endforeach()
# The console over USB.  The seeds: a second opening of a line that stayed held
# missed, a class that takes nothing asked without end, one asked no more, and the
# board's loader opened by a terminal program of any speed.
foreach(seed_case IN ITEMS "" "_seed_held_line|smlm_zephyr_usb_opening.. == 2"
    "_seed_asks_on|a callback without end" "_seed_asks_no_more|got_only.much."
    "_seed_any_speed|loader_openings == 0")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(POP_FRONT seed_case seed)
	set(name zephyr_usb${seed})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/host/test_usb.c
	    ${CMAKE_CURRENT_LIST_DIR}/glue/usb.c)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/host)
	add_test(NAME ${name} COMMAND ${name})
	if(seed)
		string(TOUPPER "SMLM_ZEPHYR${seed}" seed)
		target_compile_definitions(${name} PRIVATE ${seed})
		set_tests_properties(${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "line [0-9]+: ${seed_case}")
	endif()
endforeach()
# The console over a UART.  The seeds: a reception that an error ends for good, and one that
# is over for good where the driver does not say that an error has ended it.
foreach(seed_case IN ITEMS "" "_seed_deaf|listening" "_seed_untold_end|!end_lost")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(POP_FRONT seed_case seed)
	set(name zephyr_uart${seed})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/host/test_uart.c
	    ${CMAKE_CURRENT_LIST_DIR}/glue/uart.c)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/host)
	target_compile_definitions(${name} PRIVATE CONFIG_SOC_NRF54L15 SMLM_FAKE_UART)
	target_link_libraries(${name} PRIVATE smlm_slot)
	add_test(NAME ${name} COMMAND ${name})
	if(seed)
		string(TOUPPER "SMLM_ZEPHYR${seed}" seed)
		target_compile_definitions(${name} PRIVATE ${seed})
		set_tests_properties(${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "line [0-9]+: ${seed_case}")
	endif()
endforeach()
# The console that a chip's own loader leaves to the report, over a driver such as that of the
# ESP32-S3's USB port.
add_executable(zephyr_uart_sends ${CMAKE_CURRENT_LIST_DIR}/host/test_uart_sends.c
    ${CMAKE_CURRENT_LIST_DIR}/glue/uart.c)
target_include_directories(zephyr_uart_sends PRIVATE ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/host)
target_compile_definitions(zephyr_uart_sends PRIVATE SMLM_ZEPHYR_ROM_LOADER SMLM_FAKE_UART)
target_link_libraries(zephyr_uart_sends PRIVATE smlm_slot)
add_test(NAME zephyr_uart_sends COMMAND zephyr_uart_sends)
# What a start on the ESP32-S3 decides.  The seeds: the first main watchdog's reset taken
# for the firmware's, and a flash of any size taken for one that has the slot.
foreach(seed_case IN ITEMS "" "_seed_first_watchdog|test_reasons"
    "_seed_any_flash|test_flash")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(POP_FRONT seed_case seed)
	set(name zephyr_chip_start${seed})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/host/test_chip_start.c
	    ${CMAKE_CURRENT_LIST_DIR}/esp32s3/chip_start.c)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${PROJECT_SOURCE_DIR}/test)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_slot)
	add_test(NAME ${name} COMMAND ${name})
	if(seed)
		string(TOUPPER "SMLM_ESP32S3${seed}" seed)
		target_compile_definitions(${name} PRIVATE ${seed})
		set_tests_properties(${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "FAIL ${seed_case}: ")
	endif()
endforeach()
# A board's table with its SPI bus, in a test that leaves the bus alone.
function(smlm_zephyr_without_spi target)
	target_sources(${target} PRIVATE ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/host/no_spi.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/spi_driver.c)
	target_compile_definitions(${target} PRIVATE SMLM_ZEPHYR_SPI)
	target_link_libraries(${target} PRIVATE smlm_bus)
endfunction()
# The T-Deck's table with its microphones, in a test that leaves them alone.
function(smlm_tdeck_without_microphone target)
	target_sources(${target} PRIVATE ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/microphone.c
	    ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/host/no_microphone.c ${smlm_samples_input_sources})
endfunction()

# The T-Deck's start over recorded pads, and its table.  The seeds: the card's select
# driven high before the supply is on, the same left as the reset leaves it, the radio's
# select only pulled up, an entry on the supply's pad, an output on the pad of the
# trackball's button, and a bus that admits every address.
foreach(seed_case IN ITEMS "" "_seed_select_first|test_start"
    "_seed_select_left|test_start" "_seed_select_pulled|test_start" "_seed_power|test_table"
    "_seed_press_driven|test_trackball" "_seed_range|test_internal")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(POP_FRONT seed_case seed)
	set(name zephyr_tdeck${seed})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/host/test_tdeck.c
	    ${CMAKE_CURRENT_LIST_DIR}/tdeck/start.c ${CMAKE_CURRENT_LIST_DIR}/tdeck/board.c
	    ${CMAKE_CURRENT_LIST_DIR}/port.c ${CMAKE_CURRENT_LIST_DIR}/pins.c
	    ${CMAKE_CURRENT_LIST_DIR}/host/no_channels.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${CMAKE_CURRENT_LIST_DIR}/i2c.c
	    ${CMAKE_CURRENT_LIST_DIR}/host/no_buses.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c
	    ${CMAKE_CURRENT_LIST_DIR}/speaker.c ${CMAKE_CURRENT_LIST_DIR}/speaker_i2s.c
	    ${CMAKE_CURRENT_LIST_DIR}/host/no_i2s.c
	    ${smlm_samples_output_sources})
	target_compile_definitions(${name} PRIVATE SMLM_ZEPHYR_ROM_LOADER
	    SMLM_ZEPHYR_I2C SMLM_ZEPHYR_SPEAKER)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/tdeck ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/readymade ${PROJECT_SOURCE_DIR}/test)
	target_link_libraries(${name} PRIVATE smlm_unit smlmicro smlm_tables smlm_kinds
	    smlm_bus smlm_slot)
	smlm_zephyr_without_spi(${name})
	smlm_tdeck_without_microphone(${name})
	add_test(NAME ${name} COMMAND ${name})
	if(seed)
		string(TOUPPER "SMLM_TDECK${seed}" seed)
		target_compile_definitions(${name} PRIVATE ${seed})
		set_tests_properties(${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "FAIL ${seed_case}: ")
	endif()
endforeach()
# The trackball's program over the T-Deck's table and a hand on the ball.  Its image is the
# compiler's, so make app-images runs it.
add_executable(zephyr_trackball ${CMAKE_CURRENT_LIST_DIR}/host/test_trackball.c
    ${CMAKE_CURRENT_LIST_DIR}/tdeck/board.c ${CMAKE_CURRENT_LIST_DIR}/port.c
    ${CMAKE_CURRENT_LIST_DIR}/pins.c ${CMAKE_CURRENT_LIST_DIR}/host/no_channels.c
    ${CMAKE_CURRENT_LIST_DIR}/i2c.c ${CMAKE_CURRENT_LIST_DIR}/host/no_buses.c
    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c)
target_compile_definitions(zephyr_trackball PRIVATE SMLM_ZEPHYR_I2C)
target_include_directories(zephyr_trackball PRIVATE ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/tdeck ${PROJECT_SOURCE_DIR}/ports/pins
    ${PROJECT_SOURCE_DIR}/ports/readymade)
target_link_libraries(zephyr_trackball PRIVATE smlmicro smlm_tables smlm_kinds
    smlm_bus smlm_slot)
smlm_zephyr_without_spi(zephyr_trackball)
smlm_tdeck_without_microphone(zephyr_trackball)
# A room in which the frame fits that opens an update of the keyboard's firmware does not
# compile, nor the least that holds it with what the keyboard keeps, and the board's own
# room does.
set(smlm_tdeck_table "${CMAKE_C_COMPILER}|${SMLM_C_STANDARD}|-fsyntax-only")
foreach(directory IN ITEMS ${CMAKE_CURRENT_LIST_DIR} ${CMAKE_CURRENT_LIST_DIR}/tdeck
    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/ports/bus
    ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/src ${smlm_tables_dir} ${SMLM_KINDS})
	string(APPEND smlm_tdeck_table "|-I${directory}")
endforeach()
foreach(room IN ITEMS 9 64)
	add_test(NAME zephyr_tdeck_room_of_${room} COMMAND ${CMAKE_COMMAND}
	    "-DCOMMAND=${smlm_tdeck_table}|-DSMLM_TDECK_SEED_ROOM=${room}"
	    -DSOURCE=${CMAKE_CURRENT_LIST_DIR}/tdeck/board.c
	    "-DEXPECT=no exchange opens an update of the keyboard's firmware"
	    -P ${PROJECT_SOURCE_DIR}/test/expect_compile_error.cmake)
endforeach()
string(REPLACE "|" ";" smlm_tdeck_table "${smlm_tdeck_table}")
add_test(NAME zephyr_tdeck_room COMMAND ${smlm_tdeck_table}
    ${CMAKE_CURRENT_LIST_DIR}/tdeck/board.c)
# Which failures a start on a chip of the nRF52 series takes for the firmware's own.  The
# seed: a failure that another firmware left in the chip's record.
foreach(seed_case IN ITEMS "" "_seed_failure_adds_up|test_failure_of_another")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(POP_FRONT seed_case seed)
	set(name zephyr_nrf52_start${seed})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/host/test_nrf52_start.c)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/host/nrf52
	    ${CMAKE_CURRENT_LIST_DIR}/glue/boards ${PROJECT_SOURCE_DIR}/test)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_loader)
	add_test(NAME ${name} COMMAND ${name})
	if(seed)
		string(TOUPPER "SMLM_NRF52${seed}" seed)
		target_compile_definitions(${name} PRIVATE ${seed})
		set_tests_properties(${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "FAIL ${seed_case}: ")
	endif()
endforeach()
# The first code of the nRF54L15's start, over a model of the chip.  The seeds: the
# maker's start before the reasons are read, a mark never written, one never cleared,
# one not read back, a reset before the chip is in constant latency, and a failure of
# another firmware's left in the record.
foreach(seed_case IN ITEMS "" "_seed_system_init_first|chip.resets == .partial"
    "_seed_mark_forgotten|chip.resets == 1" "_seed_mark_kept|chip.resets == 1"
    "_seed_not_read_back|resets without an end"
    "_seed_not_awaited|chip.power.CONSTLATSTAT"
    "_seed_failure_adds_up|take_reasons.. & FAILURE")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(POP_FRONT seed_case seed)
	set(name nrf54l15_start${seed})
	add_executable(zephyr_${name} ${CMAKE_CURRENT_LIST_DIR}/host/test_nrf54l15_start.c
	    ${CMAKE_CURRENT_LIST_DIR}/glue/boards/nrf54l15_start.c)
	target_include_directories(zephyr_${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/host
	    ${CMAKE_CURRENT_LIST_DIR}/glue/boards)
	add_test(NAME zephyr_${name} COMMAND zephyr_${name})
	if(seed)
		string(TOUPPER "SMLM_NRF54L15${seed}" seed)
		target_compile_definitions(zephyr_${name} PRIVATE ${seed})
		set_tests_properties(zephyr_${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "line [0-9]+: .*${seed_case}")
	endif()
endforeach()
# The Bangle.js 2's first code, its feeder of the watchdog and its start of the slow
# clock, over the chip's registers.
# The seeds: a watchdog taken whatever its reload registers are, the last page of flash
# left open, its lower half, closed flash not read back, the regions that a loader uses, a
# feed that asks for the level alone, one that asks for nothing, and a clock's source that
# is written.
foreach(seed_case IN ITEMS "" "_seed_any_reload|another watchdog"
    "_seed_page_short|is_closed.page" "_seed_lower_open|is_closed.page"
    "_seed_not_read_back|a region taken before"
    "_seed_first_regions|a loader's regions"
    "_seed_level_alone|configuration & ASKED" "_seed_no_button|configuration & ASKED"
    "_seed_source_written|LFCLKSRC == PATTERN")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(POP_FRONT seed_case seed)
	set(name zephyr_banglejs2${seed})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/host/test_banglejs2.c
	    ${CMAKE_CURRENT_LIST_DIR}/glue/boards/banglejs2_start.c
	    ${CMAKE_CURRENT_LIST_DIR}/glue/boards/banglejs2_feed.c
	    ${CMAKE_CURRENT_LIST_DIR}/glue/boards/banglejs2_clock.c)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/host
	    ${CMAKE_CURRENT_LIST_DIR}/glue/boards)
	add_test(NAME ${name} COMMAND ${name})
	if(seed)
		string(TOUPPER "SMLM_BANGLEJS2${seed}" seed)
		target_compile_definitions(${name} PRIVATE ${seed})
		set_tests_properties(${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "line [0-9]+: .*${seed_case}")
	endif()
endforeach()
# A board's table with its recorder of timed pulses, in a test that leaves this alone.
function(smlm_zephyr_without_pulses target)
	target_sources(${target} PRIVATE ${smlm_zephyr_dir}/host/no_pulses.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/pulse_driver.c)
	target_compile_definitions(${target} PRIVATE SMLM_ZEPHYR_PULSES)
	target_link_libraries(${target} PRIVATE smlm_bus)
endfunction()

# The outputs, from each board's table to Zephyr's interface.  The seeds: a high
# time above the period passed on; a start that does not wait until the unit is
# still; a new period written under a wave; a light's sense forgotten; and a unit
# without the second channel that keeps it running.
function(smlm_zephyr_pwm_test name board)
	add_executable(${name} ${smlm_zephyr_dir}/host/test_pwm.c
	    ${smlm_zephyr_dir}/glue/pwm.c ${smlm_zephyr_dir}/pwm.c
	    ${smlm_zephyr_dir}/pins.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${smlm_zephyr_dir}/${board}/board.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
	    ${smlm_zephyr_no_temperature})
	if(board STREQUAL "nrf54l15")
		target_sources(${name} PRIVATE
		    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
		    ${smlm_zephyr_dir}/analog.c)
		target_compile_definitions(${name} PRIVATE SMLM_FAKE_OUTPUTS=2
		    SMLM_TEST_LIT_LOW=false SMLM_FAKE_IDLE_LEVEL=true)
	else()
		target_compile_definitions(${name} PRIVATE SMLM_FAKE_OUTPUTS=3
		    SMLM_TEST_LIT_LOW=true SMLM_FAKE_IDLE_LEVEL=false)
	endif()
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}/${board}
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/test)
	target_link_libraries(${name} PRIVATE smlm_container_samples
	    smlm_test_base smlmicro smlm_tables smlm_kinds)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	smlm_zephyr_without_spi(${name})
	add_test(NAME ${name} COMMAND ${name})
endfunction()
set(smlm_zephyr_dir ${CMAKE_CURRENT_LIST_DIR})
# For a test that links a board's table and reads no temperature.
set(smlm_zephyr_no_temperature ${smlm_zephyr_dir}/host/no_temperature.c
    ${PROJECT_SOURCE_DIR}/ports/pins/temperature_driver.c)
smlm_zephyr_pwm_test(zephyr_pwm nrf54l15)
smlm_zephyr_pwm_test(zephyr_pwm_seed_passed_on nrf54l15 SMLM_PWM_SEED_PASSED_ON)
smlm_zephyr_pwm_test(zephyr_pwm_seed_not_still nrf54l15
    SMLM_ZEPHYR_SEED_NOT_STILL)
smlm_zephyr_pwm_test(zephyr_pwm_seed_period_at_once nrf54l15
    SMLM_ZEPHYR_SEED_PERIOD_AT_ONCE)
set(smlm_second_channel CONFIG_SMLMICRO_PWM_SECOND_CHANNEL)
smlm_zephyr_pwm_test(zephyr_dongle_pwm nrf52840dongle ${smlm_second_channel})
smlm_zephyr_pwm_test(zephyr_dongle_pwm_seed_lit_high nrf52840dongle
    ${smlm_second_channel} SMLM_ZEPHYR_SEED_LIT_HIGH)
smlm_zephyr_pwm_test(zephyr_dongle_pwm_seed_one_channel nrf52840dongle)
set_tests_properties(zephyr_pwm_seed_passed_on PROPERTIES
    PASS_REGULAR_EXPRESSION "the driver refused a wave")
set_tests_properties(zephyr_pwm_seed_not_still PROPERTIES
    PASS_REGULAR_EXPRESSION "the call waits for the stop")
set_tests_properties(zephyr_pwm_seed_period_at_once PROPERTIES
    PASS_REGULAR_EXPRESSION "a new period under a wave")
set_tests_properties(zephyr_dongle_pwm_seed_lit_high PROPERTIES
    PASS_REGULAR_EXPRESSION "ended.unit, i, 16000, 4000")
set_tests_properties(zephyr_dongle_pwm_seed_one_channel PROPERTIES
    PASS_REGULAR_EXPRESSION "a unit stopped for a level")
# The plain pins, from the board's table to Zephyr's interface, and with the ESP32-S3's
# driver under that, which turns an output on before its level.  The seed: nothing sets the
# level before it.
function(smlm_zephyr_pins_test name)
	add_executable(${name} ${smlm_zephyr_dir}/host/test_pins.c
	    ${smlm_zephyr_dir}/glue/pins.c ${smlm_zephyr_dir}/pins.c
	    ${smlm_zephyr_dir}/nrf54l15/board.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c ${smlm_zephyr_dir}/analog.c
	    ${smlm_zephyr_no_temperature})
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}/nrf54l15
	    ${PROJECT_SOURCE_DIR}/ports/pins)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	target_link_libraries(${name} PRIVATE smlmicro smlm_tables smlm_kinds)
	smlm_zephyr_without_spi(${name})
	add_test(NAME ${name} COMMAND ${name})
endfunction()
smlm_zephyr_pins_test(zephyr_pins)
smlm_zephyr_pins_test(zephyr_pins_esp32s3 CONFIG_SOC_ESP32S3=1)
smlm_zephyr_pins_test(zephyr_pins_seed_level_behind CONFIG_SOC_ESP32S3=1
    SMLM_ZEPHYR_SEED_LEVEL_BEHIND)
set_tests_properties(zephyr_pins_seed_level_behind PROPERTIES
    PASS_REGULAR_EXPRESSION "!pin->wrong")
# A contact on a pad that the board joins to its reset pad does not compile.
list(JOIN SMLM_FREESTANDING "|" smlm_zephyr_flags)
add_test(NAME zephyr_dongle_refuses_reset_contact COMMAND ${CMAKE_COMMAND}
    "-DCOMMAND=${CMAKE_C_COMPILER}|${SMLM_C_STANDARD}|-fsyntax-only|${smlm_zephyr_flags}|-DSMLM_ZEPHYR_SEED_RESET_CONTACT|-I${smlm_zephyr_dir}|-I${PROJECT_SOURCE_DIR}/ports/pins|-I${PROJECT_SOURCE_DIR}/include|-I${SMLM_KINDS}"
    -DSOURCE=${smlm_zephyr_dir}/nrf52840dongle/board.c
    "-DEXPECT=a pad of the reset's"
    -P ${PROJECT_SOURCE_DIR}/test/expect_compile_error.cmake)
# The nRF52840 Dongle's table, and the firmware that holds one program over it,
# whose images are the compiler's, so make app-images runs that part.  The seeds:
# an LED's entry that stands for its pad; and a port that is quiet under the recorder.
foreach(name IN ITEMS zephyr_dongle zephyr_dongle_seed_lit_high
    zephyr_dongle_seed_recorder_forgotten)
	add_executable(${name} ${smlm_zephyr_dir}/host/test_app.c
	    ${smlm_zephyr_dir}/app.c ${smlm_zephyr_dir}/port.c
	    ${smlm_zephyr_dir}/pins.c ${smlm_zephyr_dir}/pwm.c
	    ${smlm_zephyr_dir}/nrf52840dongle/board.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c
	    ${smlm_zephyr_no_temperature})
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/nrf52840dongle ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/readymade)
	target_link_libraries(${name} PRIVATE smlmicro smlm_kinds smlm_slot)
	smlm_zephyr_without_spi(${name})
	smlm_zephyr_without_pulses(${name})
	add_test(NAME ${name} COMMAND ${name})
endforeach()
target_compile_definitions(zephyr_dongle_seed_lit_high PRIVATE
    SMLM_ZEPHYR_SEED_LIT_HIGH)
set_tests_properties(zephyr_dongle_seed_lit_high PROPERTIES
    PASS_REGULAR_EXPRESSION "pads.pad. == on")
target_compile_definitions(zephyr_dongle_seed_recorder_forgotten PRIVATE
    SMLM_ZEPHYR_SEED_RECORDER_FORGOTTEN)
set_tests_properties(zephyr_dongle_seed_recorder_forgotten PROPERTIES
    PASS_REGULAR_EXPRESSION "!smlm_zephyr_quiet")

# The micro:bit V2's table, and two programs over it, whose images are the compiler's, so
# make app-images runs that part: the heart on its LEDs, and the marble that rolls there
# by the board's motion sensor.
add_executable(zephyr_microbit ${smlm_zephyr_dir}/host/test_microbit.c
    ${smlm_zephyr_dir}/app.c ${smlm_zephyr_dir}/port.c
    ${smlm_zephyr_dir}/pins.c ${smlm_zephyr_dir}/waves.c ${smlm_zephyr_dir}/host/no_waves.c
    ${smlm_zephyr_dir}/analog.c ${smlm_zephyr_dir}/host/no_converter.c
    ${smlm_zephyr_dir}/microphone.c ${smlm_zephyr_dir}/host/no_microphone.c
    ${smlm_samples_input_sources}
    ${PROJECT_SOURCE_DIR}/ports/pins/light_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/touch_driver.c ${smlm_zephyr_dir}/host/no_touch.c
    ${smlm_zephyr_dir}/microbit/board.c ${smlm_zephyr_dir}/i2c.c
    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c ${smlm_zephyr_no_temperature})
target_include_directories(zephyr_microbit PRIVATE ${smlm_zephyr_dir}
    ${smlm_zephyr_dir}/microbit ${PROJECT_SOURCE_DIR}/ports/pins
    ${PROJECT_SOURCE_DIR}/ports/readymade)
target_sources(zephyr_microbit PRIVATE ${smlm_zephyr_dir}/host/no_line.c
    ${smlm_zephyr_dir}/serial_line.c)
target_compile_definitions(zephyr_microbit PRIVATE SMLM_ZEPHYR_SERIAL)
target_link_libraries(zephyr_microbit PRIVATE smlmicro smlm_tables smlm_kinds
    smlm_bus smlm_serial smlm_slot)
smlm_zephyr_without_spi(zephyr_microbit)
smlm_zephyr_without_pulses(zephyr_microbit)
add_test(NAME zephyr_microbit COMMAND zephyr_microbit)

# A test of the board's table that goes as far as the registers of one part of the chip, over
# a model of that part.
function(smlm_zephyr_microbit_test name)
	add_executable(${name} ${smlm_zephyr_dir}/waves.c ${smlm_zephyr_dir}/analog.c
	    ${smlm_zephyr_dir}/microphone.c ${smlm_samples_input_sources}
	    ${PROJECT_SOURCE_DIR}/ports/pins/light_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/touch_driver.c
	    ${smlm_zephyr_dir}/pins.c ${smlm_zephyr_dir}/microbit/board.c
	    ${smlm_zephyr_dir}/i2c.c ${smlm_zephyr_dir}/serial_line.c
	    ${smlm_zephyr_dir}/host/no_buses.c ${smlm_zephyr_dir}/host/no_line.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c ${smlm_zephyr_no_temperature})
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir} ${smlm_zephyr_dir}/host
	    ${smlm_zephyr_dir}/microbit ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/test)
	target_compile_definitions(${name} PRIVATE SMLM_ZEPHYR_SERIAL ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_container_samples smlm_test_base smlmicro
	    smlm_tables smlm_kinds smlm_bus smlm_serial)
	smlm_zephyr_without_spi(${name})
	smlm_zephyr_without_pulses(${name})
	if(NOT SMLM_FAKE_TOUCH IN_LIST ARGN)
		target_sources(${name} PRIVATE ${smlm_zephyr_dir}/host/no_touch.c)
	endif()
	add_test(NAME ${name} COMMAND ${name})
endfunction()

# The waves.  The seeds: a new period written to a unit that runs, a pad that an end leaves
# with the unit, and a handler that comes in the middle of a call.
function(smlm_zephyr_waves_test name)
	smlm_zephyr_microbit_test(${name} SMLM_FAKE_WAVES ${ARGN})
	target_sources(${name} PRIVATE ${smlm_zephyr_dir}/host/test_waves.c
	    ${smlm_zephyr_dir}/glue/boards/nrf_waves.c ${smlm_zephyr_dir}/host/no_converter.c
	    ${smlm_zephyr_dir}/host/no_microphone.c)
endfunction()
smlm_zephyr_waves_test(zephyr_waves)
smlm_zephyr_waves_test(zephyr_waves_seed_period_at_once SMLM_ZEPHYR_SEED_PERIOD_AT_ONCE)
smlm_zephyr_waves_test(zephyr_waves_seed_pad_kept SMLM_ZEPHYR_SEED_PAD_KEPT)
smlm_zephyr_waves_test(zephyr_waves_seed_no_lock SMLM_ZEPHYR_SEED_NO_LOCK)
set_tests_properties(zephyr_waves_seed_no_lock PROPERTIES
    PASS_REGULAR_EXPRESSION "a wave with a gap")
set_tests_properties(zephyr_waves_seed_period_at_once PROPERTIES
    PASS_REGULAR_EXPRESSION "a pad given to a unit that is on")
set_tests_properties(zephyr_waves_seed_pad_kept PROPERTIES
    PASS_REGULAR_EXPRESSION "!is_waving.P0. && pins")

# The sounds of its speaker.  The seeds, by speaker_seeds.rb: a fault planted in the glue of
# lists, in the speaker's driver or in its player.
function(smlm_zephyr_lists_test name glue driver player)
	smlm_zephyr_microbit_test(${name} SMLM_FAKE_WAVES SMLM_ZEPHYR_SPEAKER
	    CONFIG_SMLMICRO_SPEAKER)
	target_sources(${name} PRIVATE ${smlm_zephyr_dir}/host/test_lists.c ${glue} ${driver}
	    ${player} ${smlm_zephyr_dir}/glue/boards/nrf_waves.c
	    ${smlm_zephyr_dir}/host/no_converter.c ${smlm_zephyr_dir}/host/no_microphone.c
	    ${smlm_samples_output_sources})
endfunction()
set(smlm_lists_glue ${smlm_zephyr_dir}/glue/boards/nrf_lists.c)
set(smlm_lists_driver ${smlm_zephyr_dir}/speaker.c)
set(smlm_lists_player ${smlm_zephyr_dir}/speaker_wave.c)
smlm_zephyr_lists_test(zephyr_lists ${smlm_lists_glue} ${smlm_lists_driver}
    ${smlm_lists_player})
foreach(seed_case IN ITEMS "glue|list_again|a list played that nobody gave"
    "glue|end_unseen|a sound without an end"
    "glue|end_forgotten|a sound without an end"
    "glue|stop_last|a sound without an end"
    "glue|stale_end|FAIL test_held_up: .*memory read that is free"
    "glue|one_period|heard_count - first == level_count"
    "glue|rounds_end|a sound without an end"
    "driver|quiet_at_once|memory read that is free"
    "player|half_scale|heard.i..high == counts_of")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(POP_FRONT seed_case part seed says)
	set(name zephyr_lists_seed_${seed})
	set(glue ${smlm_lists_glue})
	set(driver ${smlm_lists_driver})
	set(player ${smlm_lists_player})
	set(seeded ${CMAKE_CURRENT_BINARY_DIR}/lists_${seed}.c)
	add_custom_command(OUTPUT ${seeded}
	    COMMAND ${SMLM_RUBY} ${smlm_zephyr_dir}/host/speaker_seeds.rb
	        ${${part}} ${seeded} ${seed}
	    DEPENDS ${${part}} ${smlm_zephyr_dir}/host/speaker_seeds.rb
	        ${PROJECT_SOURCE_DIR}/test/seeded_source.rb VERBATIM)
	set(${part} ${seeded})
	smlm_zephyr_lists_test(${name} ${glue} ${driver} ${player})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION "${says}")
endforeach()

# The voltages.  The seeds: volts held against the supply, and a wait with no end.
function(smlm_zephyr_voltages_test name)
	smlm_zephyr_microbit_test(${name} SMLM_FAKE_CONVERTER ${ARGN})
	target_sources(${name} PRIVATE ${smlm_zephyr_dir}/host/test_voltages.c
	    ${smlm_zephyr_dir}/glue/boards/nrf_saadc.c ${smlm_zephyr_dir}/host/no_waves.c
	    ${smlm_zephyr_dir}/host/no_microphone.c)
endfunction()
smlm_zephyr_voltages_test(zephyr_voltages)
smlm_zephyr_voltages_test(zephyr_voltages_seed_one_reference SMLM_ZEPHYR_SEED_ONE_REFERENCE)
smlm_zephyr_voltages_test(zephyr_voltages_seed_waits SMLM_ZEPHYR_SEED_WAITS_FOR_GOOD)
set_tests_properties(zephyr_voltages_seed_one_reference PROPERTIES
    PASS_REGULAR_EXPRESSION "is_near.microvolts")
set_tests_properties(zephyr_voltages_seed_waits PROPERTIES
    PASS_REGULAR_EXPRESSION "a wait for good")

# The microphone.  The seeds: a supply that stays on, and a handler that does not see that it
# is a run late.
function(smlm_zephyr_microphone_test name)
	smlm_zephyr_microbit_test(${name} SMLM_FAKE_MICROPHONE ${ARGN})
	target_sources(${name} PRIVATE ${smlm_zephyr_dir}/host/test_microphone.c
	    ${smlm_zephyr_dir}/glue/boards/nrf_microphone.c ${smlm_zephyr_dir}/host/no_waves.c
	    ${smlm_zephyr_dir}/host/no_converter.c)
endfunction()
smlm_zephyr_microphone_test(zephyr_microphone)
smlm_zephyr_microphone_test(zephyr_microphone_seed_left_fed SMLM_ZEPHYR_SEED_LEFT_FED)
smlm_zephyr_microphone_test(zephyr_microphone_seed_late_unseen SMLM_ZEPHYR_SEED_LATE_UNSEEN)
set_tests_properties(zephyr_microphone_seed_left_fed PROPERTIES
    PASS_REGULAR_EXPRESSION "!is_lit")
set_tests_properties(zephyr_microphone_seed_late_unseen PROPERTIES
    PASS_REGULAR_EXPRESSION "room == place.runs")

# The pads that feel a finger and the row that measures light, and what times both.  The seeds,
# by touch_seeds.rb: a fault planted in one source of the glue.
function(smlm_zephyr_touch_test name timer glue)
	smlm_zephyr_microbit_test(${name} SMLM_FAKE_TOUCH)
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}/glue/boards)
	target_sources(${name} PRIVATE ${smlm_zephyr_dir}/host/test_touch.c ${timer} ${glue}
	    ${smlm_zephyr_dir}/host/no_waves.c ${smlm_zephyr_dir}/host/no_converter.c
	    ${smlm_zephyr_dir}/host/no_microphone.c)
endfunction()
set(smlm_rise_timer ${smlm_zephyr_dir}/glue/boards/nrf_rise.c)
set(smlm_touch_glue ${smlm_zephyr_dir}/glue/boards/nrf_touch.c)
smlm_zephyr_touch_test(zephyr_touch ${smlm_rise_timer} ${smlm_touch_glue})
foreach(seed_case IN ITEMS "timer|wired_early|a start that its own stop undoes"
    "timer|high_unseen|!down.1. && !down.2."
    "touch|another_rested|watcher.is_on == is_another"
    "touch|clock_left_on|!counter.runs .. counter.goes_on"
    "timer|told_by_the_watcher|down.1."
    "touch|always_ready|a start that the stop before it may undo"
    "timer|row_let_go_first|an edge that the start may undo"
    "timer|started_at_once|a start that the stop before it may undo"
    "touch|row_cut_short|a watcher given a pad while it has one"
    "touch|counter_stopped|is_level_of"
    "timer|never_given_back|rings == 2"
    "timer|late_is_dark|is_level_of"
    "timer|kept_level|level.. == -1" "timer|begun_unlocked|a pad timed without a lock"
    "timer|forgotten_unlocked|a pad given up without a lock")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(POP_FRONT seed_case source seed says)
	set(name zephyr_touch_seed_${seed})
	set(seeded ${CMAKE_CURRENT_BINARY_DIR}/touch_${seed}.c)
	set(timer ${smlm_rise_timer})
	set(touch ${smlm_touch_glue})
	add_custom_command(OUTPUT ${seeded}
	    COMMAND ${SMLM_RUBY} ${smlm_zephyr_dir}/host/touch_seeds.rb ${${source}}
	        ${seeded} ${seed}
	    DEPENDS ${${source}} ${smlm_zephyr_dir}/host/touch_seeds.rb
	        ${PROJECT_SOURCE_DIR}/test/seeded_source.rb VERBATIM)
	set(${source} ${seeded})
	smlm_zephyr_touch_test(${name} ${timer} ${touch})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION "${says}")
endforeach()

# The Bangle.js 2's table, and its firmware's own program over it, whose image is the
# compiler's, so make app-images runs that part.  The seeds: a sign at another pad; and a
# motor that an end leaves on.
foreach(seed_case IN ITEMS "" "_seed_pad_beside|the part's pad"
    "_seed_motor_runs_on|off behind its end")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(POP_FRONT seed_case seed)
	set(name zephyr_banglejs2_table${seed})
	add_executable(${name} ${smlm_zephyr_dir}/host/test_banglejs2_table.c
	    ${smlm_zephyr_dir}/app.c ${smlm_zephyr_dir}/port.c
	    ${smlm_zephyr_dir}/pins.c ${smlm_zephyr_dir}/pwm.c
	    ${smlm_zephyr_dir}/analog.c ${smlm_zephyr_dir}/banglejs2/board.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c
	    ${smlm_zephyr_no_temperature})
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/banglejs2 ${smlm_zephyr_dir}/glue/boards
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/ports/readymade)
	target_link_libraries(${name} PRIVATE smlmicro smlm_kinds smlm_slot)
	add_test(NAME ${name} COMMAND ${name})
	if(seed)
		string(TOUPPER "SMLM_ZEPHYR${seed}" seed)
		target_compile_definitions(${name} PRIVATE ${seed})
		set_tests_properties(${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "line [0-9]+: .*${seed_case}")
	endif()
endforeach()

# What a board's own test has beside it here: its words and the console, and for one that
# gives engines up the idle that it waits in.
set(smlm_zephyr_board_says ${smlm_zephyr_dir}/test_says.c
    ${smlm_zephyr_dir}/host/board_says.c)
set(smlm_zephyr_board_gives_up ${smlm_zephyr_board_says} ${smlm_zephyr_dir}/test_quiet.c
    ${smlm_zephyr_dir}/host/board_idle.c)

# The I2C buses, from their entries' state to a chip's controller: the cases of every I2C
# driver, on each bus, over a model of that controller, whose name, the glue's and the
# directory of the board's sizes follow the test's.  The seeds: a transfer without an end
# where no stop can come; a stop before every byte is through taken for a whole transfer; a
# data line that is clocked on though it is free; one clock whatever the parts state; and a
# clock that outlives its engine.  Of Nordic's controller alone, the last transfer's amount
# taken for this one's; and of the ESP32-S3's, the bound that its reset leaves it for a
# part that holds the clock.
function(smlm_zephyr_i2c_test name model glue board)
	add_executable(${name} ${smlm_zephyr_dir}/host/test_i2c_buses.c
	    ${smlm_zephyr_dir}/host/i2c_model.c
	    ${smlm_zephyr_dir}/host/${model}_model.c ${smlm_zephyr_dir}/i2c.c
	    ${smlm_zephyr_dir}/glue/i2c_alarm.c
	    ${smlm_zephyr_dir}/glue/boards/${glue}.c
	    ${PROJECT_SOURCE_DIR}/test/i2c_cases.c
	    ${PROJECT_SOURCE_DIR}/test/i2c_engine.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c)
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/glue ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}/${board}
	    ${PROJECT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/test)
	string(TOUPPER SMLM_FAKE_${model} fake)
	target_compile_definitions(${name} PRIVATE ${fake} ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_container_samples
	    smlm_test_base smlmicro smlm_tables smlm_kinds smlm_bus
	    smlm_run_lines)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
function(smlm_zephyr_i2c_tests name own_seed)
	smlm_zephyr_i2c_test(${name} ${ARGN})
	foreach(seed IN ITEMS SMLM_ZEPHYR_SEED_STOP_UNBOUNDED
	    SMLM_ZEPHYR_SEED_ANY_STOP SMLM_ZEPHYR_SEED_CLOCKED_ON
	    SMLM_ZEPHYR_SEED_ONE_CLOCK SMLM_ZEPHYR_SEED_CLOCK_KEPT ${own_seed})
		string(REGEX REPLACE "^SMLM_[A-Z0-9]+_" "" seeded ${seed})
		string(TOLOWER ${name}_${seeded} seeded)
		smlm_zephyr_i2c_test(${seeded} ${ARGN} ${seed})
		set_tests_properties(${seeded} PROPERTIES WILL_FAIL ON)
	endforeach()
endfunction()
smlm_zephyr_i2c_tests(zephyr_i2c_buses SMLM_ZEPHYR_SEED_STALE_AMOUNT
    twim nrf_twim microbit)
smlm_zephyr_i2c_tests(zephyr_esp32s3_i2c SMLM_ESP32S3_SEED_OWN_BOUND
    esp32s3_i2c esp32s3_i2c host/two_buses I2C_MODEL_TICK_HZ=1000000)

# The micro:bit's own test of its sensors' bus, over the same model with a sensor on it: one
# that is stopped in the middle of a read, and one that no stop reaches, which holds the data
# line then.  The seeds: a transfer that is told of as over and keeps the bus, whose late bytes
# are written behind the quiet; and a quiet that rings no doorbell.
function(smlm_zephyr_i2c_board_test name)
	add_executable(${name} ${smlm_zephyr_dir}/test_i2c_board.c
	    ${smlm_zephyr_board_gives_up} ${smlm_zephyr_dir}/host/i2c_board.c
	    ${smlm_zephyr_dir}/host/i2c_model.c ${smlm_zephyr_dir}/host/twim_model.c
	    ${smlm_zephyr_dir}/i2c.c ${smlm_zephyr_dir}/glue/i2c_alarm.c
	    ${smlm_zephyr_dir}/glue/boards/nrf_twim.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c)
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir} ${smlm_zephyr_dir}/glue
	    ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}/microbit ${PROJECT_SOURCE_DIR}/test)
	target_compile_definitions(${name} PRIVATE SMLM_FAKE_TWIM ${ARGN})
	target_link_libraries(${name} PRIVATE smlmicro smlm_kinds smlm_bus)
endfunction()
smlm_zephyr_i2c_board_test(zephyr_i2c_board)
add_test(NAME zephyr_i2c_board COMMAND zephyr_i2c_board)
add_test(NAME zephyr_i2c_board_unstopped COMMAND zephyr_i2c_board unstopped)
foreach(seed_caught IN ITEMS
    "STOP_KEEPS_BUS|FAILED, the place written behind the quiet: "
    "QUIET_UNRUNG|FAILED, no doorbell for the quiet: ")
	string(REPLACE "|" ";" seed_caught "${seed_caught}")
	list(GET seed_caught 0 seed)
	list(GET seed_caught 1 caught)
	string(TOLOWER zephyr_i2c_board_seed_${seed} name)
	smlm_zephyr_i2c_board_test(${name} SMLM_ZEPHYR_SEED_${seed})
	add_test(NAME ${name} COMMAND ${name})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION "${caught}")
endforeach()

# Programs on the T-Deck's bus, over the model of its controller and a keyboard that the
# test plays.  Their images are the compiler's, so make app-images runs it.
add_executable(zephyr_tdeck_keyboard ${smlm_zephyr_dir}/host/test_tdeck_keyboard.c
    ${smlm_zephyr_dir}/host/i2c_model.c ${smlm_zephyr_dir}/host/esp32s3_i2c_model.c
    ${smlm_zephyr_dir}/tdeck/board.c ${smlm_zephyr_dir}/i2c.c ${smlm_zephyr_dir}/port.c
    ${smlm_zephyr_dir}/glue/i2c_alarm.c ${smlm_zephyr_dir}/glue/boards/esp32s3_i2c.c
    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c)
target_include_directories(zephyr_tdeck_keyboard PRIVATE ${smlm_zephyr_dir}
    ${smlm_zephyr_dir}/glue ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}/tdeck
    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/ports/readymade
    ${PROJECT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/test)
target_compile_definitions(zephyr_tdeck_keyboard PRIVATE SMLM_FAKE_ESP32S3_I2C
    SMLM_FAKE_ONE_BUS SMLM_ZEPHYR_I2C)
target_link_libraries(zephyr_tdeck_keyboard PRIVATE smlmicro smlm_tables smlm_kinds
    smlm_bus smlm_slot)
smlm_zephyr_without_spi(zephyr_tdeck_keyboard)
smlm_tdeck_without_microphone(zephyr_tdeck_keyboard)

# A picture on the T-Deck's screen, over the board's start and the model of its SPI
# controller.  Its images are the compiler's, so make app-images runs it.  The seeds: the
# card's select left as the reset has it, the radio's only pulled up, and the screen's
# select as a program's output.
foreach(seed IN ITEMS "" _seed_select_left _seed_select_pulled _seed_select_driven)
	set(name zephyr_tdeck_screen${seed})
	add_executable(${name} ${smlm_zephyr_dir}/host/test_tdeck_screen.c
	    ${smlm_zephyr_dir}/host/spi_model.c ${smlm_zephyr_dir}/host/esp32s3_spi_model.c
	    ${smlm_zephyr_dir}/host/no_channels.c ${smlm_zephyr_dir}/host/no_buses.c
	    ${smlm_zephyr_dir}/tdeck/board.c ${smlm_zephyr_dir}/tdeck/start.c
	    ${smlm_zephyr_dir}/spi.c ${smlm_zephyr_dir}/i2c.c ${smlm_zephyr_dir}/port.c
	    ${smlm_zephyr_dir}/pins.c ${smlm_zephyr_dir}/glue/boards/esp32s3_spi.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/spi_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c
	    ${PROJECT_SOURCE_DIR}/test/spi_wire.c ${PROJECT_SOURCE_DIR}/test/st7789_model.c)
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir} ${smlm_zephyr_dir}/host
	    ${smlm_zephyr_dir}/tdeck ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/readymade ${PROJECT_SOURCE_DIR}/test)
	target_compile_definitions(${name} PRIVATE SMLM_FAKE_ESP32S3_SPI SMLM_ZEPHYR_SPI
	    SMLM_ZEPHYR_I2C SMLM_ZEPHYR_ROM_LOADER)
	target_link_libraries(${name} PRIVATE smlmicro smlm_tables smlm_kinds smlm_bus
	    smlm_slot)
	smlm_tdeck_without_microphone(${name})
	if(seed)
		string(TOUPPER "SMLM_TDECK${seed}" seed)
		target_compile_definitions(${name} PRIVATE ${seed})
	endif()
endforeach()

# The speaker, from its entry's state to the T-Deck's pads, over a model of the ESP32-S3's
# I2S unit and its DMA.  The seeds, by speaker_seeds.rb: a fault planted in the glue or in the
# speaker's driver, which the named case must fail over, in its own check or in the model's.
function(smlm_zephyr_speaker_test name glue driver player)
	add_executable(${name} ${smlm_zephyr_dir}/host/test_speaker.c
	    ${smlm_zephyr_dir}/host/esp32s3_i2s_model.c ${glue} ${driver} ${player}
	    ${smlm_samples_output_sources})
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/glue/boards ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}/tdeck
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/test)
	target_compile_definitions(${name} PRIVATE SMLM_FAKE_ESP32S3_I2S SMLM_ZEPHYR_SPEAKER)
	target_link_libraries(${name} PRIVATE smlm_unit smlmicro smlm_tables smlm_kinds)
endfunction()
set(smlm_speaker_glue ${smlm_zephyr_dir}/glue/boards/esp32s3_i2s.c)
set(smlm_speaker_driver ${smlm_zephyr_dir}/speaker.c)
set(smlm_speaker_player ${smlm_zephyr_dir}/speaker_i2s.c)
smlm_zephyr_speaker_test(zephyr_speaker ${smlm_speaker_glue} ${smlm_speaker_driver}
    ${smlm_speaker_player})
add_test(NAME zephyr_speaker COMMAND zephyr_speaker)
foreach(seed_case IN ITEMS "glue|marks_stand|test_late" "glue|no_spare|test_late"
    "glue|long_tail|test_sound" "glue|halt_unheard|test_late" "glue|all_sent|test_sound"
    "glue|before_forgotten|test_sent_behind_a_halt" "glue|reads_on|test_failure"
    "glue|data_left|test_sound" "glue|word_first|test_sound" "glue|never_still|test_hang"
    "glue|stale_queue|test_late" "player|loud|test_loudest" "player|loud_below|test_loudest"
    "driver|quiet_at_once|test_end" "driver|stands_unseen|test_hang"
    "driver|no_doorbell|test_sound")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 part)
	list(GET seed_case 1 seed)
	list(GET seed_case 2 case)
	set(name zephyr_speaker_seed_${seed})
	set(glue ${smlm_speaker_glue})
	set(driver ${smlm_speaker_driver})
	set(player ${smlm_speaker_player})
	set(seeded ${CMAKE_CURRENT_BINARY_DIR}/speaker_${seed}.c)
	add_custom_command(OUTPUT ${seeded}
	    COMMAND ${SMLM_RUBY} ${smlm_zephyr_dir}/host/speaker_seeds.rb
	        ${${part}} ${seeded} ${seed}
	    DEPENDS ${${part}} ${smlm_zephyr_dir}/host/speaker_seeds.rb
	        ${PROJECT_SOURCE_DIR}/test/seeded_source.rb VERBATIM)
	set(${part} ${seeded})
	smlm_zephyr_speaker_test(${name} ${glue} ${driver} ${player})
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL (the hardware|${case}:)")
endforeach()

# A tone of a program's over the T-Deck's table and the same model.  Its image is the
# compiler's, so make app-images runs it.  The seed: a port that forgets to ask the speaker
# whether it is quiet.
foreach(seed IN ITEMS "" _seed_speaker_forgotten)
	set(name zephyr_tdeck_speaker${seed})
	add_executable(${name} ${smlm_zephyr_dir}/host/test_tdeck_speaker.c
	    ${smlm_zephyr_dir}/host/esp32s3_i2s_model.c ${smlm_zephyr_dir}/host/no_channels.c
	    ${smlm_zephyr_dir}/host/no_buses.c ${smlm_zephyr_dir}/tdeck/board.c
	    ${smlm_zephyr_dir}/i2c.c ${smlm_zephyr_dir}/port.c ${smlm_zephyr_dir}/pins.c
	    ${smlm_speaker_glue} ${smlm_speaker_driver} ${smlm_speaker_player}
	    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${smlm_samples_output_sources}
	    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c)
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir} ${smlm_zephyr_dir}/host
	    ${smlm_zephyr_dir}/tdeck ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/readymade)
	target_compile_definitions(${name} PRIVATE SMLM_FAKE_ESP32S3_I2S SMLM_ZEPHYR_SPEAKER
	    SMLM_ZEPHYR_I2C SMLM_ZEPHYR_ROM_LOADER)
	target_link_libraries(${name} PRIVATE smlmicro smlm_tables smlm_kinds smlm_bus
	    smlm_slot)
	smlm_tdeck_without_microphone(${name})
	smlm_zephyr_without_spi(${name})
	if(seed)
		string(TOUPPER "SMLM_ZEPHYR${seed}" seed)
		target_compile_definitions(${name} PRIVATE ${seed})
	endif()
endforeach()

# The T-Deck's microphones: the glue of the chip's receiver and the set-up of the converter, over
# a model of both.  The seeds, by microphone_seeds.rb: a fault planted in one of the two, which
# the named case must fail over.
function(smlm_tdeck_microphone_test name glue converter)
	add_executable(${name} ${smlm_zephyr_dir}/host/test_esp32s3_microphone.c
	    ${smlm_zephyr_dir}/host/esp32s3_microphone_model.c ${glue} ${converter})
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/glue/boards ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}/tdeck
	    ${PROJECT_SOURCE_DIR}/test)
	target_compile_definitions(${name} PRIVATE SMLM_FAKE_ESP32S3_MICROPHONE)
	target_link_libraries(${name} PRIVATE smlm_unit)
endfunction()
set(smlm_microphone_glue ${smlm_zephyr_dir}/glue/boards/esp32s3_microphone.c)
set(smlm_microphone_converter ${smlm_zephyr_dir}/tdeck/converter.c)
smlm_tdeck_microphone_test(zephyr_tdeck_microphone ${smlm_microphone_glue}
    ${smlm_microphone_converter})
add_test(NAME zephyr_tdeck_microphone COMMAND zephyr_tdeck_microphone)
foreach(seed_case IN ITEMS "glue|given_early|test_slow" "glue|halt_unheard|test_late"
    "glue|long_tail|test_late" "glue|runs_on|test_stop" "glue|clocks_left|test_sound"
    "glue|unchecked|test_hang" "converter|no_end|test_converter"
    "converter|held|test_line" "converter|lines_kept|test_converter")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 part)
	list(GET seed_case 1 seed)
	list(GET seed_case 2 case)
	set(name zephyr_tdeck_microphone_seed_${seed})
	set(glue ${smlm_microphone_glue})
	set(converter ${smlm_microphone_converter})
	set(seeded ${CMAKE_CURRENT_BINARY_DIR}/tdeck_microphone_${seed}.c)
	add_custom_command(OUTPUT ${seeded}
	    COMMAND ${SMLM_RUBY} ${smlm_zephyr_dir}/host/microphone_seeds.rb
	        ${${part}} ${seeded} ${seed}
	    DEPENDS ${${part}} ${smlm_zephyr_dir}/host/microphone_seeds.rb
	        ${PROJECT_SOURCE_DIR}/test/seeded_source.rb VERBATIM)
	set(${part} ${seeded})
	smlm_tdeck_microphone_test(${name} ${glue} ${converter})
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION "FAIL ${case}:")
endforeach()

# The serial line, from its entries' state to Nordic's controller: the cases of every
# serial driver, and those of a controller that writes memory by itself.  The seeds: the
# last byte taken as it is counted, before it is written; a ring that was written over
# read; an error passed over, or one that comes while the handler works; what the receiver
# held as it stopped left there; what came before the counter was asked for a step untold;
# the word of a stop that nobody asked for believed; a holder told of the loss of the one
# before it; and of an engine that was given up a receiver that goes on, one called quiet
# before it has stopped, and one whose quiet rings no doorbell.
function(smlm_zephyr_line_test name)
	add_executable(${name} ${smlm_zephyr_dir}/host/test_serial_line.c
	    ${smlm_zephyr_dir}/host/uarte_model.c ${smlm_zephyr_dir}/serial_line.c
	    ${smlm_zephyr_dir}/glue/boards/nrf_uarte.c
	    ${PROJECT_SOURCE_DIR}/test/stream_cases.c)
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}/microbit
	    ${PROJECT_SOURCE_DIR}/test)
	target_compile_definitions(${name} PRIVATE SMLM_FAKE_UARTE SMLM_ZEPHYR_SERIAL
	    ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_serial smlm_test_base smlmicro
	    smlm_kinds smlm_run_lines)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
smlm_zephyr_line_test(zephyr_serial_line)
foreach(seed_case IN ITEMS LAST_TRUSTED:test_flow LAPPED:test_late
    ERROR_PASSED:test_damaged ERROR_MEANWHILE:test_damaged_meanwhile
    NOT_EMPTIED:test_held STEP_MISSED:test_flow_meanwhile
    STOP_BELIEVED:test_unasked_stop LOSS_INHERITED:test_dropped_input
    "STILL_LISTENS:the unit is not quiet" QUIET_AT_ONCE:test_given_up
    "QUIET_UNRUNG:no ring told of the quiet")
	string(REPLACE ":" ";" seed_case ${seed_case})
	list(GET seed_case 0 seed)
	list(GET seed_case 1 caught)
	string(TOLOWER ${seed} name)
	smlm_zephyr_line_test(zephyr_serial_line_seed_${name} SMLM_ZEPHYR_SEED_${seed})
	set_tests_properties(zephyr_serial_line_seed_${name} PROPERTIES
	    PASS_REGULAR_EXPRESSION "FAIL.*${caught}|the host sleeps on: ${caught}|the controller: ")
endforeach()

# The board's own test of the line, over the same model: a mistake in it is found here
# and not on a desk.  The seeds: one that a board found, a test that gives up at a slow
# speed while bytes still come; a ring that was written over read; bytes that arrived for a
# holder left to the next, and the last of them alone; a quiet that rings no doorbell; and one that is told before the
# receiver has stopped, whose late bytes the last case alone may find.
function(smlm_zephyr_line_board_test name)
	add_executable(${name} ${smlm_zephyr_dir}/test_line_board.c
	    ${smlm_zephyr_board_gives_up}
	    ${smlm_zephyr_dir}/host/line_board.c
	    ${smlm_zephyr_dir}/host/uarte_model.c ${smlm_zephyr_dir}/serial_line.c
	    ${smlm_zephyr_dir}/glue/boards/nrf_uarte.c)
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}/microbit
	    ${PROJECT_SOURCE_DIR}/test)
	target_compile_definitions(${name} PRIVATE SMLM_FAKE_UARTE SMLM_ZEPHYR_SERIAL
	    SMLM_ZEPHYR_LINE_PAD=3 "SMLM_ZEPHYR_LINE_SAYS=\"a model\"" ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_serial smlmicro smlm_kinds)
endfunction()
smlm_zephyr_line_board_test(zephyr_line_board)
add_test(NAME zephyr_line_board COMMAND zephyr_line_board)
add_test(NAME zephyr_line_board_counted COMMAND zephyr_line_board counted)
foreach(seed_caught IN ITEMS
    "SMLM_ZEPHYR_SEED_WAITS_LESS|1200 baud.*FAILED, neither taken nor told as lost: "
    "SMLM_ZEPHYR_SEED_LAPPED|FAILED, a lap, bytes out of their place: "
    "SMLM_SERIAL_SEED=8|FAILED, another tail than what was unsent: "
    "SMLM_ZEPHYR_SEED_ONE_LEFT|FAILED, another tail than what was unsent: "
    "SMLM_ZEPHYR_SEED_QUIET_UNRUNG|FAILED, no doorbell for the quiet: "
    "SMLM_ZEPHYR_SEED_QUIET_AT_ONCE|FAILED, the reader's place written behind the quiet: ")
	string(REPLACE "|" ";" seed_caught "${seed_caught}")
	list(GET seed_caught 0 seed)
	list(GET seed_caught 1 caught)
	string(REGEX REPLACE "^SMLM_ZEPHYR_SEED_" "" name ${seed})
	string(REPLACE "SMLM_SERIAL_SEED=8" "queue_kept" name ${name})
	string(TOLOWER zephyr_line_board_seed_${name} name)
	smlm_zephyr_line_board_test(${name} ${seed})
	add_test(NAME ${name} COMMAND ${name})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION "${caught}")
endforeach()
target_sources(zephyr_line_board_seed_queue_kept PRIVATE
    ${PROJECT_SOURCE_DIR}/ports/serial/serial.c)
set_property(TEST zephyr_line_board_seed_quiet_at_once PROPERTY
    FAIL_REGULAR_EXPRESSION "FAILED, a place written")

# The times out of a controller's samples of a pad.
add_executable(zephyr_pulse_samples ${smlm_zephyr_dir}/host/test_pulse_samples.c
    ${smlm_zephyr_dir}/pulse_samples.c)
target_include_directories(zephyr_pulse_samples PRIVATE ${smlm_zephyr_dir}
    ${PROJECT_SOURCE_DIR}/test)
target_link_libraries(zephyr_pulse_samples PRIVATE smlm_test_base)
add_test(NAME zephyr_pulse_samples COMMAND zephyr_pulse_samples)

# The recorder of timed pulses, from its entry in a board's table to Nordic's two blocks:
# the cases of every driver of a line, as the nRF52's blocks have it and as the nRF54L15's.
# Each seed, whose test or breach it names, is a fault: a pulse a step short; the trigger's
# level recorded; a pad that is driven high; another's handler between the two starts; a
# pulse on the line's own pad counted from the sample before it; what comes behind the
# turn's time told; the times asked for told in place of those that came; samples that were
# never taken read; any interrupt taken for the end; the blocks left on at the report; the
# samples behind the line's place; a port called quiet under the controller; pads anywhere;
# and a turn that never reports.
function(smlm_zephyr_recorder_test name board)
	add_executable(${name} ${smlm_zephyr_dir}/host/test_recorder.c
	    ${smlm_zephyr_dir}/host/recorder_model.c ${smlm_zephyr_dir}/recorder.c
	    ${smlm_zephyr_dir}/pulse_samples.c ${smlm_zephyr_dir}/glue/boards/nrf_recorder.c
	    ${PROJECT_SOURCE_DIR}/test/pulse_cases.c ${PROJECT_SOURCE_DIR}/test/pulse_wire.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/pulse_driver.c)
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}/${board}
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/test)
	target_compile_definitions(${name} PRIVATE SMLM_FAKE_RECORDER SMLM_ZEPHYR_PULSES
	    SMLM_PINS=75 ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_test_base smlmicro smlm_kinds smlm_bus)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
set(smlm_nrf52_recorder nrf52840dongle CHANNEL_PAD=SMLM_ZEPHYR_LD2_RED)
set(smlm_nrf54l15_recorder nrf54l15 CHANNEL_PAD=SMLM_ZEPHYR_LED1 CONFIG_SOC_SERIES_NRF54L=1)
foreach(chip IN ITEMS nrf52 nrf54l15)
	smlm_zephyr_recorder_test(zephyr_recorder_${chip} ${smlm_${chip}_recorder})
endforeach()
foreach(seed IN ITEMS "SHORT_PULSE:FAIL test_cases" "TRIGGER_RECORDED:is not let go"
    "DRIVEN_HIGH:driven high" "LEAD_UNMASKED:FAIL test_cases"
    "FIRST_ALWAYS_KNOWN:FAIL test_own_pad" "LATE_CUT:FAIL test_cases"
    "COUNT_ASKED:FAIL test_cases" "SHORT_IS_WHOLE:FAIL test_cases" "ANY_END:at work behind the end"
    "LEFT_ON:at work behind the end" "PLACE_WITHOUT_SAMPLES:FAIL test_cases"
    "QUIET_AT_ONCE:FAIL test_given_up" "PADS_ANYWHERE:FAIL test_check"
    "TURN_NEVER_REPORTS:FAIL test_cases")
	string(REGEX MATCH "^[A-Z_]+" fault ${seed})
	string(REGEX REPLACE "^[A-Z_]+:" "" caught ${seed})
	string(TOLOWER ${fault} name)
	smlm_zephyr_recorder_test(zephyr_recorder_seed_${name} ${smlm_nrf54l15_recorder}
	    SMLM_ZEPHYR_SEED_${fault})
	set_tests_properties(zephyr_recorder_seed_${name} PROPERTIES
	    PASS_REGULAR_EXPRESSION "${caught}")
endforeach()

# The boards' own test of timed pulses, over the same model with a part on the line: with
# the first sample at each end of where the glue has it, and with one that it has to
# refuse, which is taken a sample late.  The seed is a pulse that is a step short.
function(smlm_zephyr_pulse_model_test name)
	add_executable(${name} ${smlm_zephyr_dir}/test_pulse_board.c
	    ${smlm_zephyr_board_says} ${smlm_zephyr_dir}/host/pulse_board.c
	    ${smlm_zephyr_dir}/host/recorder_model.c ${smlm_zephyr_dir}/recorder.c
	    ${smlm_zephyr_dir}/pulse_samples.c ${smlm_zephyr_dir}/glue/boards/nrf_recorder.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/pulse_driver.c)
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}/microbit
	    ${PROJECT_SOURCE_DIR}/ports/pins)
	target_compile_definitions(${name} PRIVATE SMLM_FAKE_RECORDER SMLM_ZEPHYR_PULSES
	    SMLM_PINS=42 SMLM_TEST_OWN_CLOCK SMLM_ZEPHYR_PULSE_LINE=3
	    SMLM_ZEPHYR_PULSE_TRIGGER=4 "SMLM_ZEPHYR_PULSE_SAYS=\"a model\"" ${ARGN})
	target_link_libraries(${name} PRIVATE smlmicro smlm_kinds smlm_bus)
endfunction()
smlm_zephyr_pulse_model_test(zephyr_pulse_board)
add_test(NAME zephyr_pulse_board COMMAND zephyr_pulse_board 0)
add_test(NAME zephyr_pulse_board_far COMMAND zephyr_pulse_board 1900)
add_test(NAME zephyr_pulse_board_late COMMAND zephyr_pulse_board 3000)
set_tests_properties(zephyr_pulse_board_late PROPERTIES
    PASS_REGULAR_EXPRESSION "FAILED, the known sample is too late")
smlm_zephyr_pulse_model_test(zephyr_pulse_board_seed_pulse_short
    SMLM_ZEPHYR_SEED_SHORT_PULSE)
add_test(NAME zephyr_pulse_board_seed_pulse_short
    COMMAND zephyr_pulse_board_seed_pulse_short 0)
set_tests_properties(zephyr_pulse_board_seed_pulse_short PROPERTIES
    PASS_REGULAR_EXPRESSION "FAILED, a pulse out of the kind's figures: ")

# The SPI bus, from its entry's state to its chip's controller: the cases of every SPI
# driver, over a model of the controller, whose name, the glue's and the directory of the
# board's figures follow the test's: as the nRF52's controller has them, as the nRF54L15's
# and as the ESP32-S3's.  Each seed, whose test or breach on the wire it names, is a fault: a
# clock above the line's; a select that falls at once behind the last one's rise, clocks at
# once behind that, and a select that rises within the last clock; a reply of which the last byte never came; a transfer that ended short
# told as whole; ones sent for the reply; the bus's pads taken before every select is high;
# a pad of a PWM channel admitted as a select; a turn that never reports; on the
# nRF54L15, the first bit left to the silicon, its help taken back by an event from before
# the start, and the data in sampled later than a part holds it; and on the ESP32-S3, the
# wire's end taken for the arrival of the bytes in memory, a reply told as whole whatever the
# DMA counted, and no interrupt from a transfer that stops short of its count.
function(smlm_zephyr_spi_test name model glue board)
	add_executable(${name} ${smlm_zephyr_dir}/host/test_spi_bus.c
	    ${smlm_zephyr_dir}/host/spi_model.c
	    ${smlm_zephyr_dir}/host/${model}_model.c ${smlm_zephyr_dir}/spi.c
	    ${smlm_zephyr_dir}/glue/boards/${glue}.c
	    ${PROJECT_SOURCE_DIR}/test/spi_cases.c ${PROJECT_SOURCE_DIR}/test/spi_wire.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/spi_driver.c)
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}/${board}
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/test)
	string(TOUPPER SMLM_FAKE_${model} fake)
	target_compile_definitions(${name} PRIVATE ${fake} SMLM_ZEPHYR_SPI
	    SMLM_PINS=75 ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_test_base smlmicro smlm_kinds smlm_bus)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
# The board's own test of the bus, over the same model: with nothing wired and with a wire;
# and a seed that only the wire shows, whose data in is sampled late.
function(smlm_zephyr_spi_board_twin name board)
	add_executable(${name} ${smlm_zephyr_dir}/test_spi_board.c
	    ${smlm_zephyr_board_says} ${smlm_zephyr_dir}/host/spi_board.c
	    ${smlm_zephyr_dir}/host/spi_model.c ${smlm_zephyr_dir}/host/spim_model.c
	    ${smlm_zephyr_dir}/spi.c
	    ${smlm_zephyr_dir}/glue/boards/nrf_spim.c ${PROJECT_SOURCE_DIR}/test/spi_wire.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/spi_driver.c)
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}/${board}
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/test)
	target_compile_definitions(${name} PRIVATE SMLM_FAKE_SPIM SMLM_ZEPHYR_SPI SMLM_PINS=75
	    SMLM_ZEPHYR_SPI_FIRST_SELECT=34 SMLM_ZEPHYR_SPI_SECOND_SELECT=4
	    "SMLM_ZEPHYR_SPI_SAYS=\"a model\"" ${ARGN})
	target_link_libraries(${name} PRIVATE smlmicro smlm_kinds smlm_bus)
endfunction()
smlm_zephyr_spi_board_twin(zephyr_spi_board_nrf52 microbit)
smlm_zephyr_spi_board_twin(zephyr_spi_board_nrf54l15 nrf54l15 CONFIG_SOC_SERIES_NRF54L=1)
foreach(chip IN ITEMS nrf52 nrf54l15)
	add_test(NAME zephyr_spi_board_${chip} COMMAND zephyr_spi_board_${chip})
	add_test(NAME zephyr_spi_board_${chip}_wired COMMAND zephyr_spi_board_${chip} wired)
endforeach()
smlm_zephyr_spi_board_twin(zephyr_spi_board_seed_sampled_late nrf54l15
    CONFIG_SOC_SERIES_NRF54L=1 SMLM_ZEPHYR_SEED_SAMPLED_LATE)
add_test(NAME zephyr_spi_board_seed_sampled_late
    COMMAND zephyr_spi_board_seed_sampled_late wired)
set_tests_properties(zephyr_spi_board_seed_sampled_late PROPERTIES
    PASS_REGULAR_EXPRESSION "8000 kHz.*FAILED, bytes that came in wrong")
set(smlm_nrf52_spi spim nrf_spim nrf52840dongle CHANNEL_PAD=SMLM_ZEPHYR_LD2_RED)
set(smlm_nrf54l15_spi spim nrf_spim nrf54l15 CHANNEL_PAD=SMLM_ZEPHYR_LED1
    CONFIG_SOC_SERIES_NRF54L=1)
set(smlm_esp32s3_spi esp32s3_spi esp32s3_spi host/esp32s3_spi_bus CHANNEL_PAD=5)
foreach(chip IN ITEMS nrf52 nrf54l15 esp32s3)
	smlm_zephyr_spi_test(zephyr_spi_bus_${chip} ${smlm_${chip}_spi})
endforeach()
foreach(seed IN ITEMS "RATE_ABOVE:FAIL test_clocks" "FALLS_AT_ONCE:SPI_FALLS_SOON"
    "CLOCKED_AT_ONCE:SPI_CLOCKED_SOON" "LAST_CLOCK_CUT:SPI_RISES_SOON"
    "ONE_BYTE_SHORT:spi_cases.c" "SHORT_IS_WHOLE:FAIL test_short" "ONES_SENT:FAIL test_clocks"
    "CLAIMED_FIRST:pads are taken before" "SELECT_ANYWHERE:FAIL test_selects"
    "FIRST_BIT:FAIL test_clocks" "STARTED_BEFORE:from before its start"
    "SAMPLED_LATE:FAIL test_cases" "TURN_NEVER_REPORTS:FAIL test_cases")
	string(REGEX MATCH "^[A-Z_]+" fault ${seed})
	string(REGEX REPLACE "^[A-Z_]+:" "" caught ${seed})
	string(TOLOWER ${fault} name)
	smlm_zephyr_spi_test(zephyr_spi_bus_seed_${name} ${smlm_nrf54l15_spi}
	    SMLM_ZEPHYR_SEED_${fault})
	set_tests_properties(zephyr_spi_bus_seed_${name} PROPERTIES
	    PASS_REGULAR_EXPRESSION "${caught}")
endforeach()
foreach(seed IN ITEMS "SMLM_ZEPHYR_SEED_RATE_ABOVE:FAIL test_clocks"
    "SMLM_ZEPHYR_SEED_ONES_SENT:FAIL test_clocks"
    "SMLM_ESP32S3_SEED_WIRE_IS_MEMORY:FAIL test_cases"
    "SMLM_ESP32S3_SEED_LENGTH_UNREAD:FAIL test_short"
    "SMLM_ESP32S3_SEED_STALL_UNHEARD:FAIL test_short")
	string(REGEX MATCH "^[A-Z0-9_]+" fault ${seed})
	string(REGEX REPLACE "^[A-Z0-9_]+:" "" caught ${seed})
	string(REGEX REPLACE "^SMLM_[A-Z0-9]+_" "" name ${fault})
	string(TOLOWER ${name} name)
	smlm_zephyr_spi_test(zephyr_esp32s3_spi_${name} ${smlm_esp32s3_spi} ${fault})
	set_tests_properties(zephyr_esp32s3_spi_${name} PROPERTIES
	    PASS_REGULAR_EXPRESSION "${caught}")
endforeach()

# The ready-made firmware of each board, whose test make check runs with the images
# that the checkout's compiler makes.  The seeds, of the Dongle's: no start is taken
# for an installation's; and a restart of the firmware's own leaves no word.  Of the
# micro:bit's: a report that is said once, on a console that sees no opening.
function(smlm_zephyr_ready_test name board chip board_name)
	add_executable(${name} ${smlm_zephyr_dir}/host/test_ready.c
	    ${smlm_zephyr_dir}/ready.c ${smlm_zephyr_dir}/serve.c
	    ${smlm_zephyr_dir}/port.c
	    ${smlm_zephyr_dir}/host/quiet_pads.c ${smlm_zephyr_dir}/pins.c
	    ${smlm_zephyr_dir}/temperature.c
	    ${smlm_zephyr_dir}/${board}/board.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/temperature_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
	    ${smlm_zephyr_dir}/bluetooth.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/bluetooth_devices.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/characteristic.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/check.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/loader.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/report.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/restart.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c)
	if(board STREQUAL "microbit")
		target_sources(${name} PRIVATE ${smlm_zephyr_dir}/waves.c
		    ${smlm_zephyr_dir}/host/no_waves.c
		    ${smlm_zephyr_dir}/microphone.c ${smlm_zephyr_dir}/host/no_microphone.c
		    ${PROJECT_SOURCE_DIR}/ports/pins/light_driver.c
		    ${PROJECT_SOURCE_DIR}/ports/pins/touch_driver.c ${smlm_zephyr_dir}/host/no_touch.c
		    ${smlm_samples_input_sources}
		    ${smlm_zephyr_dir}/host/no_buses.c ${smlm_zephyr_dir}/i2c.c
		    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c)
		target_compile_definitions(${name} PRIVATE SMLM_ZEPHYR_I2C)
		target_link_libraries(${name} PRIVATE smlm_bus)
	else()
		target_sources(${name} PRIVATE ${smlm_zephyr_dir}/pwm.c)
	endif()
	if(NOT board STREQUAL "nrf52840dongle")
		target_sources(${name} PRIVATE ${smlm_zephyr_dir}/analog.c
		    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c)
	endif()
	if(NOT board STREQUAL "nrf54l15")
		target_sources(${name} PRIVATE ${smlm_zephyr_dir}/host/no_line.c
		    ${smlm_zephyr_dir}/serial_line.c)
		target_compile_definitions(${name} PRIVATE SMLM_ZEPHYR_SERIAL)
		target_link_libraries(${name} PRIVATE smlm_serial)
	endif()
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/${board} ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/readymade)
	target_compile_definitions(${name} PRIVATE ${chip} SMLM_ZEPHYR_TEMPERATURE
	    SMLM_ZEPHYR_BLUETOOTH
	    "SMLM_READY_BOARD=\"${board_name}\""
	    "SMLM_READY_RELEASE=\"${SMLM_RELEASE}\""
	    ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_slot smlmicro smlm_tables smlm_kinds
	    smlm_advertisement)
	smlm_zephyr_without_spi(${name})
	smlm_zephyr_without_pulses(${name})
endfunction()
foreach(seed IN ITEMS "" _seed_not_installed _seed_no_word)
	string(TOUPPER "${seed}" definition)
	if(seed)
		set(definition SMLM_ZEPHYR${definition})
	endif()
	smlm_zephyr_ready_test(zephyr_ready${seed} nrf52840dongle
	    CONFIG_SOC_NRF52840 nRF52840-Dongle ${definition})
endforeach()
smlm_zephyr_ready_test(zephyr_ready_nrf54l15 nrf54l15 CONFIG_SOC_NRF54L15
    nRF54L15-PDK)
smlm_zephyr_ready_test(zephyr_ready_microbit microbit CONFIG_SOC_NRF52833
    micro:bit-V2)
smlm_zephyr_ready_test(zephyr_ready_seed_no_repeat microbit CONFIG_SOC_NRF52833
    micro:bit-V2 SMLM_ZEPHYR_SEED_NO_REPEAT)
find_package(Threads REQUIRED)
# The firmware of the board whose slot is RAM and whose console is Bluetooth's, whole, over
# its table: a hand, a computer and Zephyr's host are the test's.  The seeds: the slot read
# in a start that no load ended, the row that takes bytes in the table of a start that runs
# a program, and a transfer that a second link goes on with.
function(smlm_zephyr_watch_test name)
	add_executable(${name} ${smlm_zephyr_dir}/host/test_watch.c
	    ${smlm_zephyr_dir}/host/radio_script.c ${smlm_zephyr_dir}/host/quiet_pads.c
	    ${smlm_zephyr_dir}/ready.c ${smlm_zephyr_dir}/serve.c
	    ${smlm_zephyr_dir}/hand.c ${smlm_zephyr_dir}/ram_start.c
	    ${smlm_zephyr_dir}/port.c ${smlm_zephyr_dir}/pins.c
	    ${smlm_zephyr_dir}/pwm.c ${smlm_zephyr_dir}/temperature.c
	    ${smlm_zephyr_dir}/bluetooth.c ${smlm_zephyr_dir}/radio_console.c
	    ${smlm_zephyr_dir}/glue/bluetooth.c
	    ${smlm_zephyr_dir}/glue/boards/banglejs2_ready.c
	    ${smlm_zephyr_dir}/glue/boards/banglejs2_feed.c
	    ${smlm_zephyr_dir}/analog.c ${smlm_zephyr_dir}/banglejs2/board.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/advertisement.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/bluetooth_devices.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/characteristic.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/check.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/identifier.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/packets.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/temperature_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/loader.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/report.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/restart.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c
	    ${PROJECT_SOURCE_DIR}/test/bluetooth_bindings.c)
	target_include_directories(${name} BEFORE PRIVATE
	    ${smlm_banglejs2_tables_dir} ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/glue ${smlm_zephyr_dir}/glue/boards
	    ${smlm_zephyr_dir}/banglejs2
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/readymade ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/test)
	target_compile_definitions(${name} PRIVATE CONFIG_BOARD_BANGLEJS2
	    SMLM_ZEPHYR_BLUETOOTH SMLM_ZEPHYR_TEMPERATURE
	    "SMLM_READY_BOARD=\"Bangle.js 2\""
	    "SMLM_READY_RELEASE=\"${SMLM_RELEASE}\"" ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_banglejs2_slot smlmicro smlm_tables
	    smlm_kinds Threads::Threads)
endfunction()
smlm_zephyr_watch_test(zephyr_watch)
add_test(NAME zephyr_watch COMMAND zephyr_watch)
foreach(row IN ITEMS "UNMARKED_SLOT|test_starts|"
    "TAKES_IN_EVERY_START|test_starts|the characteristics of the table"
    "LINK_KEEPS_TRANSFER|test_other_link_goes_on|a transfer that another link went on with")
	string(REPLACE "|" ";" row "${row}")
	list(GET row 0 seed)
	list(GET row 1 case)
	list(GET row 2 text)
	string(TOLOWER "zephyr_watch_seed_${seed}" name)
	smlm_zephyr_watch_test(${name} SMLM_ZEPHYR_SEED_${seed})
	# What reads the slot without its mark runs a program that only an image shows.
	if(text)
		add_test(NAME ${name} COMMAND ${name} ${case})
		set_tests_properties(${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "FAIL ${case}: .*${text}")
	endif()
endforeach()
# What that board gives such a firmware, and which program a start then runs by the mark
# and by what is in the slot, against the rows of the tables.
foreach(seed IN ITEMS "" _seed_unmarked_slot)
	set(name zephyr_banglejs2_ready${seed})
	add_executable(${name} ${smlm_zephyr_dir}/host/test_banglejs2_ready.c
	    ${smlm_zephyr_dir}/glue/boards/banglejs2_ready.c
	    ${smlm_zephyr_dir}/ram_start.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/loader.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/restart.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c)
	target_include_directories(${name} BEFORE PRIVATE
	    ${smlm_banglejs2_tables_dir} ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/glue ${smlm_zephyr_dir}/glue/boards
	    ${PROJECT_SOURCE_DIR}/ports/readymade)
	target_compile_definitions(${name} PRIVATE CONFIG_BOARD_BANGLEJS2)
	target_link_libraries(${name} PRIVATE smlm_banglejs2_slot smlmicro)
	add_test(NAME ${name} COMMAND ${name})
	if(seed)
		target_compile_definitions(${name} PRIVATE
		    SMLM_ZEPHYR_SEED_UNMARKED_SLOT)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "line [0-9]+: .*what the start runs")
	endif()
endforeach()

# The analog input, from the board's table to Zephyr's interface.  The seeds: a
# driver that shifts a count into the scale where it should spread it, a glue that
# waits for the converter for good, and one that asks for a conversion beside one
# that has not ended.
function(smlm_zephyr_analog_test name)
	add_executable(${name} ${smlm_zephyr_dir}/host/test_analog.c
	    ${smlm_zephyr_dir}/glue/analog.c ${smlm_zephyr_dir}/analog.c
	    ${smlm_zephyr_dir}/pins.c ${smlm_zephyr_dir}/nrf54l15/board.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
	    ${smlm_zephyr_no_temperature})
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}/nrf54l15
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/test)
	target_link_libraries(${name} PRIVATE smlm_container_samples
	    smlm_test_base smlmicro smlm_tables smlm_kinds)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	smlm_zephyr_without_spi(${name})
	add_test(NAME ${name} COMMAND ${name})
endfunction()
smlm_zephyr_analog_test(zephyr_analog)
smlm_zephyr_analog_test(zephyr_analog_seed_shifted SMLM_ANALOG_SEED_SHIFTED)
smlm_zephyr_analog_test(zephyr_analog_seed_waits SMLM_ZEPHYR_SEED_WAITS_FOR_GOOD)
smlm_zephyr_analog_test(zephyr_analog_seed_asks_again SMLM_ZEPHYR_SEED_ASKS_AGAIN)
set_tests_properties(zephyr_analog_seed_shifted PROPERTIES
    PASS_REGULAR_EXPRESSION "read_part.. == nearest")
set_tests_properties(zephyr_analog_seed_waits PROPERTIES
    PASS_REGULAR_EXPRESSION "a wait for good")
set_tests_properties(zephyr_analog_seed_asks_again PROPERTIES
    PASS_REGULAR_EXPRESSION "asked beside another")

# The radio driver, from its entries in a board's table to Zephyr's Bluetooth host:
# its advertising (test_bluetooth), and a phone's link (test_bluetooth_link).  The
# seeds of the driver and its glue: the host called by the engine's thread; the
# scheduler held while a call waits; an address drawn at each start; and a refused
# start that waits for the program.  Those of the advertisement itself: a name cut
# short; a list always marked complete; an update for each call; an update's end that
# settles what a reset made outstanding; no pause; and a refused update that counts as
# taken.  Those of the link: rows in the order of the bindings; the rest of a table of
# which Zephyr refused a part; a phone's write that waits for the engine; one whose
# form nobody reads; a sending of the value in place of its copy; one whose end
# settles a newer change; one to a link that has ended; a start tried beside a phone;
# one tried before the connection's storage is free; none behind a phone; none behind
# one that was gone before Zephyr told of it; a phone's slot that outlives its link;
# a port called quiet while the driver's thread still sends; one called quiet before
# Zephyr's last call for a phone; a controller closed at once behind its reset; and of
# a link that Bluetooth does not allow, one with no timeout, one with too long a one
# and one whose board sleeps past it, each of which stays; one that a phone made so later; a sending to it that nothing ends; and
# the least and the greatest timeout refused.
function(smlm_zephyr_bluetooth_test name source)
	add_executable(${name} ${smlm_zephyr_dir}/host/${source}.c
	    ${smlm_zephyr_dir}/host/radio_script.c
	    ${smlm_zephyr_dir}/host/messages_script.c
	    ${smlm_zephyr_dir}/glue/bluetooth.c ${smlm_zephyr_dir}/bluetooth.c
	    ${smlm_zephyr_dir}/messages.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/messages_device.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/messages.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/bluetooth_devices.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/characteristic.c
	    ${PROJECT_SOURCE_DIR}/test/bluetooth_bindings.c)
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/host)
	target_compile_definitions(${name} PRIVATE SMLM_ZEPHYR_MESSAGES)
	target_link_libraries(${name} PRIVATE smlm_advertisement_vectors
	    smlm_bluetooth_check_vectors smlm_phone_vectors
	    smlm_advertisement smlmicro smlm_tables smlm_kinds Threads::Threads)
endfunction()
smlm_zephyr_bluetooth_test(zephyr_bluetooth test_bluetooth)
add_test(NAME zephyr_bluetooth COMMAND zephyr_bluetooth)
smlm_zephyr_bluetooth_test(zephyr_bluetooth_link test_bluetooth_link)
add_test(NAME zephyr_bluetooth_link COMMAND zephyr_bluetooth_link)
# The driver's part of messages between boards, over a scripted radio.
add_executable(zephyr_board_messages ${smlm_zephyr_dir}/host/test_board_messages.c
    ${smlm_zephyr_dir}/messages.c
    ${PROJECT_SOURCE_DIR}/ports/bluetooth/messages_device.c
    ${PROJECT_SOURCE_DIR}/ports/bluetooth/messages.c)
target_compile_definitions(zephyr_board_messages PRIVATE SMLM_ZEPHYR_MESSAGES)
target_include_directories(zephyr_board_messages PRIVATE ${smlm_zephyr_dir}
    ${PROJECT_SOURCE_DIR}/ports/bluetooth ${PROJECT_SOURCE_DIR}/test)
target_link_libraries(zephyr_board_messages PRIVATE smlm_unit smlmicro smlm_kinds
    smlm_tables)
add_test(NAME zephyr_board_messages COMMAND zephyr_board_messages)
# What is kept from the engine's thread, as the kernel says it, here and on the Xtensa core,
# and a debt that nobody is told of.
foreach(row IN ITEMS zephyr_time_kept "zephyr_time_kept_seed_debt_untold|test_threads"
    zephyr_time_kept_xtensa "zephyr_time_kept_xtensa_seed_debt_untold|test_threads")
	string(REPLACE "|" ";" row "${row}")
	list(POP_FRONT row name case)
	add_executable(${name} ${smlm_zephyr_dir}/host/test_time_kept.c
	    ${smlm_zephyr_dir}/glue/time_kept.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/time_kept.c)
	target_compile_definitions(${name} PRIVATE SMLM_FAKE_TRACED)
	if(name MATCHES "xtensa")
		target_compile_definitions(${name} PRIVATE CONFIG_XTENSA=1)
	endif()
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/host ${PROJECT_SOURCE_DIR}/ports/bluetooth
	    ${PROJECT_SOURCE_DIR}/test)
	target_link_libraries(${name} PRIVATE smlm_unit smlmicro smlm_tables)
	add_test(NAME ${name} COMMAND ${name} ${case})
	if(case)
		target_compile_definitions(${name} PRIVATE SMLM_ZEPHYR_SEED_DEBT_UNTOLD)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "FAIL ${case}: .*test_time_kept\\.c:[0-9]+")
	endif()
endforeach()
# The address of the ESP32-S3's board, and a start that failed once and is not tried again.
foreach(row IN ITEMS zephyr_esp32s3_radio
    "zephyr_esp32s3_radio_seed_identity_once|test_controller_failed")
	string(REPLACE "|" ";" row "${row}")
	list(POP_FRONT row name case)
	add_executable(${name} ${smlm_zephyr_dir}/host/test_esp32s3_radio.c
	    ${smlm_zephyr_dir}/glue/boards/esp32s3_radio.c)
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir} ${smlm_zephyr_dir}/host
	    ${PROJECT_SOURCE_DIR}/test)
	target_link_libraries(${name} PRIVATE smlm_unit smlmicro)
	add_test(NAME ${name} COMMAND ${name} ${case})
	if(case)
		target_compile_definitions(${name} PRIVATE SMLM_ZEPHYR_SEED_IDENTITY_ONCE)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "FAIL ${case}: .*test_esp32s3_radio\\.c:[0-9]+")
	endif()
endforeach()
# The radio in each board's table.
foreach(board IN ITEMS nrf54l15 nrf52840dongle)
	set(name zephyr_radio_${board})
	smlm_zephyr_bluetooth_test(${name} test_board_radio)
	target_sources(${name} PRIVATE ${smlm_zephyr_dir}/host/no_pads.c
	    ${smlm_zephyr_dir}/${board}/board.c ${smlm_zephyr_dir}/pins.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/check.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
	    ${smlm_zephyr_no_temperature})
	if(board STREQUAL "nrf54l15")
		target_sources(${name} PRIVATE ${smlm_zephyr_dir}/analog.c
		    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c)
	endif()
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}/${board}
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/src)
	target_compile_definitions(${name} PRIVATE SMLM_ZEPHYR_BLUETOOTH)
	add_test(NAME ${name} COMMAND ${name})
	smlm_zephyr_without_spi(${name})
endforeach()
foreach(row IN ITEMS
    "ZEPHYR_SEED_ENGINE_ENABLES|test_board|called by the engine's thread"
    "ZEPHYR_SEED_HOLDS|test_board|a wait with the scheduler held"
    "ZEPHYR_SEED_DRAWN_ADDRESS|test_board|an address of its own"
    "ZEPHYR_SEED_WAITS_FOR_ENGINE|test_progress|zephyr.starts == tries"
    "ADVERTISEMENT_SEED_NAME_CUT|test_board|on_air..board->empty"
    "ADVERTISEMENT_SEED_ALWAYS_COMPLETE|test_board|on_air..board->empty"
    "ADVERTISEMENT_SEED_EVERY_CALL|test_advertise|zephyr.updates == 1"
    "ADVERTISEMENT_SEED_END_SETTLES|test_change_under_way|on_air"
    "ADVERTISEMENT_SEED_NO_PAUSE|test_refused|calls without an end"
    "ADVERTISEMENT_SEED_REFUSED_SETTLES|test_refused|bluetooth_outstanding"
    "ZEPHYR_SEED_PLACE_UNREAD|test_table|bytes.0. ==|link"
    "ZEPHYR_SEED_SERVES_A_PART|test_table_refused|driver.sleeps|link"
    "ZEPHYR_SEED_CALLBACK_WAITS|test_phone_beside_engine|a callback that waits|link"
    "ZEPHYR_SEED_FLAGS_UNREAD|test_writes|error_of.asked->answer.|link"
    "ZEPHYR_SEED_SENDS_VALUE|test_changed_while_sending|zephyr.told.0.|link"
    "ZEPHYR_SEED_END_SETTLES|test_changed_while_sending|told_last.1|link"
    "ZEPHYR_SEED_ANY_LINK|test_leaves_at_each_step|a connection that is gone|link"
    "ZEPHYR_SEED_TRIES_BESIDE_PHONE|test_connected|zephyr.calls == calls|link"
    "ZEPHYR_SEED_FREE_TOO_EARLY|test_storage_kept|zephyr.starts == 1|link"
    "ZEPHYR_SEED_STAYS_SILENT|test_connected|zephyr.starts == 2|link"
    "ZEPHYR_SEED_GONE_UNSEEN|test_gone_before_told|zephyr.advertises|link"
    "ZEPHYR_SEED_SLOT_KEPT|test_leaves_nothing_behind|phone_asks|link"
    "ZEPHYR_SEED_QUIET_AT_ONCE|test_given_up|bluetooth_quiet|link"
    "ZEPHYR_SEED_RECYCLED_LATE|test_given_up|recycled_waits|link"
    "ZEPHYR_SEED_ROWS_LEFT|test_given_up|zephyr.row_count == 0|link"
    "ZEPHYR_SEED_CLOSES_AT_ONCE|test_given_up|closed with its timer running|link"
    "ZEPHYR_SEED_WAITS_FOR_PHONE|test_given_up|bluetooth_quiet|link"
    "ZEPHYR_SEED_PHONE_HOLDS_MESSAGES|test_message_beside_mute_phone|messages_script.starts|link"
    "ZEPHYR_SEED_TELLS_BY_ITSELF|test_told|a sending that waits for a phone|link"
    "ZEPHYR_SEED_NO_TIMEOUT_TAKEN|test_link_without_end|phone_connected|link"
    "ZEPHYR_SEED_LONG_TIMEOUT_TAKEN|test_link_without_end|phone_connected|link"
    "ZEPHYR_SEED_LONG_SLEEP_TAKEN|test_link_without_end|phone_connected|link"
    "ZEPHYR_SEED_UPDATE_UNREAD|test_link_without_end|phone_connected|link"
    "ZEPHYR_SEED_WAITS_FOR_NOBODY|test_link_without_end|phone_connected|link"
    "ZEPHYR_SEED_EDGES_REFUSED|test_link_that_ends|phone_connected|link")
	string(REPLACE "|" ";" row "${row}")
	list(GET row 0 seed)
	list(GET row 1 case)
	list(GET row 2 text)
	set(source test_bluetooth)
	if(row MATCHES ";link$")
		set(source test_bluetooth_link)
	endif()
	string(TOLOWER "zephyr_bluetooth_${seed}" name)
	smlm_zephyr_bluetooth_test(${name} ${source})
	target_compile_definitions(${name} PRIVATE SMLM_${seed})
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES
	    PASS_REGULAR_EXPRESSION "FAIL ${case}: .*${text}")
endforeach()

# The chip's temperature, from each board's table to Zephyr's interface.  The seeds:
# a driver that answers hundredths of a degree, a glue that waits for the sensor for
# good, one that asks for a measurement beside one that has not ended, and one that
# forgets a thread which still measures when the port is made quiet.
function(smlm_zephyr_temperature_test name board)
	add_executable(${name} ${smlm_zephyr_dir}/host/test_temperature.c
	    ${smlm_zephyr_dir}/host/no_pads.c ${smlm_zephyr_dir}/glue/temperature.c
	    ${smlm_zephyr_dir}/temperature.c ${smlm_zephyr_dir}/pins.c
	    ${smlm_zephyr_dir}/${board}/board.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/temperature_driver.c)
	if(board STREQUAL "nrf54l15")
		target_sources(${name} PRIVATE ${smlm_zephyr_dir}/analog.c
		    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c)
	endif()
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}
	    ${smlm_zephyr_dir}/host ${smlm_zephyr_dir}/${board}
	    ${PROJECT_SOURCE_DIR}/ports/pins)
	target_link_libraries(${name} PRIVATE smlmicro smlm_tables smlm_kinds
	    Threads::Threads)
	target_compile_definitions(${name} PRIVATE SMLM_ZEPHYR_TEMPERATURE ${ARGN})
	smlm_zephyr_without_spi(${name})
	add_test(NAME ${name} COMMAND ${name})
endfunction()
smlm_zephyr_temperature_test(zephyr_temperature nrf54l15)
smlm_zephyr_temperature_test(zephyr_dongle_temperature nrf52840dongle)
smlm_zephyr_temperature_test(zephyr_temperature_seed_hundredths nrf54l15
    SMLM_TEMPERATURE_SEED_HUNDREDTHS)
smlm_zephyr_temperature_test(zephyr_temperature_seed_waits nrf54l15
    SMLM_ZEPHYR_SEED_WAITS_FOR_GOOD)
smlm_zephyr_temperature_test(zephyr_temperature_seed_asks_again nrf54l15
    SMLM_ZEPHYR_SEED_ASKS_AGAIN)
smlm_zephyr_temperature_test(zephyr_temperature_seed_quiet_beside_sensor nrf54l15
    SMLM_ZEPHYR_SEED_QUIET_BESIDE_SENSOR)
set_tests_properties(zephyr_temperature_seed_quiet_beside_sensor PROPERTIES
    PASS_REGULAR_EXPRESSION ": !smlm_zephyr_temperature_quiet")
set_tests_properties(zephyr_temperature_seed_hundredths PROPERTIES
    PASS_REGULAR_EXPRESSION "read_temperature.. == quarters")
set_tests_properties(zephyr_temperature_seed_waits PROPERTIES
    PASS_REGULAR_EXPRESSION "a wait for good")
set_tests_properties(zephyr_temperature_seed_asks_again PROPERTIES
    PASS_REGULAR_EXPRESSION "time_us == from && sensor.asked")
set(smlm_check ${SMLM_RUBY} ${PROJECT_SOURCE_DIR}/test/chokepoint_check.rb)
set(smlm_seeds ${PROJECT_SOURCE_DIR}/test/chokepoint_seeds/zephyr)
add_test(NAME zephyr_chokepoint COMMAND ${smlm_check} zephyr
    ${PROJECT_SOURCE_DIR} ports/zephyr/glue/thread.c ports/zephyr/glue
    ports/zephyr/firmware test/chokepoint_seeds)
add_test(NAME zephyr_chokepoint_seed_refused COMMAND ${smlm_check} zephyr
    ${smlm_seeds} glue/thread.c)
set_tests_properties(zephyr_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION
    "run.c: includes zephyr/kernel.h")
add_test(NAME zephyr_device_chokepoint COMMAND ${smlm_check} zephyr_device
    ${PROJECT_SOURCE_DIR}/ports/zephyr
    glue/boards/nrf54l15.c,glue/boards/nrf54l15_start.c,glue/boards/nrf54l15_chance.c,glue/boards/nrf54l15_start.h,glue/boards/nrf52840.c,glue/boards/nrf52833.c,glue/boards/nrf52_start.h,glue/boards/nrf52840_loader.h,firmware/to_loader.c,host/test_nrf54l15_start.c,host/test_nrf52_start.c,glue/boards/nrf_crystal.c,glue/boards/nrf_twim.c,glue/boards/nrf_spim.c,glue/boards/nrf_recorder.c,glue/boards/nrf_waves.c,glue/boards/nrf_lists.c,firmware/flood/flood.c,firmware/messages/message_pad.c,firmware/messages/turnaround.c,glue/boards/nrf_saadc.c,glue/boards/nrf_microphone.c,glue/boards/nrf_rise.c,glue/boards/nrf_touch.c,glue/boards/esp32s3.c,glue/boards/banglejs2_start.c,glue/boards/banglejs2_feed.c,glue/boards/banglejs2_clock.c,glue/boards/banglejs2_clock_driver.h,glue/boards/banglejs2_ready.c,glue/boards/banglejs2_parts.c,firmware/banglejs2/main.c,firmware/banglejs2/smallest.c,firmware/banglejs2/banglejs2_seeds.c,firmware/banglejs2_rehearsal/first_stage.c,firmware/banglejs2_rehearsal/main.c,firmware/banglejs2_rehearsal/hangs.c,firmware/banglejs2_rehearsal/button.c,firmware/banglejs2_rehearsal/flash_writer.c,firmware/banglejs2_rehearsal/clock.c,firmware/banglejs2_dongle/hand.c,firmware/banglejs2_dongle/measures.c,firmware/arm/core.c,firmware/pad.c,firmware/pads.c,firmware/converter.c,firmware/thermometer.c,firmware/spi/spi_pad.c,firmware/starts.c,firmware/seed_input.c,firmware/arm/seed_unprotected.c,firmware/seed_domain.c,firmware/radio.c,measure/measure_port.h,glue/boards/esp32s3_ready.c,glue/boards/esp32s3_i2c.c,glue/boards/esp32s3_spi.c,glue/boards/esp32s3_i2s.c,glue/boards/esp32s3_i2s.h,glue/boards/esp32s3_microphone.c,glue/boards/esp32s3_radio.c,firmware/ready/xtensa/seed_deep.c,firmware/ready/xtensa/seed_fails.c,glue/boards/nrf_uarte.c,firmware/serial/line_pad.c,firmware/pulse/pulse_pad.c,firmware/looks/looks_board.c)
add_test(NAME zephyr_device_chokepoint_seed_refused COMMAND ${smlm_check}
    zephyr_device ${smlm_seeds} glue/board.c)
set_tests_properties(zephyr_device_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION
    "glue/thread.c: includes hal/nrf_grtc.h")
add_test(NAME zephyr_device_chokepoint_seed_esp_refused COMMAND ${smlm_check}
    zephyr_device ${smlm_seeds} glue/board.c)
set_tests_properties(zephyr_device_chokepoint_seed_esp_refused PROPERTIES
    PASS_REGULAR_EXPRESSION
    "glue/chip.c: includes esp_rom_sys.h.*glue/chip_watchdog.c: includes hal/mwdt_ll.h")
add_test(NAME zephyr_flash_chokepoint COMMAND ${smlm_check} zephyr_flash
    ${PROJECT_SOURCE_DIR}/ports/zephyr firmware/radio.c,glue/slot.c)
add_test(NAME zephyr_flash_chokepoint_seed_refused COMMAND ${smlm_check}
    zephyr_flash ${smlm_seeds} glue/board.c)
set_tests_properties(zephyr_flash_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION "glue/store.c: names flash_area_write")
add_test(NAME zephyr_slot_chokepoint COMMAND ${smlm_check} zephyr_slot
    ${PROJECT_SOURCE_DIR}/ports/zephyr
    ready.c,smlm_zephyr_ready.h,glue/slot.c,glue/thread.c,glue/boards/banglejs2_ready.c,host/test_ready.c,host/test_banglejs2_ready.c,host/test_watch.c)
add_test(NAME zephyr_slot_chokepoint_seed_refused COMMAND ${smlm_check}
    zephyr_slot ${smlm_seeds} glue/board.c)
set_tests_properties(zephyr_slot_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION "glue/store.c: names smlm_zephyr_slot_write")

# For the page of a board with a table here, as board_entries_pico and board_takes_pico are
# for the Pico's (runtime/test/CMakeLists.txt): what prints the table as text, and what
# loads a program over it.  Both have the drivers of the board's firmware: those that each
# board has here, and its own in table_drivers_BOARD, with table_switches_BOARD.
set(table_buses ${smlm_zephyr_dir}/i2c.c ${smlm_zephyr_dir}/host/no_buses.c
    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c)
set(table_drivers_microbit ${table_buses} ${smlm_zephyr_dir}/serial_line.c ${smlm_zephyr_dir}/recorder.c
    ${smlm_zephyr_dir}/pulse_samples.c ${smlm_zephyr_dir}/host/no_line.c
    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c ${smlm_zephyr_dir}/analog.c
    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
    ${smlm_zephyr_dir}/microphone.c ${smlm_zephyr_dir}/host/no_microphone.c
    ${smlm_samples_input_sources}
    ${PROJECT_SOURCE_DIR}/ports/pins/light_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/touch_driver.c ${smlm_zephyr_dir}/host/no_touch.c
    ${PROJECT_SOURCE_DIR}/ports/bus/pulse_driver.c ${smlm_zephyr_no_temperature}
    ${smlm_zephyr_dir}/speaker.c ${smlm_zephyr_dir}/speaker_wave.c
    ${smlm_zephyr_dir}/host/no_lists.c ${smlm_samples_output_sources})
set(table_switches_microbit SMLM_ZEPHYR_SERIAL SMLM_ZEPHYR_PULSES SMLM_ZEPHYR_SPEAKER)
set(table_drivers_nrf52840dongle ${smlm_zephyr_dir}/serial_line.c
    ${smlm_zephyr_dir}/host/no_line.c ${smlm_zephyr_dir}/recorder.c
    ${smlm_zephyr_dir}/pulse_samples.c ${PROJECT_SOURCE_DIR}/ports/bus/pulse_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c ${smlm_zephyr_no_temperature})
set(table_switches_nrf52840dongle SMLM_ZEPHYR_SERIAL SMLM_ZEPHYR_PULSES)
set(table_drivers_nrf54l15 ${smlm_zephyr_dir}/recorder.c ${smlm_zephyr_dir}/pulse_samples.c
    ${PROJECT_SOURCE_DIR}/ports/bus/pulse_driver.c ${smlm_zephyr_dir}/analog.c
    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c ${smlm_zephyr_no_temperature})
set(table_switches_nrf54l15 SMLM_ZEPHYR_PULSES)
set(table_drivers_tdeck ${table_buses} ${smlm_zephyr_dir}/speaker.c ${smlm_zephyr_dir}/speaker_i2s.c
    ${smlm_zephyr_dir}/host/no_i2s.c ${smlm_samples_output_sources}
    ${smlm_zephyr_dir}/microphone.c ${smlm_zephyr_dir}/host/no_microphone.c
    ${smlm_samples_input_sources})
set(table_switches_tdeck SMLM_ZEPHYR_SPEAKER)
function(smlm_zephyr_table_program name board)
	add_executable(${name} EXCLUDE_FROM_ALL ${ARGN}
	    ${smlm_zephyr_dir}/${board}/board.c ${smlm_zephyr_dir}/pins.c
	    ${smlm_zephyr_dir}/spi.c ${smlm_zephyr_dir}/host/no_controllers.c
	    ${smlm_zephyr_dir}/host/no_pads.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/spi_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c ${table_drivers_${board}})
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${smlm_zephyr_dir} ${smlm_zephyr_dir}/${board} ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/readymade)
	target_compile_definitions(${name} PRIVATE BOARD=smlm_board SMLM_ZEPHYR_SPI
	    ${table_switches_${board}})
	target_link_libraries(${name} PRIVATE smlmicro smlm_tables smlm_kinds smlm_bus
	    smlm_serial smlm_slot)
	set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test)
endfunction()
# A table with the radio's entries, as the firmware with Bluetooth and messages has it.
function(smlm_zephyr_table_with_radio name)
	target_sources(${name} PRIVATE ${smlm_zephyr_dir}/host/no_radio.c
	    ${smlm_zephyr_dir}/host/messages_script.c ${smlm_zephyr_dir}/bluetooth.c ${smlm_zephyr_dir}/messages.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/messages_device.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/messages.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/bluetooth_devices.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/characteristic.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/check.c)
	target_include_directories(${name} PRIVATE ${smlm_zephyr_dir}/host
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth)
	target_compile_definitions(${name} PRIVATE SMLM_ZEPHYR_BLUETOOTH SMLM_ZEPHYR_MESSAGES
	    ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_advertisement)
endfunction()
foreach(board IN ITEMS microbit tdeck)
	smlm_zephyr_table_program(board_entries_${board} ${board}
	    ${PROJECT_SOURCE_DIR}/test/board_entries.c)
endforeach()
foreach(board IN ITEMS microbit tdeck nrf52840dongle nrf54l15)
	smlm_zephyr_table_program(board_takes_${board} ${board}
	    ${PROJECT_SOURCE_DIR}/test/board_takes.c)
	target_link_libraries(board_takes_${board} PRIVATE smlm_section_file)
endforeach()
# The micro:bit has the least memory, so a program is loaded in its firmware's own arena.
function(smlm_zephyr_takes_in_its_arena board)
	include(${smlm_zephyr_dir}/${board}/ready_arena.cmake)
	target_compile_definitions(board_takes_${board} PRIVATE
	    SMLM_ARENA_BYTES=${SMLM_CHIP_READY_ARENA})
endfunction()
smlm_zephyr_takes_in_its_arena(microbit)
# The T-Deck's RADIO is for messages alone, so its table has no unit with the other check.
smlm_zephyr_table_with_radio(board_takes_tdeck)
# The seeded fault is a board whose every program with the entry RADIO is refused.
foreach(board IN ITEMS microbit nrf52840dongle nrf54l15)
	smlm_zephyr_table_with_radio(board_takes_${board})
	set(seed board_takes_${board}_seed_messages_in_radio)
	smlm_zephyr_table_program(${seed} ${board} ${PROJECT_SOURCE_DIR}/test/board_takes.c)
	target_link_libraries(${seed} PRIVATE smlm_section_file)
	smlm_zephyr_table_with_radio(${seed} SMLM_ZEPHYR_SEED_MESSAGES_IN_RADIO)
endforeach()
