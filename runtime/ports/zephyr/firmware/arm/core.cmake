# SPDX-License-Identifier: BSD-2-Clause
#
# The test firmware's part of an Arm Cortex-M core.

target_sources(app PRIVATE arm/core.c arm/registers.c)
# The library's multiplication of two reals.
set(replaced_helper __aeabi_dmul)
