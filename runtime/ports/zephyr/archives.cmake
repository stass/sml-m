# SPDX-License-Identifier: BSD-2-Clause
#
# What a Zephyr firmware of this core links of ours, compiled with the
# runtime by the runtime's compiler: one archive for each case of the port's
# test firmware, beside the runtime's own.  One whose name begins with radio_
# is for a firmware with a radio, and runs its test while that sends.  The build identifier is the board
# runner's rule, the first word of the SHA-256 of the firmware's name.  An
# archive needs nothing of Zephyr, and none is built unless a Zephyr target
# asks for it.
#
#   SMLM_ZEPHYR_CORE   the name in the files of what a test has of its own for a
#                      core: arm or esp32s3
option(SMLM_ZEPHYR_HOST_CLOCK "The Zephyr port's tests are for an emulator whose \
clock runs with its host's and interrupts when the host lets it" OFF)
if(NOT EXISTS ${CMAKE_CURRENT_LIST_DIR}/test_float_${SMLM_ZEPHYR_CORE}.c)
	message(FATAL_ERROR "Set SMLM_ZEPHYR_CORE to arm or esp32s3")
endif()
include(${PROJECT_SOURCE_DIR}/ports/scripted/schedules.cmake)
include(${PROJECT_SOURCE_DIR}/ports/arm-m/float_steps.cmake)
set(smlm_zephyr ${CMAKE_CURRENT_LIST_DIR})
set(smlm_arm_m ${PROJECT_SOURCE_DIR}/ports/arm-m)

function(smlm_zephyr_archive name)
	string(SHA256 build zephyr_${name})
	string(SUBSTRING ${build} 0 8 build)
	add_library(smlm_zephyr_${name} STATIC EXCLUDE_FROM_ALL
	    ${smlm_zephyr}/run.c ${smlm_zephyr}/port.c ${ARGN})
	if(name MATCHES "^radio_")
		target_sources(smlm_zephyr_${name} PRIVATE
		    ${smlm_zephyr}/test_radio.c)
		target_compile_definitions(smlm_zephyr_${name} PRIVATE
		    SMLM_ZEPHYR_RADIO)
	endif()
	target_compile_options(smlm_zephyr_${name} PRIVATE ${SMLM_FREESTANDING}
	    -ffunction-sections -fdata-sections)
	target_compile_definitions(smlm_zephyr_${name} PRIVATE
	    SMLM_ZEPHYR_BUILD=0x${build}u)
	target_include_directories(smlm_zephyr_${name} PRIVATE ${smlm_zephyr}
	    ${smlm_arm_m} ${PROJECT_SOURCE_DIR}/src ${smlm_scripted})
	target_link_libraries(smlm_zephyr_${name} PRIVATE smlmicro
	    smlm_run_lines smlm_tables smlm_trace_readers)
endfunction()

# A case of test_zephyr.c.
function(smlm_zephyr_case name case)
	smlm_zephyr_archive(${name} ${smlm_zephyr}/test_zephyr.c ${ARGN})
	target_compile_definitions(smlm_zephyr_${name} PRIVATE
	    SMLM_ZEPHYR_CASE_${case})
	if(SMLM_ZEPHYR_HOST_CLOCK)
		target_compile_definitions(smlm_zephyr_${name} PRIVATE
		    SMLM_ZEPHYR_HOST_CLOCK)
	endif()
endfunction()

# A test to the contract of arm-m/port_test.h, in the sources given.
function(smlm_zephyr_port_test name case)
	smlm_zephyr_case(${name} ${case} ${smlm_zephyr}/port_test_zephyr.c
	    ${smlm_arm_m}/port_test.c ${ARGN})
endfunction()

function(smlm_zephyr_script name schedule)
	smlm_zephyr_archive(${name} ${smlm_zephyr}/test_script.c
	    ${smlm_scripted}/scripted.c)
	target_compile_definitions(smlm_zephyr_${name} PRIVATE
	    SMLM_ZEPHYR_SCHEDULE="${schedule}")
endfunction()

