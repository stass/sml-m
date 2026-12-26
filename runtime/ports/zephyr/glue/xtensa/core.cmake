# SPDX-License-Identifier: BSD-2-Clause
#
# The glue of an Xtensa core without a unit of memory protection, as the
# ESP32-S3's.  Nothing here ends a thread that overruns its stack, and nothing
# keeps a store of native code out of the loop in RAM.

set(smlm_core_sources ${smlm_core}/core.c)
# The layout of the registers that an interrupt saves.
set(smlm_core_includes ${ZEPHYR_BASE}/arch/xtensa/include)
# A stack is filled before its thread starts, so that how deep it went can be read.
set(smlm_core_needs INIT_STACKS)
set(smlm_core_needs_one_of)
set(smlm_core_excludes)
