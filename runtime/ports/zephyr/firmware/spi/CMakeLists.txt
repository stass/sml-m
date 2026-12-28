# SPDX-License-Identifier: BSD-2-Clause
#
# The SPI bus's test on a board of Nordic's.  What it runs is in the archive that
# SMLMICRO_ARCHIVES names first (test_spi_board.c); here is what that needs of the chip.
cmake_minimum_required(VERSION 3.28)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(smlmicro_spi)

target_include_directories(app PRIVATE ../..)
target_sources(app PRIVATE spi_pad.c ../test_beacon.c)