# A fault, of which the ESP32-S3 has one, the undefined instruction.
set(smlm_faults_arm ${smlm_arm_m}/fault_cases.c)
set(smlm_faults_esp32s3 ${smlm_zephyr}/test_undefined_esp32s3.c)
function(smlm_zephyr_fault name case)
	smlm_zephyr_case(${name} FAULT ${smlm_faults_${SMLM_ZEPHYR_CORE}})
	target_compile_definitions(smlm_zephyr_${name} PRIVATE
	    SMLM_FAULT_CASE_${case})
endfunction()

smlm_zephyr_fault(fault undefined)
smlm_zephyr_fault(radio_fault undefined)
foreach(case IN ITEMS loop_store data_run)
	smlm_zephyr_fault(${case} ${case})
	smlm_zephyr_fault(seed_unprotected_${case} ${case})
endforeach()
smlm_zephyr_case(stack STACK)
# Each seed runs the test that must fail it, over what the firmware's build
# puts in place of a function of the port.
foreach(name IN ITEMS clock seed_alarm radio_clock radio_seed_lock
    radio_seed_settings)
	smlm_zephyr_port_test(${name} TEST ${smlm_zephyr}/test_clock.c)
endforeach()
foreach(name IN ITEMS wake seed_idle seed_window seed_post radio_wake)
	smlm_zephyr_port_test(${name} TEST ${smlm_zephyr}/test_wake.c)
endforeach()
# The chip's temperature, for an archive whose board's table lists the sensor: its
# driver, and the port's wait for the driver's thread.
function(smlm_zephyr_with_temperature target)
	target_sources(${target} PRIVATE ${smlm_zephyr}/temperature.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/temperature_driver.c)
	target_compile_definitions(${target} PRIVATE SMLM_ZEPHYR_TEMPERATURE)
endfunction()
# The SPI bus, for an archive whose board's table lists it: its driver, and the port's
# wait for the exchanges that are on the wire.
function(smlm_zephyr_with_spi target)
	target_sources(${target} PRIVATE ${smlm_zephyr}/spi.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/bus.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/spi_driver.c)
	target_compile_definitions(${target} PRIVATE SMLM_ZEPHYR_SPI)
	target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR}/ports/bus)
endfunction()
# The speaker, for an archive whose board's table lists it: the driver of sound over the
# board's transmitter, and the port's wait for the runs that it has.
function(smlm_zephyr_with_speaker target player)
	target_sources(${target} PRIVATE ${smlm_zephyr}/speaker.c
	    ${smlm_zephyr}/speaker_${player}.c ${smlm_samples_output_sources})
	target_compile_definitions(${target} PRIVATE SMLM_ZEPHYR_SPEAKER)
endfunction()
# The I2C buses, for an archive whose board's table lists them.
function(smlm_zephyr_with_i2c target)
	target_sources(${target} PRIVATE ${smlm_zephyr}/i2c.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/bus.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c)
	target_compile_definitions(${target} PRIVATE SMLM_ZEPHYR_I2C)
	target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR}/ports/bus)
endfunction()
# The recorder of timed pulses, for an archive whose board's table lists it: its driver, and
# the port's wait for the turns that are to end.
function(smlm_zephyr_with_pulses target)
	target_sources(${target} PRIVATE ${smlm_zephyr}/recorder.c
	    ${smlm_zephyr}/pulse_samples.c ${PROJECT_SOURCE_DIR}/ports/bus/bus.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/pulse_driver.c)
	target_compile_definitions(${target} PRIVATE SMLM_ZEPHYR_PULSES)
	target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR}/ports/bus)
endfunction()
# The SPI bus's test on a board, which needs neither an engine nor a runner: the firmware's
# name, the board, its pin count, the pads of the two parts' selects, what the test says
# that it runs on, and what else it is told.
function(smlm_zephyr_spi_board_test name board pins first second says)
	add_library(smlm_zephyr_${name} STATIC EXCLUDE_FROM_ALL
	    ${smlm_zephyr}/test_spi_board.c ${smlm_zephyr}/test_says.c)
	target_compile_options(smlm_zephyr_${name} PRIVATE ${SMLM_FREESTANDING}
	    -ffunction-sections -fdata-sections)
	target_compile_definitions(smlm_zephyr_${name} PRIVATE SMLM_PINS=${pins}
	    SMLM_ZEPHYR_SPI_FIRST_SELECT=${first} SMLM_ZEPHYR_SPI_SECOND_SELECT=${second}
	    "SMLM_ZEPHYR_SPI_SAYS=\"${says}\"" ${ARGN})
	target_include_directories(smlm_zephyr_${name} PRIVATE ${smlm_zephyr}
	    ${smlm_zephyr}/${board} ${PROJECT_SOURCE_DIR}/ports/pins)
	target_link_libraries(smlm_zephyr_${name} PRIVATE smlmicro smlm_kinds)
	smlm_zephyr_with_spi(smlm_zephyr_${name})
