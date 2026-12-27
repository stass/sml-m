# SPDX-License-Identifier: BSD-2-Clause
#
# The compiler's options and the facts of the Cortex-M33 with its FPU, an Armv8-M
# Mainline core whose FPv5 FPU has single precision only, for the toolchain file of
# each port or chip with this core, which includes it.  The compiler is the clang
# in CC (20 or later, as every runtime build).
#
# -mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=hard: the f32 steps, square
# root included, are FPU instructions, and floats pass in FPU registers;
# the real steps are calls into the compiler's helpers (__aeabi_d*), which
# take their operands in integer registers whatever the float ABI.  The
# run-time library linked beside it is Arm Toolchain for Embedded's
# multilib armv8m.main_hard_fp_unaligned_size.
#
# One fact of the core reaches the portable runtime as a build option:
# SMLM_CORE_SQRT single, so the runtime computes a real's square root itself.
# The core has exclusive access, so the shared words are lock-free atomics.

set(SMLM_CORE cortex-m33)
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_C_COMPILER_TARGET thumbv8m.main-none-eabihf)
set(CMAKE_ASM_COMPILER_TARGET thumbv8m.main-none-eabihf)
set(SMLM_DEVICE_FLAGS -mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=hard
    -mthumb)
# Each function's frame size in .stack_sizes, which the stack bound reads.
string(JOIN " " CMAKE_C_FLAGS_INIT ${SMLM_DEVICE_FLAGS} -fstack-size-section)
set(CMAKE_ASM_FLAGS_INIT "${CMAKE_C_FLAGS_INIT}")
# A device has no program loader for CMake's probes to link against.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(SMLM_CORE_SQRT single CACHE STRING "")
