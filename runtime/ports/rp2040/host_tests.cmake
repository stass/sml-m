# SPDX-License-Identifier: BSD-2-Clause
#
# The RP2040 port's host tests, built for the machine the build runs on: the
# bound on the USB host's control requests (control.h), whose seeds drop a
# bound; the counts of a PWM wave (pwm_wave.h), whose seed makes a high time one
# count longer; which Pico the firmware runs on (which_pico.c); the refusal of a
# board's file that names another chip than the build's; and the I2C bus (i2c.c).
# Each seed's test must fail.

foreach(variant IN ITEMS plain SEED_DIRECTION_IGNORED SEED_ENDPOINT_IGNORED)
	set(name rp2040_control_${variant})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_control.c)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR})
	add_test(NAME ${name} COMMAND ${name})
	if(NOT variant STREQUAL plain)
		target_compile_definitions(${name} PRIVATE SMLM_RP2040_${variant})
		set_tests_properties(${name} PROPERTIES WILL_FAIL ON)
	endif()
endforeach()

foreach(variant IN ITEMS plain SEED_HIGH_ONE_OFF)
	set(name rp2040_pwm_wave_${variant})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_pwm_wave.c)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR})
	add_test(NAME ${name} COMMAND ${name})
	if(NOT variant STREQUAL plain)
		target_compile_definitions(${name} PRIVATE SMLM_RP2040_${variant})
		set_tests_properties(${name} PROPERTIES WILL_FAIL ON)
	endif()
endforeach()

# The look at the start that tells a Pico from a Pico W (which_pico.c), over a
# model of each board; its seeds leave out the pad's pull-up, and the step that
# gives the wireless chip's power pin to the processor.
smlm_need_kinds("the RP2040 port's host tests")
foreach(variant IN ITEMS plain SEED_NO_PULL_UP SEED_POWER_NOT_TAKEN)
	set(name rp2040_which_pico_${variant})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_which_pico.c
	    ${CMAKE_CURRENT_LIST_DIR}/which_pico.c)
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/rp2040 ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/bus)
	target_link_libraries(${name} PRIVATE smlmicro smlm_kinds smlm_run_lines)
	add_test(NAME ${name} COMMAND ${name})
	if(NOT variant STREQUAL plain)
		target_compile_definitions(${name} PRIVATE SMLM_RP2040_${variant})
		set_tests_properties(${name} PROPERTIES WILL_FAIL ON)
	endif()
endforeach()

add_test(NAME rp2040_other_chip_refused COMMAND ${CMAKE_COMMAND}
    "-DCOMMAND=${CMAKE_C_COMPILER}|${SMLM_C_STANDARD}|-fsyntax-only|-I${CMAKE_CURRENT_LIST_DIR}|-I${CMAKE_CURRENT_LIST_DIR}/rp2040|-I${PROJECT_SOURCE_DIR}/ports/pins|-I${PROJECT_SOURCE_DIR}/ports/bus|-I${PROJECT_SOURCE_DIR}/include|-I${SMLM_KINDS}"
    -DSOURCE=${CMAKE_CURRENT_LIST_DIR}/seed_other_chip.c
    -DEXPECT=SMLM_CHIP_IS_RP2350
    -P ${PROJECT_SOURCE_DIR}/test/expect_compile_error.cmake)

# The driver of the I2C bus over a model of its hardware, with the cases of every
# I2C driver.  The hardware is the same on every chip of the port, and the driver has
# no number of a chip, so one chip's header stands for all.  Its seeds: more replies
# on their way than the controller holds, a transfer without an end where no stop
# can come, a stop of another controller taken for the transfer's own, and a data
# line that is clocked on though it is free.
function(smlm_rp2040_i2c_test name)
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_i2c_bus.c
	    ${CMAKE_CURRENT_LIST_DIR}/i2c.c ${CMAKE_CURRENT_LIST_DIR}/i2c_model.c
	    ${PROJECT_SOURCE_DIR}/test/i2c_cases.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c)
	target_compile_options(${name} PRIVATE
	    -include ${CMAKE_CURRENT_LIST_DIR}/i2c_model.h)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}
	    ${CMAKE_CURRENT_LIST_DIR}/rp2040 ${PROJECT_SOURCE_DIR}/test)
	target_link_libraries(${name} PRIVATE smlm_test_base smlmicro smlm_kinds
	    smlm_bus smlm_run_lines)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
smlm_rp2040_i2c_test(rp2040_i2c_bus)
foreach(seed IN ITEMS REPLIES_OVERRUN STOP_UNBOUNDED ANY_STOP CLOCKED_ON
    STOP_ASKED_LAST FILLED_ON)
	string(TOLOWER ${seed} name)
	smlm_rp2040_i2c_test(rp2040_i2c_bus_seed_${name} SMLM_RP2040_SEED_${seed})
	set_tests_properties(rp2040_i2c_bus_seed_${name} PROPERTIES WILL_FAIL ON)
endforeach()