endfunction()
# The SPI bus's test on the nRF54L15, with the selects on P2.10 and P1.11.
smlm_zephyr_spi_board_test(spi_bus nrf54l15 75 74 43 "nRF54L15")
# The test of timed pulses on a board, which needs neither an engine nor a runner: the
# firmware's name, the board, its pin count, the pads of the line and of the trigger, and
# what the test says that it runs on.
function(smlm_zephyr_pulse_board_test name board pins line trigger says)
	add_library(smlm_zephyr_${name} STATIC EXCLUDE_FROM_ALL
	    ${smlm_zephyr}/test_pulse_board.c ${smlm_zephyr}/test_says.c)
	target_compile_options(smlm_zephyr_${name} PRIVATE ${SMLM_FREESTANDING}
	    -ffunction-sections -fdata-sections)
	target_compile_definitions(smlm_zephyr_${name} PRIVATE SMLM_PINS=${pins}
	    SMLM_ZEPHYR_PULSE_LINE=${line} SMLM_ZEPHYR_PULSE_TRIGGER=${trigger}
	    "SMLM_ZEPHYR_PULSE_SAYS=\"${says}\"")
	target_include_directories(smlm_zephyr_${name} PRIVATE ${smlm_zephyr}
	    ${smlm_zephyr}/${board} ${PROJECT_SOURCE_DIR}/ports/pins)
	target_link_libraries(smlm_zephyr_${name} PRIVATE smlmicro smlm_kinds)
	smlm_zephyr_with_pulses(smlm_zephyr_${name})
endfunction()
# On the nRF54L15, on P1.12 and P1.11.
smlm_zephyr_pulse_board_test(pulses nrf54l15 75 44 43 "nRF54L15")

# The radio's driver, for an archive whose board's table lists the radio.
function(smlm_zephyr_with_bluetooth target)
	target_sources(${target} PRIVATE ${smlm_zephyr}/bluetooth.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/advertisement.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/bluetooth_devices.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/characteristic.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/check.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/identifier.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/packets.c)
	target_compile_definitions(${target} PRIVATE SMLM_ZEPHYR_BLUETOOTH)
	target_include_directories(${target} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${target} PRIVATE smlm_kinds)
endfunction()
# Messages between boards, for an archive that has the radio's driver.
function(smlm_zephyr_with_messages target)
	target_sources(${target} PRIVATE ${smlm_zephyr}/messages.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/messages_device.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/messages.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/time_kept.c)
	target_compile_definitions(${target} PRIVATE SMLM_ZEPHYR_MESSAGES)
endfunction()
# The test of messages between two boards, which needs neither an engine nor a runner: the
# firmware's name, and what the test says that it runs on.
function(smlm_zephyr_messages_board_test name says)
	add_library(smlm_zephyr_${name} STATIC EXCLUDE_FROM_ALL
	    ${smlm_zephyr}/test_messages.c ${smlm_zephyr}/test_says.c)
	target_compile_options(smlm_zephyr_${name} PRIVATE ${SMLM_FREESTANDING}
	    -ffunction-sections -fdata-sections)
	target_compile_definitions(smlm_zephyr_${name} PRIVATE
	    "SMLM_ZEPHYR_MESSAGES_SAYS=\"${says}\"")
	target_include_directories(smlm_zephyr_${name} PRIVATE ${smlm_zephyr})
	target_link_libraries(smlm_zephyr_${name} PRIVATE smlmicro smlm_tables)
	smlm_zephyr_with_bluetooth(smlm_zephyr_${name})
	smlm_zephyr_with_messages(smlm_zephyr_${name})
