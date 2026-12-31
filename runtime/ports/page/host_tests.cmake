# SPDX-License-Identifier: BSD-2-Clause
#
# The board that a page draws, built for this machine: test_page drives it on programs
# written by hand, and page_runner on a program's image, for the comparison with the
# WebAssembly module (check_page.rb).  Each seed is the port with one fault, which one
# named case of test_page finds, or the comparison.

include(${CMAKE_CURRENT_LIST_DIR}/page.cmake)

# The board alone, and with each fault: a library of each, which has no C library in it.
add_library(smlm_page STATIC)
smlm_page_board(smlm_page)
foreach(seed IN ITEMS inverted unjudged any_size clock_back whole_run)
	string(TOUPPER ${seed} fault)
	add_library(smlm_page_seed_${seed} STATIC)
	smlm_page_board(smlm_page_seed_${seed} SMLM_PAGE_SEED_${fault})
endforeach()
add_library(smlm_page_seed_one_word STATIC)
smlm_page_board(smlm_page_seed_one_word SMLM_WORDS_SEED_ONE_WORD)

# What writes the forbidden samples for the test of the module.
add_executable(page_forbidden ${CMAKE_CURRENT_LIST_DIR}/page_forbidden.c)
target_link_libraries(page_forbidden PRIVATE smlm_forbidden_samples
    smlm_verdict smlm_section_file)

function(smlm_page_test name board)
	add_executable(${name} ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/test_page.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/test
	    ${smlm_root}/tools/smlm-verify
	    ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE ${board} smlm_forbidden_samples
	    smlm_container_samples
	    smlm_test_base smlmicro smlm_tables smlm_kinds)
	add_test(NAME ${name} COMMAND ${name})
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endfunction()
smlm_page_test(test_page smlm_page)

foreach(seed_case IN ITEMS "inverted|test_blinks|smlm_page_level.PIN. is"
    "unjudged|test_forbidden|smlm_page_start.CHANCE. is 0, expected 2"
    "any_size|test_room|smlm_page_room_for.most . 1. == NULL"
    "clock_back|test_clock|smlm_page_level.PIN. is 2")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	list(GET seed_case 2 check)
	set(name test_page_seed_${seed})
	smlm_page_test(${name} smlm_page_seed_${seed})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_page\\.c:[0-9]+: ${check}")
endforeach()

foreach(seed IN ITEMS "" _seed_inverted _seed_whole_run _seed_one_word)
	add_executable(page_runner${seed} ${CMAKE_CURRENT_LIST_DIR}/page_runner.c)
	target_link_libraries(page_runner${seed} PRIVATE smlm_page${seed}
	    smlm_section_file)
endforeach()
