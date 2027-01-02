# SPDX-License-Identifier: BSD-2-Clause
#
# What the Zephyr firmware of a board with this core links of ours beside the
# runtime: the port, the board's table with its drivers, and one program, on the
# nRF52840 Dongle, or the loop of the ready-made firmware.
get_filename_component(smlm_app_images ${SMLM_APP_IMAGES} DIRECTORY)
set(smlm_dongle_sources ${smlm_zephyr}/pins.c ${smlm_zephyr}/pwm.c
    ${smlm_zephyr}/nrf52840dongle/board.c
    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c)
set(smlm_app_sources ${smlm_zephyr}/app.c ${smlm_zephyr}/app_image.c
    ${smlm_dongle_sources})
foreach(program IN ITEMS blink colors button)
	add_library(smlm_zephyr_dongle_${program} STATIC EXCLUDE_FROM_ALL
	    ${smlm_app_sources} ${smlm_zephyr}/port.c)
	# The same code in a test on QEMU's machine, whose main the run's frame calls.
	smlm_zephyr_archive(on_dongle_${program} ${smlm_zephyr}/test_dongle.c
	    ${smlm_app_sources})
	target_compile_definitions(smlm_zephyr_on_dongle_${program} PRIVATE
	    SMLM_ZEPHYR_APP_ENTRY=smlm_zephyr_app_main SMLM_ZEPHYR_NO_FAULT_RECORD)
	foreach(name IN ITEMS dongle on_dongle)
		set(name smlm_zephyr_${name}_${program})
		target_compile_options(${name} PRIVATE ${SMLM_FREESTANDING}
		    -ffunction-sections -fdata-sections
		    --embed-dir=${smlm_app_images})
		target_compile_definitions(${name} PRIVATE SMLM_PINS=64
		    SMLM_ZEPHYR_APP_IMAGE_FILE="dongle_${program}.img")
		target_include_directories(${name} PRIVATE ${smlm_zephyr}
		    ${smlm_zephyr}/nrf52840dongle ${PROJECT_SOURCE_DIR}/ports/pins
		    ${PROJECT_SOURCE_DIR}/ports/readymade)
		target_link_libraries(${name} PRIVATE smlmicro smlm_kinds smlm_slot)
		smlm_zephyr_with_temperature(${name})
	endforeach()
	# QEMU's machine has no unit for the bus, and the programs have no part on it.
	smlm_zephyr_with_spi(smlm_zephyr_dongle_${program})
	set_property(SOURCE ${smlm_zephyr}/app_image.c APPEND PROPERTY
	    OBJECT_DEPENDS ${smlm_app_images}/dongle_${program}.img)
endforeach()

# A board's ready-made firmware: the same port with the board's table and drivers, and
# the loop that runs what the slot holds, with its load mode.  The board's slot has the
# tables of slot.
function(smlm_zephyr_m4f_ready name board pads board_name slot)
	add_library(smlm_zephyr_${name} STATIC EXCLUDE_FROM_ALL ${ARGN}
	    ${smlm_zephyr}/port.c ${smlm_zephyr}/ready.c ${smlm_zephyr}/serve.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/loader.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/report.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/restart.c)
	target_compile_options(smlm_zephyr_${name} PRIVATE ${SMLM_FREESTANDING}
	    -ffunction-sections -fdata-sections)
	target_compile_definitions(smlm_zephyr_${name} PRIVATE SMLM_PINS=${pads}
	    "SMLM_READY_BOARD=\"${board_name}\""
	    "SMLM_READY_RELEASE=\"${SMLM_RELEASE}\"")
	target_include_directories(smlm_zephyr_${name} PRIVATE ${smlm_zephyr}
	    ${smlm_zephyr}/${board} ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/readymade)
	target_link_libraries(smlm_zephyr_${name} PRIVATE smlmicro smlm_kinds
	    ${slot})
	smlm_zephyr_with_temperature(smlm_zephyr_${name})
endfunction()
# The serial line of a board's contacts, for the firmware name.
function(smlm_zephyr_with_serial name)
	target_sources(${name} PRIVATE ${smlm_zephyr}/serial_line.c
	    ${PROJECT_SOURCE_DIR}/ports/serial/serial.c)
	target_compile_definitions(${name} PRIVATE SMLM_ZEPHYR_SERIAL)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/ports/serial)
endfunction()
smlm_zephyr_m4f_ready(dongle_ready nrf52840dongle 64 nRF52840-Dongle smlm_slot
    ${smlm_dongle_sources})
smlm_zephyr_with_serial(smlm_zephyr_dongle_ready)
smlm_zephyr_with_spi(smlm_zephyr_dongle_ready)
smlm_zephyr_with_pulses(smlm_zephyr_dongle_ready)
smlm_zephyr_with_bluetooth(smlm_zephyr_dongle_ready)
smlm_zephyr_with_messages(smlm_zephyr_dongle_ready)

