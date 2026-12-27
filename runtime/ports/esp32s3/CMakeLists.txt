# SPDX-License-Identifier: BSD-2-Clause
#
# The build for the ESP32-S3's core, which is a core's and no board's: the
# runtime archive under each of the two dispatch strategies that the compiler
# builds for it, with the link check on each, the refusal of the third, and the
# archives that a Zephyr firmware for the core links.
# Configured by the top-level Makefile's check-esp32s3 with toolchain.cmake and
# SMLM_PORT=esp32s3.

if(NOT SMLM_CORE_SQRT STREQUAL none OR NOT SMLM_NO_BORROW_FLAG
    OR SMLM_PORT_SHARED_WORDS)
	message(FATAL_ERROR "This core has no square root instruction and no "
	    "borrow flag, and has a compare-and-swap: configure with "
	    "ports/esp32s3/toolchain.cmake, which sets SMLM_CORE_SQRT to none "
	    "and SMLM_NO_BORROW_FLAG, and not SMLM_PORT_SHARED_WORDS")
endif()

# A strategy the compiler stops building, or begins to build, for this core is
# a failure here, not one quietly left out or let in.
if(NOT smlm_dispatch_offered STREQUAL "switch;goto")
	message(FATAL_ERROR "${CMAKE_C_COMPILER} builds the dispatch strategies "
	    "${smlm_dispatch_offered} for the ESP32-S3, where switch and goto are "
	    "expected")
endif()

# The tail-call strategy is refused by its name, and nothing takes its place.
add_test(NAME dispatch_tail_refused COMMAND ${CMAKE_COMMAND}
    "-DCOMMAND=${CMAKE_COMMAND}|-G|${CMAKE_GENERATOR}|-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}|-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}|-DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}|-DSMLM_RUBY:STRING=${SMLM_RUBY}|-DSMLM_DISPATCH=tail|-B|${CMAKE_CURRENT_BINARY_DIR}/dispatch_refusal|-S"
    -DSOURCE=${PROJECT_SOURCE_DIR}
    "-DEXPECT=dispatch strategy tail is not offered on ${smlm_platform}"
    -P ${PROJECT_SOURCE_DIR}/test/expect_compile_error.cmake)

# The floating-point helpers this archive references, each with the evidence of its
# qualification, which the link check admits and no other.
set(SMLM_FLOAT_HELPERS ${CMAKE_CURRENT_SOURCE_DIR}/float_helpers.txt)
set(SMLM_SANITIZE OFF)
include(${PROJECT_SOURCE_DIR}/test/link_check.cmake)

set(SMLM_APP_IMAGES "" CACHE FILEPATH
    "The app test's programs, app_images.c as app_images.rb wrote it")
# The evidence of the bound of the engine thread's stack.
include(${PROJECT_SOURCE_DIR}/ports/arm-m/stack_bound.cmake)
smlm_stack_ir(smlmicro)
# The bound's reader of this core's code (zephyr/thread_stack.rb), over a small firmware
# that is accepted with a bound that is known, and with one fault each, which is
# refused for its own reason (seed_stack.S).
set(SMLM_XTENSA_OBJDUMP "" CACHE FILEPATH "GNU objdump for the ESP32-S3's core")
set(SMLM_ESP32S3_ROM "" CACHE FILEPATH "The image of the chip's ROM from 0x40000000 on")
set(smlm_leaf_taken "undeclared_target: the address of leaf is taken")
set(smlm_leaf_calls "undeclared_indirect: leaf calls or jumps through a register")
foreach(row IN ITEMS "none|bound 512 bytes" "switches|bound 560 bytes"
    "large_frame|stack_below_bound" "recursion|recursion: .*leaf, worker"
    "loaded_pointer|${smlm_leaf_calls}" "held_in_data|${smlm_leaf_taken}"
    "called_and_stored|${smlm_leaf_taken}" "argument|${smlm_leaf_taken}"
    "returned|${smlm_leaf_taken}"
    "open_frame|undeclared_indirect: worker calls or jumps through a register"
    "end_of_object|undeclared_indirect: kernel calls or jumps"
    "far_label|${smlm_leaf_calls}"
    "rom_pointer|undeclared_indirect: 0x400005d0 calls or jumps"
    "no_entry|no_single_entry: enters_nothing"
    "moved_stack|unknown_stack_write: leaf: movsp"
    "goto_anywhere|unknown_goto_targets: leaf")
	string(REGEX REPLACE "\\|.*$" "" seed "${row}")
	string(REGEX REPLACE "^[^|]*\\|" "" expected "${row}")
	set(name esp32s3_seed_stack_${seed})
	set(elf ${CMAKE_CURRENT_BINARY_DIR}/${name}.elf)
	separate_arguments(flags NATIVE_COMMAND "${SMLM_DEVICE_FLAGS}")
	add_custom_command(OUTPUT ${elf}
	    COMMAND ${CMAKE_C_COMPILER} --target=${CMAKE_C_COMPILER_TARGET} ${flags}
	        -DSMLM_SEED_${seed} -c ${CMAKE_CURRENT_SOURCE_DIR}/seed_stack.S
	        -o ${elf}.o
	    COMMAND ${smlm_compiler_dir}/ld.lld --emit-relocs
	        -T ${CMAKE_CURRENT_SOURCE_DIR}/seed_stack.ld ${elf}.o -o ${elf}
	    DEPENDS seed_stack.S seed_stack.ld VERBATIM)
	add_custom_target(${name} ALL DEPENDS ${elf})
	add_test(NAME ${name} COMMAND ${SMLM_RUBY}
	    ${PROJECT_SOURCE_DIR}/ports/zephyr/thread_stack.rb
	    --objdump ${SMLM_XTENSA_OBJDUMP} --mcpu esp32s3 --code .text
	    --rom ${SMLM_ESP32S3_ROM},0x40000000 --report ${elf}.stack ${elf})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "${expected}")
endforeach()
set(SMLM_ZEPHYR_CORE esp32s3)
include(${PROJECT_SOURCE_DIR}/ports/zephyr/archives.cmake)
