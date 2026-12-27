# SPDX-License-Identifier: BSD-2-Clause
#
# The host tests of what the M-profile ports share, built for the machine the
# build runs on: the check of a measurement window (measure_window.h), a pure
# decision, and the memory functions by words (memory.c).  The window's seed
# builds it with the expected count wrapping as the cycle counter does, and the
# test must fail.

foreach(variant IN ITEMS plain SEED_WRAPPED_WINDOW)
	set(name measure_window_${variant})
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_measure_window.c)
	add_test(NAME ${name} COMMAND ${name})
	if(NOT variant STREQUAL plain)
		target_compile_definitions(${name} PRIVATE
		    SMLM_MEASURE_${variant})
		set_tests_properties(${name} PROPERTIES WILL_FAIL ON)
	endif()
endforeach()

# The memory functions, under names of their own beside the host's: each length
# to 70 bytes at each alignment of both ranges, and every overlap.  The seed
# copies forward over a range that overlaps, and the test must fail.  They are
# compiled freestanding, as the firmware's are: a hosted compiler may turn their
# loops into calls of the host's functions, which are then what is tested.  So are
# those for a core without unaligned access, where the sanitizer build finds a
# word that is not aligned.
set(smlm_memory_names words aligned_words)
set(smlm_memory_sources ${CMAKE_CURRENT_LIST_DIR}/memory.c
    ${CMAKE_CURRENT_LIST_DIR}/../riscv32/memory.c)
foreach(words memory IN ZIP_LISTS smlm_memory_names smlm_memory_sources)
	foreach(variant IN ITEMS plain SEED_FORWARD_ONLY)
		set(name memory_by_${words}_${variant})
		add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/test_memory.c)
		target_compile_options(${name} PRIVATE -ffreestanding
		    -fno-strict-aliasing)
		target_compile_definitions(${name} PRIVATE
		    SMLM_MEMORY_SOURCE="${memory}")
		# The Arm ports take their memcmp from a C library.
		if(words STREQUAL aligned_words)
			target_compile_definitions(${name} PRIVATE
			    SMLM_MEMORY_COMPARES)
		endif()
		add_test(NAME ${name} COMMAND ${name})
		if(NOT variant STREQUAL plain)
			target_compile_definitions(${name} PRIVATE
			    SMLM_MEMORY_${variant})
			set_tests_properties(${name} PROPERTIES WILL_FAIL ON)
		endif()
	endforeach()
endforeach()
