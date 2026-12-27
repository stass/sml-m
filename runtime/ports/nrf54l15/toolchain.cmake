# SPDX-License-Identifier: BSD-2-Clause
#
# The CMake toolchain file of the nRF54L15's build, whose core is a Cortex-M33
# with an FPU of single precision.
#
# Computed goto is the board's default dispatch strategy, the fewest cycles by
# geometric mean over the programs measured on it, each strategy laid out by
# its own profile
# (records:measurements/2026-12-23-byte-form-against-the-baseline.md@d40a292).

set(SMLM_DISPATCH_DEFAULT goto)
# The core fetches its code through a small cache, so the runtime is laid out
# by a profile (cmake/profile.cmake).
set(SMLM_PROFILED goto)
include(${CMAKE_CURRENT_LIST_DIR}/../cortex-m33/options.cmake)
# RAM is fetched without the cache, so the interpreter's loop runs there.
set(SMLM_LOOP_IN_RAM ON CACHE BOOL "")
