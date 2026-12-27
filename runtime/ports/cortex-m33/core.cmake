# SPDX-License-Identifier: BSD-2-Clause
#
# The build of the Cortex-M33 for a port whose toolchain file includes the core's
# options.cmake: every dispatch strategy built, with the link check on the runtime
# archive of each, which admits the core's floating-point helpers, and the check of
# the steps' code; and the firmware that qualifies those helpers, on QEMU.  It gives
# the port SMLM_CORE_MCPU, the core's name to the stack bound, and SMLM_CORE_SOURCES,
# the memory functions by words, which a firmware that has the runtime takes in place
# of the C library's.

if(NOT SMLM_CORE_SQRT STREQUAL single OR SMLM_PORT_SHARED_WORDS)
	message(FATAL_ERROR "The Cortex-M33 has an FPU of single precision and "
	    "exclusive access: configure with a toolchain file that includes "
	    "ports/cortex-m33/options.cmake, which sets SMLM_CORE_SQRT to single "
	    "and not SMLM_PORT_SHARED_WORDS")
endif()

set(SMLM_CORE_MCPU cortex-m33)
set(SMLM_CORE_SOURCES ${PROJECT_SOURCE_DIR}/ports/arm-m/memory.c)

# The core builds every strategy; one the compiler stops building for it
# is a failure here, not a strategy quietly left out.
if(NOT smlm_dispatch_offered STREQUAL SMLM_DISPATCH_STRATEGIES)
	message(FATAL_ERROR "${CMAKE_C_COMPILER} builds only "
	    "${smlm_dispatch_offered} of the dispatch strategies "
	    "${SMLM_DISPATCH_STRATEGIES} for the Cortex-M33")
endif()

# The floating-point helpers this build links, each with the evidence of its
# qualification (float_helpers.txt), which the link check admits and no
# other.
set(SMLM_FLOAT_HELPERS ${CMAKE_CURRENT_LIST_DIR}/float_helpers.txt)
set(SMLM_SANITIZE OFF)
include(${PROJECT_SOURCE_DIR}/test/link_check.cmake)
set(SMLM_STRAIGHT_DISPATCH 1)
set(SMLM_STEP_SIZES_goto LI=9 MOV=10 ADD=12 SUB=12 AND=12 SHR=11 ADDOI=13
    JNZ=10 JMP=7 JEQ=14 JLT=14 JEQI=13 JLTI=13 LDF=35)
include(${PROJECT_SOURCE_DIR}/ports/arm-m/step_code.cmake)

# The qualification of those helpers, by the firmware the M-profile ports
# share, on QEMU's mps2-an505 machine, a Cortex-M33 with an FPU of single
# precision.
include(${PROJECT_SOURCE_DIR}/ports/arm-m/qualify_float_helpers.cmake)
smlm_qualify_float_helpers(MACHINE mps2-an505
    MEMORY ${CMAKE_CURRENT_LIST_DIR}/an505.ld
    MULTILIB armv8m.main_hard_fp_unaligned_size)
