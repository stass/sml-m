# SPDX-License-Identifier: BSD-2-Clause
#
# The CMake toolchain file of a build for the RP2040: the chip, by which the port's
# build finds the chip's directory, and its core, a Cortex-M0+.
#
# Computed goto is the chip's default dispatch strategy, the fewest cycles on
# every program measured on it
# (records:measurements/2026-12-23-goto-defaults-and-stop-bounds.md@62e9597).

set(SMLM_CHIP rp2040)
set(SMLM_DISPATCH_DEFAULT goto)
# The runtime is laid out by a profile (cmake/profile.cmake): the fewest cycles on
# every tuning program, with all the running code in SRAM as before.
set(SMLM_PROFILED goto)
include(${CMAKE_CURRENT_LIST_DIR}/../../cortex-m0plus/options.cmake)
# A section for each function and constant, which the link drops or places alone.
string(APPEND CMAKE_C_FLAGS_INIT " -ffunction-sections -fdata-sections")
