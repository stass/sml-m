# SPDX-License-Identifier: BSD-2-Clause
#
# The build of the Cortex-M0+ for a port whose toolchain file includes the core's
# options.cmake: the link check on the runtime archive, which admits the core's
# floating-point helpers; the refusal of the shared words' assertion; and the
# firmware that qualifies those helpers, on QEMU.  It gives the port
# SMLM_CORE_MCPU, the core's name to the stack bound, and SMLM_CORE_SOURCES, what
# the core adds to a firmware that has the runtime.

if(NOT SMLM_CORE_SQRT STREQUAL none OR NOT SMLM_PORT_SHARED_WORDS)
	message(FATAL_ERROR "The Cortex-M0+ has no FPU and no exclusive "
	    "access: configure with a toolchain file that includes "
	    "ports/cortex-m0plus/options.cmake, which sets SMLM_CORE_SQRT to "
	    "none and SMLM_PORT_SHARED_WORDS")
endif()

set(SMLM_CORE_MCPU cortex-m0plus)
set(SMLM_CORE_SOURCES ${CMAKE_CURRENT_LIST_DIR}/shared_words.c)

# The shared words' assertion bites on this core: ring.c compiled without
# the statement that the port supplies the access functions is refused.
set(freestanding_flags ${SMLM_FREESTANDING})
list(REMOVE_ITEM freestanding_flags -DSMLM_PORT_SHARED_WORDS)
list(JOIN freestanding_flags "|" freestanding_flags)
list(JOIN SMLM_DEVICE_FLAGS "|" device_flags)
add_test(NAME shared_words_need_port COMMAND ${CMAKE_COMMAND}
    "-DCOMMAND=${CMAKE_C_COMPILER}|--target=${CMAKE_C_COMPILER_TARGET}|${device_flags}|${SMLM_C_STANDARD}|-fsyntax-only|${freestanding_flags}|-I${PROJECT_SOURCE_DIR}/include|-I${PROJECT_SOURCE_DIR}/src|-I${smlm_tables_dir}"
    -DSOURCE=${PROJECT_SOURCE_DIR}/src/ring.c
    "-DEXPECT=lock-free, or the port's access functions"
    -P ${PROJECT_SOURCE_DIR}/test/expect_compile_error.cmake)

# The floating-point helpers this build links, each with the evidence of its
# qualification (float_helpers.txt), which the link check admits and no
# other.
set(SMLM_FLOAT_HELPERS ${CMAKE_CURRENT_LIST_DIR}/float_helpers.txt)
set(SMLM_SANITIZE OFF)
include(${PROJECT_SOURCE_DIR}/test/link_check.cmake)

# The qualification of those helpers, by the firmware the M-profile ports
# share, on QEMU's microbit machine, a Cortex-M0 of the same Armv6-M
# instruction set.
include(${PROJECT_SOURCE_DIR}/ports/arm-m/qualify_float_helpers.cmake)
smlm_qualify_float_helpers(MACHINE microbit
    MEMORY ${CMAKE_CURRENT_LIST_DIR}/microbit.ld
    MULTILIB armv6m_soft_nofp_size)
