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
set(SMLM_ZEPHYR_CORE esp32s3)
include(${PROJECT_SOURCE_DIR}/ports/zephyr/archives.cmake)
