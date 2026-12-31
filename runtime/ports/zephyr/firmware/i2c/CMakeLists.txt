# SPDX-License-Identifier: BSD-2-Clause
#
# The test of the micro:bit V2's sensors' bus, which is in the archive that
# SMLMICRO_ARCHIVES names first (test_i2c_board.c).
cmake_minimum_required(VERSION 3.28)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(smlmicro_i2c)

target_include_directories(app PRIVATE ../..)
target_sources(app PRIVATE ../test_beacon.c)