# The micro:bit V2's, whose pads are all plain pins: one firmware without the radio's
# driver, which leaves programs the memory that a radio takes, and one with it.
foreach(name IN ITEMS microbit_ready microbit_bluetooth)
	smlm_zephyr_m4f_ready(${name} microbit 42 micro:bit-V2 smlm_slot
	    ${smlm_zephyr}/pins.c ${smlm_zephyr}/waves.c ${smlm_zephyr}/analog.c
	    ${smlm_zephyr}/microphone.c ${smlm_samples_input_sources}
	    ${smlm_zephyr}/i2c.c ${smlm_zephyr}/microbit/board.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c)
	target_compile_definitions(smlm_zephyr_${name} PRIVATE SMLM_ZEPHYR_I2C)
	smlm_zephyr_with_serial(smlm_zephyr_${name})
	smlm_zephyr_with_spi(smlm_zephyr_${name})
	smlm_zephyr_with_pulses(smlm_zephyr_${name})
	smlm_zephyr_with_speaker(smlm_zephyr_${name} wave)
endforeach()
smlm_zephyr_with_bluetooth(smlm_zephyr_microbit_bluetooth)
smlm_zephyr_with_messages(smlm_zephyr_microbit_bluetooth)

# The serial line's test on each board, which needs neither an engine nor a runner: over
# one pad that both halves have, over a wire between two contacts, and beside the radio.
# A row is the firmware's name, the board, the pad, what the test says that it runs over,
# and what else it is told.
foreach(row IN ITEMS
    "microbit_serial_line|microbit|3|P1 alone, nothing wired"
    "microbit_serial_wire|microbit|3|a wire from P1 to P2|SMLM_ZEPHYR_LINE_WIRE=4"
    "microbit_serial_radio|microbit|3|P1 alone, nothing wired, beside the radio|SMLM_ZEPHYR_LINE_RADIO"
    "dongle_serial_line|nrf52840dongle|13|0.13 alone, nothing wired"
    "dongle_serial_radio|nrf52840dongle|13|0.13 alone, nothing wired, beside the radio|SMLM_ZEPHYR_LINE_RADIO")
	string(REPLACE "|" ";" row "${row}")
	list(POP_FRONT row name board pad says)
	add_library(smlm_zephyr_${name} STATIC EXCLUDE_FROM_ALL
	    ${smlm_zephyr}/test_line_board.c ${smlm_zephyr}/test_says.c
	    ${smlm_zephyr}/test_quiet.c)
	target_compile_options(smlm_zephyr_${name} PRIVATE ${SMLM_FREESTANDING}
	    -ffunction-sections -fdata-sections)
	target_compile_definitions(smlm_zephyr_${name} PRIVATE
	    SMLM_ZEPHYR_LINE_PAD=${pad} "SMLM_ZEPHYR_LINE_SAYS=\"${says}\"" ${row})
	target_include_directories(smlm_zephyr_${name} PRIVATE ${smlm_zephyr}
	    ${smlm_zephyr}/${board})
	target_link_libraries(smlm_zephyr_${name} PRIVATE smlmicro smlm_kinds)
	smlm_zephyr_with_serial(smlm_zephyr_${name})
endforeach()

# The test of the micro:bit's sensors' bus, which needs neither an engine nor a runner.
add_library(smlm_zephyr_microbit_sensor_bus STATIC EXCLUDE_FROM_ALL
    ${smlm_zephyr}/test_i2c_board.c ${smlm_zephyr}/test_says.c ${smlm_zephyr}/test_quiet.c)
target_compile_options(smlm_zephyr_microbit_sensor_bus PRIVATE ${SMLM_FREESTANDING}
    -ffunction-sections -fdata-sections)
target_include_directories(smlm_zephyr_microbit_sensor_bus PRIVATE ${smlm_zephyr}
    ${smlm_zephyr}/microbit)
target_link_libraries(smlm_zephyr_microbit_sensor_bus PRIVATE smlmicro smlm_kinds)
smlm_zephyr_with_i2c(smlm_zephyr_microbit_sensor_bus)

# The SPI bus's test on each board, alone and beside the radio, with the selects on P16 and
# P2 of the micro:bit and on 0.20 and 0.22 of the Dongle.
foreach(alone IN ITEMS bus radio)
	set(radio)
	set(beside)
	if(alone STREQUAL "radio")
		set(radio SMLM_ZEPHYR_SPI_RADIO)
		set(beside ", beside the radio")
	endif()
	smlm_zephyr_spi_board_test(microbit_spi_${alone} microbit 42 34 4
	    "micro:bit V2${beside}" ${radio})
	smlm_zephyr_spi_board_test(dongle_spi_${alone} nrf52840dongle 64 20 22
	    "nRF52840 Dongle${beside}" ${radio})
endforeach()

