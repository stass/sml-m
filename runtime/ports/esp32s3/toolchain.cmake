# SPDX-License-Identifier: BSD-2-Clause
#
# The CMake toolchain file of the build for the ESP32-S3's core, an Xtensa LX7
# whose FPU has single precision only: the runtime archive, compiled by the
# clang in CC, which is Espressif's, the one that has this core.
#
# -mcpu=esp32s3 calls by register windows, as Zephyr and the routines of the
# chip's ROM do.  The sum, difference, product and comparison of f32 values and
# their conversions from and to a 32-bit integer are instructions of the FPU.
# The division of an f32, and every operation on a real or conversion to or from
# one, is a call into the helpers that the firmware's link gives (__divsf3,
# __adddf3), whose operands lie in integer registers.
#
# Two facts of the core reach the portable runtime as build options:
# SMLM_CORE_SQRT none, since the FPU leaves a root to a library, so the runtime
# computes square roots itself, and SMLM_NO_BORROW_FLAG, since a subtraction
# sets no flag.  The core has a compare-and-swap, so the shared words are
# lock-free atomics.
#
# The compiler builds no tail calls for the core.  Computed goto is the default
# as on the RP2040, whose code too lies in flash behind a small cache, and its
# loop is made to run from RAM (SMLM_LOOP_IN_RAM), where no miss of the cache
# reaches it; no board with this chip has been measured.  The runtime has no profile here: the
# profiles are made by a later clang than Espressif's, which does not read them.

set(SMLM_DISPATCH_DEFAULT goto)
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR xtensa)
set(CMAKE_C_COMPILER_TARGET xtensa-esp-unknown-elf)
set(CMAKE_ASM_COMPILER_TARGET xtensa-esp-unknown-elf)
set(SMLM_DEVICE_FLAGS -mcpu=esp32s3)
# Each function's frame size in .stack_sizes, which a stack bound reads.  A
# backtrace follows the windows, so a frame pointer, which this clang keeps
# unasked, serves nobody and takes a register and an instruction of each function.
string(JOIN " " CMAKE_C_FLAGS_INIT ${SMLM_DEVICE_FLAGS} -fstack-size-section
    -fomit-frame-pointer)
set(CMAKE_ASM_FLAGS_INIT "${CMAKE_C_FLAGS_INIT}")
# A device has no program loader for CMake's probes to link against.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(SMLM_CORE_SQRT none CACHE STRING "")
set(SMLM_NO_BORROW_FLAG ON CACHE BOOL "")
set(SMLM_LOOP_IN_RAM ON CACHE BOOL "")
