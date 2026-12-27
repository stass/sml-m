# SPDX-License-Identifier: BSD-2-Clause
#
# The build of the Hazard3 for a port whose toolchain file includes the core's
# options.cmake: every dispatch strategy built, with the link check on the runtime
# archive of each, which admits the core's floating-point helpers.  It gives the
# port the library smlm_hazard3_builtins, the helper routines that the archive leaves
# to a firmware's link; SMLM_CORE_SOURCES, the memory functions by aligned words; and
# for a port on the chip itself how the core enters a firmware (trap.S), with what a
# link and a stack bound are told of it.  The firmware that qualifies
# the helpers is the emulated machine's (ports/riscv32), so a port relies on that
# build having passed with the same compiler and build type.

if(NOT SMLM_CORE_SQRT STREQUAL none OR NOT SMLM_NO_BORROW_FLAG
    OR SMLM_PORT_SHARED_WORDS)
	message(FATAL_ERROR "The Hazard3 has no square root instruction and no "
	    "borrow flag, and has atomic instructions: configure with a "
	    "toolchain file that includes ports/hazard3/options.cmake, which "
	    "sets SMLM_CORE_SQRT to none and SMLM_NO_BORROW_FLAG, and not "
	    "SMLM_PORT_SHARED_WORDS")
endif()

set(SMLM_CORE_SOURCES ${CMAKE_CURRENT_LIST_DIR}/memory.c)
set(SMLM_CORE_ENTRY ${CMAKE_CURRENT_LIST_DIR}/trap.S)
set(SMLM_CORE_RESET smlm_hazard3_reset)
set(SMLM_CORE_TRAPS smlm_hazard3_traps)
set(SMLM_CORE_INTERRUPT smlm_hazard3_interrupt)

# The core by its name in LLVM, which the stack bound's disassembly is given.
set(SMLM_CORE_MCPU rp2350-hazard3)

# The core builds every strategy; one the compiler stops building for it
# is a failure here, not a strategy quietly left out.
if(NOT smlm_dispatch_offered STREQUAL SMLM_DISPATCH_STRATEGIES)
	message(FATAL_ERROR "${CMAKE_C_COMPILER} builds only "
	    "${smlm_dispatch_offered} of the dispatch strategies "
	    "${SMLM_DISPATCH_STRATEGIES} for the Hazard3")
endif()

# The floating-point helpers this build links, each with the evidence of its
# qualification (float_helpers.txt), which the link check admits and no
# other.
set(SMLM_FLOAT_HELPERS ${CMAKE_CURRENT_LIST_DIR}/float_helpers.txt)
set(SMLM_SANITIZE OFF)
include(${PROJECT_SOURCE_DIR}/test/link_check.cmake)

# The helper routines, from the source of compiler-rt's builtins, whose code for
# this core is the portable C.
set(SMLM_BUILTINS "" CACHE PATH
    "The builtins of LLVM's source: compiler-rt/lib/builtins")
if(NOT EXISTS "${SMLM_BUILTINS}/adddf3.c")
	message(FATAL_ERROR "A firmware links the helper routines that this build "
	    "compiles from LLVM's source: set SMLM_BUILTINS to its "
	    "compiler-rt/lib/builtins (make fetch-riscv32 fetches it)")
endif()
add_library(smlm_hazard3_builtins STATIC)
foreach(source IN ITEMS adddf3 addsf3 comparedf2 comparesf2 divdf3 divdi3 divsf3
    extendsfdf2 fixdfsi fixsfsi floatsidf floatsisf fp_mode moddi3 muldf3 mulsf3
    subdf3 subsf3 truncdfsf2 udivdi3 udivmoddi4 umoddi3)
	target_sources(smlm_hazard3_builtins PRIVATE ${SMLM_BUILTINS}/${source}.c)
endforeach()
# Outside code: neither the runtime's warnings nor its language.
set_property(TARGET smlm_hazard3_builtins PROPERTY COMPILE_OPTIONS
    -ffreestanding -ffunction-sections -w)
# A firmware with no runtime calls the memory functions too.
add_library(smlm_hazard3_memory STATIC ${SMLM_CORE_SOURCES})
target_compile_options(smlm_hazard3_memory PRIVATE ${SMLM_FREESTANDING})