# The test of timed pulses on each board: on P1 and P2 of the micro:bit, and on 0.13 and
# 0.15 of the Dongle.
smlm_zephyr_pulse_board_test(microbit_pulses microbit 42 3 4 "micro:bit V2")
smlm_zephyr_pulse_board_test(dongle_pulses nrf52840dongle 64 13 15 "nRF52840 Dongle")

# The test of messages between two boards, on each.
smlm_zephyr_messages_board_test(microbit_messages "micro:bit V2")
smlm_zephyr_messages_board_test(dongle_messages "nRF52840 Dongle")

# What looks at twelve pads cost on the micro:bit, whose own part is in the firmware.
add_library(smlm_zephyr_microbit_looks STATIC EXCLUDE_FROM_ALL
    ${PROJECT_SOURCE_DIR}/ports/pins/looks.c ${PROJECT_SOURCE_DIR}/ports/pins/measure_looks.c
    ${smlm_zephyr}/test_says.c)
target_compile_options(smlm_zephyr_microbit_looks PRIVATE ${SMLM_FREESTANDING}
    -ffunction-sections -fdata-sections)
target_include_directories(smlm_zephyr_microbit_looks PRIVATE ${smlm_zephyr}
    ${PROJECT_SOURCE_DIR}/ports/pins)
target_link_libraries(smlm_zephyr_microbit_looks PRIVATE smlmicro)

# What the Bangle.js 2's firmware links in place of the engine's archive and of those of
# the lines that a board says and hears, since its range of flash is the smallest.  In
# the engine, what loads an image, makes its processes and stands around the
# scheduler's work in a call is built for size, and the interpreter, the collector, the
# scheduler and the way of a message for speed; the lines are built for size.
smlm_runtime_archive(smlmicro_watch ${SMLM_DISPATCH_DEFINITION})
smlm_stack_ir(smlmicro_watch)
smlm_link_check(watch smlmicro_watch)
set_property(TARGET smlmicro_watch smlmicro_watch_stack_ir PROPERTY SMLM_PARTS_FOR_SIZE ON)
foreach(source IN ITEMS admission container devices engine loader registrations schemas)
	set_property(SOURCE ${PROJECT_SOURCE_DIR}/src/${source}.c APPEND PROPERTY
	    COMPILE_OPTIONS "$<$<BOOL:$<TARGET_PROPERTY:SMLM_PARTS_FOR_SIZE>>:-Os>")
endforeach()
add_library(smlm_watch_lines STATIC
    ${PROJECT_SOURCE_DIR}/src/loader_line.c ${PROJECT_SOURCE_DIR}/src/run_line.c
    ${PROJECT_SOURCE_DIR}/src/sha256.c ${PROJECT_SOURCE_DIR}/src/slot_header.c
    ${PROJECT_SOURCE_DIR}/src/slot_report.c)
target_compile_options(smlm_watch_lines PRIVATE ${SMLM_FREESTANDING} -Oz
    -ffunction-sections -fdata-sections)
target_link_libraries(smlm_watch_lines PRIVATE smlm_banglejs2_slot)

# Its ready-made firmware's own code, built for size.  The program is the one that runs
# in every start but the one behind a load.  The headers of the board's own tables hide
# the other boards', of the same names.  banglejs2_on_dongle is the same code for an
# nRF52840 Dongle, whose reset is where the watch has its motor.
foreach(name IN ITEMS banglejs2_ready banglejs2_on_dongle)
	smlm_zephyr_m4f_ready(${name} banglejs2 32 "Bangle.js 2" smlm_banglejs2_slot
	    ${smlm_zephyr}/pins.c ${smlm_zephyr}/pwm.c ${smlm_zephyr}/analog.c
	    ${smlm_zephyr}/banglejs2/board.c
	    ${smlm_zephyr}/ram_start.c ${smlm_zephyr}/app_image.c
	    ${smlm_zephyr}/hand.c ${smlm_zephyr}/radio_console.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c)
	smlm_zephyr_with_bluetooth(smlm_zephyr_${name})
	target_include_directories(smlm_zephyr_${name} BEFORE PRIVATE
	    ${smlm_banglejs2_tables_dir} ${smlm_zephyr}/glue/boards)
	target_compile_options(smlm_zephyr_${name} PRIVATE -Oz
	    --embed-dir=${smlm_app_images})
	target_compile_definitions(smlm_zephyr_${name} PRIVATE
	    SMLM_ZEPHYR_APP_IMAGE_FILE="banglejs2_buzz.img")
endforeach()
target_compile_definitions(smlm_zephyr_banglejs2_on_dongle PRIVATE
    SMLM_BANGLEJS2_ON_DONGLE)
set_property(SOURCE ${smlm_zephyr}/app_image.c APPEND PROPERTY
    OBJECT_DEPENDS ${smlm_app_images}/banglejs2_buzz.img)
