# SPDX-License-Identifier: BSD-2-Clause
#
# The CMake toolchain file of the build for a 32-bit RISC-V core with no FPU:
# the runtime archive and firmware for an emulator, compiled by the clang in CC
# (20 or later, as every runtime build).
#
# -march is the instruction set of a Hazard3 as the RP2350 has it: the base with
# multiplication, atomics and compressed instructions, and the extensions for
# addresses, bits, and code size.  -mabi=ilp32 passes an f32 and a real in integer
# registers.  Every operation on either, and the division of 64-bit integers, is
# a call into compiler-rt's builtins, which the port's build compiles, since no
# toolchain here has them built for the core.
#
# Two facts of the core reach the portable runtime as build options:
# SMLM_CORE_SQRT none, so the runtime computes square roots itself, and
# SMLM_NO_BORROW_FLAG, since a subtraction sets no flag.  The core has atomic
# instructions, so the shared words are lock-free atomics.  It faults on a load or
# a store that is not aligned, which is what clang assumes of the target unasked.
#
# Computed goto is the default as on the other cores that fetch code through a
# small cache; no board with this core has been measured.

set(SMLM_DISPATCH_DEFAULT goto)
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR riscv32)
set(CMAKE_C_COMPILER_TARGET riscv32-unknown-elf)
set(CMAKE_ASM_COMPILER_TARGET riscv32-unknown-elf)
set(SMLM_DEVICE_FLAGS
    -march=rv32ima_zicsr_zifencei_zba_zbb_zbs_zbkb_zca_zcb_zcmp -mabi=ilp32)
# Each function's frame size in .stack_sizes, which a stack bound reads.
string(JOIN " " CMAKE_C_FLAGS_INIT ${SMLM_DEVICE_FLAGS} -fstack-size-section)
set(CMAKE_ASM_FLAGS_INIT "${CMAKE_C_FLAGS_INIT}")
# A device has no program loader for CMake's probes to link against.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(SMLM_CORE_SQRT none CACHE STRING "")
set(SMLM_NO_BORROW_FLAG ON CACHE BOOL "")
