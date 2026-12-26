# SPDX-License-Identifier: BSD-2-Clause
#
# The test firmware's part of an Xtensa core.

target_sources(app PRIVATE xtensa/core.c xtensa/registers.c)
# The layout of the registers that an interrupt saves.
target_include_directories(app PRIVATE ${ZEPHYR_BASE}/arch/xtensa/include)
# The kernel's own function for the interrupts of the clock's level, which is
# given what it interrupted.
zephyr_ld_options(-Wl,--wrap=xtensa_excint1_c)
# The library's multiplication of two reals.
set(replaced_helper __muldf3)
