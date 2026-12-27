# SPDX-License-Identifier: BSD-2-Clause
#
# The CMake toolchain file of a build for the RP2350 on its Arm cores: the chip, by
# which the port's build finds the chip's directory, and the core, a Cortex-M33.
#
# Computed goto is the chip's default dispatch strategy: the fewest cycles in the
# probe's programs on a Pico 2, and the other board's with this core.

set(SMLM_CHIP rp2350)
set(SMLM_DISPATCH_DEFAULT goto)
# The runtime is laid out by a profile (cmake/profile.cmake).
set(SMLM_PROFILED goto)
include(${CMAKE_CURRENT_LIST_DIR}/../../cortex-m33/options.cmake)
# A section for each function and constant, which the link drops or places alone.
string(APPEND CMAKE_C_FLAGS_INIT " -ffunction-sections -fdata-sections")
