# SPDX-License-Identifier: BSD-2-Clause
#
# The CMake toolchain file of a build for the RP2350 on its RISC-V cores: the chip, by
# which the port's build finds the chip's directory, and the core, a Hazard3.
#
# Computed goto is the default dispatch strategy as on the chip's Arm cores: no board
# has been measured with these.

set(SMLM_CHIP rp2350)
set(SMLM_DISPATCH_DEFAULT goto)
include(${CMAKE_CURRENT_LIST_DIR}/../../hazard3/options.cmake)
# A section for each function and constant, which the link drops or places alone.
string(APPEND CMAKE_C_FLAGS_INIT " -ffunction-sections -fdata-sections")
