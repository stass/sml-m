# SPDX-License-Identifier: BSD-2-Clause
#
# The CMake toolchain file of the build for QEMU's 32-bit RISC-V machine, whose core
# is a Hazard3 by its instruction set.
#
# Computed goto is the default as on the other cores that fetch code through a
# small cache; no board with this core has been measured.

set(SMLM_DISPATCH_DEFAULT goto)
include(${CMAKE_CURRENT_LIST_DIR}/../hazard3/options.cmake)
