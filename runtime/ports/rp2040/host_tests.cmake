# SPDX-License-Identifier: BSD-2-Clause
#
# The RP2040 port's host tests, built for the machine the build runs on: the
# bound on the USB host's control requests (control.h), whose seed drops the
# bound; the counts of a PWM wave (pwm_wave.h), whose seed makes a high time one
# count longer; which Pico the firmware runs on (which_pico.c); and the refusal of a
# board's file that names another chip than the build's.  Each seed's test must fail.

foreach(variant IN ITEMS plain SEED_DIRECTION_IGNORED)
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
	    ${CMAKE_CURRENT_LIST_DIR}/rp2040 ${PROJECT_SOURCE_DIR}/ports/pins)
	target_link_libraries(${name} PRIVATE smlmicro smlm_kinds smlm_run_lines)
	add_test(NAME ${name} COMMAND ${name})
	if(NOT variant STREQUAL plain)
		target_compile_definitions(${name} PRIVATE SMLM_RP2040_${variant})
		set_tests_properties(${name} PROPERTIES WILL_FAIL ON)
	endif()
endforeach()

add_test(NAME rp2040_other_chip_refused COMMAND ${CMAKE_COMMAND}
    "-DCOMMAND=${CMAKE_C_COMPILER}|${SMLM_C_STANDARD}|-fsyntax-only|-I${CMAKE_CURRENT_LIST_DIR}|-I${CMAKE_CURRENT_LIST_DIR}/rp2040|-I${PROJECT_SOURCE_DIR}/ports/pins|-I${PROJECT_SOURCE_DIR}/include|-I${SMLM_KINDS}"
    -DSOURCE=${CMAKE_CURRENT_LIST_DIR}/seed_other_chip.c
    -DEXPECT=SMLM_CHIP_IS_RP2350
    -P ${PROJECT_SOURCE_DIR}/test/expect_compile_error.cmake)