endfunction()
smlm_zephyr_messages_board_test(messages "nRF54L15-PDK")
foreach(name IN ITEMS radio_sleep radio_seed_domain)
	smlm_zephyr_port_test(${name} TEST ${smlm_zephyr}/measure/test_sleep.c)
endforeach()
smlm_zephyr_port_test(post TEST ${smlm_arm_m}/test_post.c)
smlm_zephyr_port_test(radio_post TEST ${smlm_arm_m}/test_post.c)
foreach(name IN ITEMS float seed_registers seed_helper seed_modes radio_float)
	smlm_zephyr_port_test(${name} TEST ${smlm_zephyr}/test_float.c
	    ${smlm_zephyr}/test_float_${SMLM_ZEPHYR_CORE}.c ${smlm_float_step_pass})
	target_include_directories(smlm_zephyr_${name} PRIVATE
	    ${smlm_float_step_dir})
endforeach()
# How often the board starts behind one reset, which the firmware counts.
foreach(name IN ITEMS starts starts_once)
	smlm_zephyr_port_test(${name} TEST ${smlm_zephyr}/test_starts.c)
endforeach()
# For a core that limits no stack.
foreach(name IN ITEMS headroom seed_headroom)
	smlm_zephyr_port_test(${name} TEST ${smlm_zephyr}/test_headroom.c)
endforeach()
foreach(name IN LISTS smlm_schedules)
	smlm_zephyr_script(script_${name}
	    ${smlm_scripted}/schedules/${name}.sched)
	smlm_zephyr_script(radio_script_${name}
	    ${smlm_scripted}/schedules/${name}.sched)
endforeach()
smlm_zephyr_script(script_seed_changed ${smlm_changed_schedule})
# The compiled programs' cycles, with a heap and a stack as large as the
# bare-metal port's.
if(SMLM_BENCH_PROGRAMS)
	foreach(name IN ITEMS programs radio_programs)
		smlm_zephyr_archive(${name} ${smlm_zephyr}/measure/test_programs.c
		    ${smlm_arm_m}/measure.c ${smlm_arm_m}/measure_programs.c
		    ${SMLM_BENCH_PROGRAMS})
		target_compile_definitions(smlm_zephyr_${name} PRIVATE
		    SMLM_MEASURE_HEAP_WORDS=32768 SMLM_MEASURE_PROCESS_WORDS=2048)
		target_include_directories(smlm_zephyr_${name} PRIVATE
		    ${smlm_zephyr}/measure ${PROJECT_SOURCE_DIR}/test)
		target_include_directories(smlm_zephyr_${name} SYSTEM PRIVATE
		    ${SMLM_CMSIS}/CMSIS/Core/Include)
	endforeach()
endif()
# The ready-made firmware of the nRF54L15-PDK.
add_library(smlm_zephyr_ready STATIC EXCLUDE_FROM_ALL
    ${smlm_zephyr}/ready.c ${smlm_zephyr}/serve.c ${smlm_zephyr}/port.c
    ${smlm_zephyr}/pins.c ${smlm_zephyr}/pwm.c ${smlm_zephyr}/analog.c
    ${smlm_zephyr}/nrf54l15/board.c
    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
    ${PROJECT_SOURCE_DIR}/ports/readymade/loader.c
    ${PROJECT_SOURCE_DIR}/ports/readymade/report.c
    ${PROJECT_SOURCE_DIR}/ports/readymade/restart.c
    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c)
target_compile_options(smlm_zephyr_ready PRIVATE ${SMLM_FREESTANDING}
    -ffunction-sections -fdata-sections)
target_compile_definitions(smlm_zephyr_ready PRIVATE SMLM_PINS=75
    "SMLM_READY_BOARD=\"nRF54L15-PDK\""
    "SMLM_READY_RELEASE=\"${SMLM_RELEASE}\"")
target_include_directories(smlm_zephyr_ready PRIVATE ${smlm_zephyr}
    ${smlm_zephyr}/nrf54l15 ${PROJECT_SOURCE_DIR}/ports/pins
    ${PROJECT_SOURCE_DIR}/ports/readymade)
target_link_libraries(smlm_zephyr_ready PRIVATE smlmicro smlm_kinds
    smlm_slot)
