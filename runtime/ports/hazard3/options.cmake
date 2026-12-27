# SPDX-License-Identifier: BSD-2-Clause
#
# The compiler's options and the facts of a Hazard3 as the RP2350 has it, a 32-bit
# RISC-V core with no FPU, for the toolchain file of each port or chip with this
# core, which includes it.  The compiler is the clang in CC (20 or later, as every
# runtime build).
#
# -march is the core's instruction set, the string that the RP2350's datasheet
# gives in 3.8.1.2: the base with multiplication, atomics and compressed
# instructions, and the extensions for addresses, bits and code size.
# -mabi=ilp32 passes an f32 and a real in integer registers.  Every operation on
# either, and the division of 64-bit integers, is a call into compiler-rt's
# builtins, which core.cmake compiles, since no toolchain here has them built for
# the core.
#
# Two facts of the core reach the portable runtime as build options:
# SMLM_CORE_SQRT none, so the runtime computes square roots itself, and
# SMLM_NO_BORROW_FLAG, since a subtraction sets no flag.  The core has atomic
# instructions, so the shared words are lock-free atomics.  It faults on a load or
# a store that is not aligned, which is what clang assumes of the target unasked.

set(SMLM_CORE hazard3)
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR riscv32)
set(CMAKE_C_COMPILER_TARGET riscv32-unknown-elf)
set(CMAKE_ASM_COMPILER_TARGET riscv32-unknown-elf)
# The extensions beside multiplication and atomics, of which an emulator's core is
# made too.
set(SMLM_CORE_EXTENSIONS zicsr zifencei zba zbb zbs zbkb zca zcb zcmp)
string(JOIN _ SMLM_DEVICE_FLAGS -march=rv32ima ${SMLM_CORE_EXTENSIONS})
list(APPEND SMLM_DEVICE_FLAGS -mabi=ilp32)
# Each function's frame size in .stack_sizes, which a stack bound reads.
string(JOIN " " CMAKE_C_FLAGS_INIT ${SMLM_DEVICE_FLAGS} -fstack-size-section)
set(CMAKE_ASM_FLAGS_INIT "${CMAKE_C_FLAGS_INIT}")
# A device has no program loader for CMake's probes to link against.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(SMLM_CORE_SQRT none CACHE STRING "")
set(SMLM_NO_BORROW_FLAG ON CACHE BOOL "")
