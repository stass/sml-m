# SPDX-License-Identifier: BSD-2-Clause
#
# The boards that a page draws, built for this machine: test_parts looks at the parts
# apart from any program, test_page_talk at the made-up voice and at the other board that
# is a parrot, test_page_pulses at the line of timed pulses, test_page drives
# the Pico on programs written by hand, and page_runner_BOARD a board on a program's image,
# for the comparison with its WebAssembly module (check_page.rb).  Each seed is the port
# with one fault, which one named case of test_page or test_parts finds, or the comparison.

include(${CMAKE_CURRENT_LIST_DIR}/page.cmake)

# The board alone, and with each fault: a library of each, which has no C library in it.
add_library(smlm_page STATIC)
smlm_page_board(smlm_page pico)
foreach(seed IN ITEMS inverted unjudged any_size clock_back whole_run
    whole_period pulled half_turn no_library red_first no_latch one_short
    column_right any_address bit_exchanged no_sign turn_left row_shifted red_for_blue
    led_right any_time room_lent)
	string(TOUPPER ${seed} fault)
	add_library(smlm_page_seed_${seed} STATIC)
	smlm_page_board(smlm_page_seed_${seed} pico SMLM_PAGE_SEED_${fault})
endforeach()
add_library(smlm_page_seed_one_word STATIC)
smlm_page_board(smlm_page_seed_one_word pico SMLM_WORDS_SEED_ONE_WORD)

# The Interstate 75 W, with the faults that its panel and its table can have.
add_library(smlm_page_interstate75w STATIC)
smlm_page_board(smlm_page_interstate75w interstate75w)
foreach(seed IN ITEMS row_shifted red_for_blue named_wrong)
	string(TOUPPER ${seed} fault)
	add_library(smlm_page_interstate75w_seed_${seed} STATIC)
	smlm_page_board(smlm_page_interstate75w_seed_${seed} interstate75w
	    SMLM_PAGE_SEED_${fault})
endforeach()

# The micro:bit V2, with the faults that its own parts and its table can have.
add_library(smlm_page_microbit STATIC)
smlm_page_board(smlm_page_microbit microbit)
set(smlm_page_microbit_seeds led_right any_time rows_for_columns buttons_exchanged clap_lasts
    voice_goes_on run_twice keeps_what_it_said)
foreach(seed IN LISTS smlm_page_microbit_seeds)
	string(TOUPPER ${seed} fault)
	add_library(smlm_page_microbit_seed_${seed} STATIC)
	smlm_page_board(smlm_page_microbit_seed_${seed} microbit SMLM_PAGE_SEED_${fault})
endforeach()

# What writes the forbidden samples for the test of the module.
add_executable(page_forbidden ${CMAKE_CURRENT_LIST_DIR}/page_forbidden.c)
target_link_libraries(page_forbidden PRIVATE smlm_forbidden_samples
    smlm_verdict smlm_section_file)

# The programs of spec/page and the part of each of their devices, for test_parts.
set(smlm_page_vectors_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/page)
add_custom_command(
    OUTPUT ${smlm_page_vectors_dir}/smlm_page_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/page_vectors.rb
        ${smlm_page_vectors_dir}
    DEPENDS ${smlm_tables_inputs} ${smlm_root}/spec/page/cases/parts.dl
    COMMENT "Generating the programs of spec/page"
    VERBATIM)
add_library(smlm_page_vectors INTERFACE
    ${smlm_page_vectors_dir}/smlm_page_vectors.h)
target_include_directories(smlm_page_vectors INTERFACE ${smlm_page_vectors_dir})