smlm_zephyr_with_temperature(smlm_zephyr_ready)
smlm_zephyr_with_spi(smlm_zephyr_ready)
smlm_zephyr_with_pulses(smlm_zephyr_ready)
smlm_zephyr_with_bluetooth(smlm_zephyr_ready)
smlm_zephyr_with_messages(smlm_zephyr_ready)

# The ready-made firmware of a chip whose loader is in its ROM: the archive's name, the
# board's by the identity line, and the board's sources.  The emulated board has two; the
# second's seed takes a flash part of any size for one that has the slot.
if(SMLM_ZEPHYR_CORE STREQUAL "esp32s3")
	function(smlm_zephyr_rom_ready name board)
		add_library(smlm_zephyr_${name} STATIC EXCLUDE_FROM_ALL
		    ${smlm_zephyr}/rom_ready.c ${smlm_zephyr}/serve.c
		    ${smlm_zephyr}/port.c ${smlm_zephyr}/esp32s3/chip_start.c
		    ${ARGN}
		    ${PROJECT_SOURCE_DIR}/ports/readymade/report.c
		    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c)
		target_compile_options(smlm_zephyr_${name} PRIVATE
		    ${SMLM_FREESTANDING} -ffunction-sections -fdata-sections)
		target_compile_definitions(smlm_zephyr_${name} PRIVATE
		    SMLM_ZEPHYR_ROM_LOADER "SMLM_READY_BOARD=\"${board}\""
		    "SMLM_READY_RELEASE=\"${SMLM_RELEASE}\"")
		target_include_directories(smlm_zephyr_${name} PRIVATE ${smlm_zephyr}
		    ${PROJECT_SOURCE_DIR}/ports/pins
		    ${PROJECT_SOURCE_DIR}/ports/readymade)
		target_link_libraries(smlm_zephyr_${name} PRIVATE smlmicro smlm_kinds
		    smlm_slot)
	endfunction()
	foreach(name IN ITEMS ready_rom ready_rom_any_flash)
		smlm_zephyr_rom_ready(${name} "ESP32-S3 in QEMU"
		    ${smlm_zephyr}/esp32s3/board_emulated.c)
	endforeach()
	target_compile_definitions(smlm_zephyr_ready_rom_any_flash PRIVATE
	    SMLM_ESP32S3_SEED_ANY_FLASH)
	smlm_zephyr_rom_ready(tdeck "T-Deck" ${smlm_zephyr}/tdeck/board.c
	    ${smlm_zephyr}/tdeck/start.c ${smlm_zephyr}/pins.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c)
	target_include_directories(smlm_zephyr_tdeck PRIVATE ${smlm_zephyr}/tdeck)
	target_compile_definitions(smlm_zephyr_tdeck PRIVATE SMLM_PINS=49)
	smlm_zephyr_with_i2c(smlm_zephyr_tdeck)
	smlm_zephyr_with_spi(smlm_zephyr_tdeck)
	smlm_zephyr_with_speaker(smlm_zephyr_tdeck i2s)
	target_sources(smlm_zephyr_tdeck PRIVATE ${smlm_zephyr}/microphone.c
	    ${smlm_zephyr}/tdeck/converter.c ${smlm_samples_input_sources})
	smlm_zephyr_with_bluetooth(smlm_zephyr_tdeck)
	smlm_zephyr_with_messages(smlm_zephyr_tdeck)
