# SPDX-License-Identifier: BSD-2-Clause
#
# The test of timed pulses on a board with a Nordic chip.  What it runs is in the archive
# that SMLMICRO_ARCHIVES names first (test_pulse_board.c); here are the chip's blocks and
# the radio under it.
cmake_minimum_required(VERSION 3.28)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(smlmicro_pulse)

target_include_directories(app PRIVATE ../..)
target_sources(app PRIVATE pulse_pad.c pulse_radio.c)