function(smlm_page_test name test board)
	add_executable(${name} ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/${test}.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/test
	    ${smlm_root}/tools/smlm-verify
	    ${PROJECT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/rp2)
	target_link_libraries(${name} PRIVATE ${board} smlm_forbidden_samples
	    smlm_container_samples smlm_page_vectors
	    smlm_test_base smlmicro smlm_tables smlm_kinds)
	add_test(NAME ${name} COMMAND ${name})
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endfunction()
smlm_page_test(test_page test_page smlm_page)
smlm_page_test(test_parts test_parts smlm_page)
smlm_page_test(test_page_pulses test_pulses smlm_page)
smlm_page_test(test_page_talk test_talk smlm_page_microbit)
target_include_directories(test_page_talk PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../bluetooth)
target_link_libraries(test_page_talk PRIVATE m)
target_include_directories(test_page_pulses PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/../bus ${CMAKE_CURRENT_LIST_DIR}/../pins)

foreach(seed_case IN ITEMS
    "inverted|test_page|test_blinks|smlm_page_level.PIN. is"
    "unjudged|test_page|test_forbidden|smlm_page_start.CHANCE, 0. is 0, expected 2"
    "any_size|test_page|test_room|smlm_page_room_for.most . 1. == NULL"
    "room_lent|test_page|test_room_of_a_program|smlm_page_run.GRANT. is"
    "clock_back|test_page|test_clock|smlm_page_level.PIN. is 2"
    "whole_period|test_parts|test_wave|smlm_page_light_share.&light, 10100. == 0.25"
    "pulled|test_parts|test_level_of_a_button|.smlm_page_button_level.true, true."
    "half_turn|test_parts|test_turn|smlm_page_turned_count.32768. is 1024"
    "no_library|test_parts|test_placing|part is 1, expected 0"
    "red_first|test_parts|test_order_of_colors|smlm_page_strip_colors.&strip, LATER..0. is 9, expected 5"
    "no_latch|test_page|test_strip|strip_shows.0, 9."
    "row_shifted|test_parts|test_panel|colors.i. is"
    "red_for_blue|test_parts|test_panel|colors.i. is"
    "led_right|test_parts|test_matrix|red_of.&matrix, y, x, now. is 0, expected 255"
    "any_time|test_parts|test_matrix|red_of.&matrix, y, x, now. is 255, expected 136"
    "column_right|test_parts|test_screen|smlm_ssd1306_glass.&chip, 2, 5. is 159, expected 1"
    "any_address|test_parts|test_addresses|exchange_at.0x3e, opens, sizeof.opens., 1. is 67, expected 258"
    "bit_exchanged|test_parts|test_dht_reading|dht22_says.210, humidity."
    "turn_left|test_page|test_stop_in_a_turn|smlm_page_pulses_due.. == SMLM_NEVER"
    "no_sign|test_parts|test_dht_reading|dht22_says.temperature, 450.")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 test)
	list(GET seed_case 2 case)
	list(GET seed_case 3 check)
	set(name ${test}_seed_${seed})
	smlm_page_test(${name} ${test} smlm_page_seed_${seed})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*${test}\\.c:[0-9]+: ${check}")
endforeach()

foreach(seed IN ITEMS "" _seed_inverted _seed_whole_run _seed_one_word
    _seed_pulled _seed_one_short _seed_bit_exchanged)
	add_executable(page_runner_pico${seed} ${CMAKE_CURRENT_LIST_DIR}/page_runner.c)
	target_link_libraries(page_runner_pico${seed} PRIVATE smlm_page${seed}
	    smlm_section_file m)
endforeach()
foreach(seed IN ITEMS "" _seed_row_shifted _seed_red_for_blue _seed_named_wrong)
	add_executable(page_runner_interstate75w${seed}
	    ${CMAKE_CURRENT_LIST_DIR}/page_runner.c)
	target_link_libraries(page_runner_interstate75w${seed} PRIVATE
	    smlm_page_interstate75w${seed} smlm_section_file m)
endforeach()
list(TRANSFORM smlm_page_microbit_seeds PREPEND _seed_)
foreach(seed IN ITEMS "" ${smlm_page_microbit_seeds})
	add_executable(page_runner_microbit${seed} ${CMAKE_CURRENT_LIST_DIR}/page_runner.c)
	target_link_libraries(page_runner_microbit${seed} PRIVATE
	    smlm_page_microbit${seed} smlm_section_file m)
endforeach()