endif()
if(SMLM_APP_IMAGES)
	foreach(name IN ITEMS app seed_thread seed_priority radio_app)
		smlm_zephyr_port_test(${name} APP ${smlm_arm_m}/test_app.c
		    ${smlm_zephyr}/test_threads.c
		    ${SMLM_APP_IMAGES})
	endforeach()
	get_filename_component(images ${SMLM_APP_IMAGES} DIRECTORY)
	foreach(name IN ITEMS tick radio_tick)
		smlm_zephyr_port_test(${name} TEST ${smlm_arm_m}/test_tick.c
		    ${smlm_arm_m}/test_program.c ${smlm_arm_m}/tick_images.c)
		target_compile_options(smlm_zephyr_${name} PRIVATE
		    --embed-dir=${images})
	endforeach()
	# A test of the devices of the board's table.  Port P2, the last, has 11 pins.
	function(smlm_zephyr_device_test name test seed)
		smlm_zephyr_port_test(${name} TEST ${smlm_zephyr}/${test}
		    ${smlm_zephyr}/pins.c ${smlm_zephyr}/pwm.c ${smlm_zephyr}/analog.c
		    ${smlm_zephyr}/test_to_end.c
		    ${smlm_zephyr}/nrf54l15/board.c
		    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
		    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
		    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
		    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c ${ARGN})
		smlm_zephyr_with_temperature(smlm_zephyr_${name})
		smlm_zephyr_with_spi(smlm_zephyr_${name})
		target_include_directories(smlm_zephyr_${name} PRIVATE
		    ${smlm_zephyr}/nrf54l15 ${PROJECT_SOURCE_DIR}/ports/pins)
		target_compile_options(smlm_zephyr_${name} PRIVATE
		    --embed-dir=${images})
		target_compile_definitions(smlm_zephyr_${name} PRIVATE ${seed}
		    SMLM_PINS=75)
		target_link_libraries(smlm_zephyr_${name} PRIVATE smlm_kinds)
	endfunction()
	# The outputs on PWM channels.  The seeds: a wave whose period and pulse
	# are exchanged; a level that is a wave one step short of its period; and a
	# new period written under a wave.
	foreach(name IN ITEMS lights radio_lights lights_exchanged
	    lights_level_short lights_period_at_once)
		string(REPLACE lights SMLM_ZEPHYR_SEED seed ${name})
		string(TOUPPER ${seed} seed)
		smlm_zephyr_device_test(${name} test_lights.c ${seed}
		    ${smlm_zephyr}/led1_images.c)
	endforeach()
	# The plain pins, with a program that follows one of them.  The seeds: a
	# change behind the look that is not told, an end that leaves its asking,
	# and a report that rings no doorbell.
	smlm_zephyr_device_test(pins test_plain_pins.c "")
	smlm_zephyr_device_test(radio_pins test_plain_pins.c "")
	smlm_zephyr_device_test(pins_change_untold test_plain_pins.c
	    SMLM_INPUT_SEED_CHANGE_UNTOLD)
	smlm_zephyr_device_test(pins_reset_keeps test_plain_pins.c
	    SMLM_INPUT_SEED_RESET_KEEPS)
	smlm_zephyr_device_test(pins_unrung test_plain_pins.c
	    SMLM_ZEPHYR_SEED_UNRUNG)
	# The analog input, with a program that dims LED1 by it.  The seed is in the
	# firmware around it: a converter connected to another pad.
	foreach(name IN ITEMS analog radio_analog seed_input)
		smlm_zephyr_device_test(${name} test_analog.c ""
		    ${smlm_zephyr}/test_costs.c)
	endforeach()
	# The chip's temperature, with a program that lights LED1 by it.
	foreach(name IN ITEMS temperature radio_temperature)
		smlm_zephyr_device_test(${name} test_temperature.c ""
		    ${smlm_zephyr}/test_costs.c)
	endforeach()
	# The radio's driver, by the board's table with all of its devices.  The seeds: a
	# port that is called quiet at once, with the radio still on; and, in the
	# firmware around it, a controller that is closed at once behind its reset.
	foreach(name IN ITEMS advertises advertises_quiet_at_once
	    advertises_closes_at_once)
		string(REPLACE advertises SMLM_ZEPHYR_SEED seed ${name})
		string(TOUPPER ${seed} seed)
		smlm_zephyr_device_test(${name} test_advertises.c ${seed}
		    ${smlm_zephyr}/test_threads.c)
		smlm_zephyr_with_bluetooth(smlm_zephyr_${name})
	endforeach()
	# Each starts the radio itself, behind what it takes without one.
	foreach(name IN ITEMS stop masked seed_hold)
		set(test ${name})
		if(name STREQUAL "seed_hold")
			set(test masked)
		endif()
		smlm_zephyr_port_test(radio_${name} TEST
		    ${smlm_zephyr}/test_${test}.c ${smlm_arm_m}/test_program.c)
		target_compile_options(smlm_zephyr_radio_${name} PRIVATE
		    --embed-dir=${images})
		target_compile_definitions(smlm_zephyr_radio_${name} PRIVATE
		    SMLM_ZEPHYR_TEST_STARTS_RADIO)
	endforeach()
endif()
