# SPDX-License-Identifier: BSD-2-Clause
#
# A stranger's advertisements without a pause, from the nRF52840 Dongle: for the
# measurement of what listening costs a board (test_messages.c).  It has the radio for
# itself, without Zephyr's Bluetooth and without anything of the runtime.
cmake_minimum_required(VERSION 3.28)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(smlmicro_flood)

target_include_directories(app PRIVATE ../.. ../../nrf52840dongle ../../glue/boards)
target_sources(app PRIVATE flood.c ../to_loader.c)
