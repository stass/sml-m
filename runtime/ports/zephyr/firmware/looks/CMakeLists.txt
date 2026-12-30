# SPDX-License-Identifier: BSD-2-Clause
#
# What looks at twelve pads cost on a board with a Nordic chip, beside the radio.  The
# measurement is in the archive that SMLMICRO_ARCHIVES names first; here is the board's
# part, over the counters and the radio of the pulses' test.
cmake_minimum_required(VERSION 3.28)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(smlmicro_looks)

target_include_directories(app PRIVATE ../.. ../../../pins)
target_sources(app PRIVATE looks_board.c ../pulse/pulse_pad.c ../pulse/pulse_radio.c)
