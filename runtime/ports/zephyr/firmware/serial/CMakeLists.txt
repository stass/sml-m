# SPDX-License-Identifier: BSD-2-Clause
#
# The serial line's test on a board of the nRF52 family.  What it runs is in the archive
# that SMLMICRO_ARCHIVES names first (test_line_board.c); here is what that needs of the
# chip.
cmake_minimum_required(VERSION 3.28)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(smlmicro_serial)

target_include_directories(app PRIVATE ../..)
target_sources(app PRIVATE line_pad.c ../test_beacon.c)
if(CONFIG_BOARD_NRF52840DONGLE)
	target_sources(app PRIVATE ../to_loader.c)
	target_include_directories(app PRIVATE ../../nrf52840dongle ../../glue/boards)
endif()
