# SPDX-License-Identifier: BSD-2-Clause
#
# The ready-made firmware of a board with a USB console of its own: the engine
# and the firmware's loop are in the archive that SMLMICRO_ARCHIVES names first.
cmake_minimum_required(VERSION 3.28)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(smlmicro_ready)

# The loop's archive has the entry; Zephyr wants a source of the application's.
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/none.c "")
target_sources(app PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/none.c)
# The records that the bound of the engine thread's stack reads; what is loaded
# is the same without them.
zephyr_ld_options(-Wl,--emit-relocs)
