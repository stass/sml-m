# SPDX-License-Identifier: BSD-2-Clause
#
# The test of messages between two boards with a Nordic chip.  What it runs is in the
# archive that SMLMICRO_ARCHIVES names first (test_messages.c); here is the board's part.
cmake_minimum_required(VERSION 3.28)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(smlmicro_messages)

target_include_directories(app PRIVATE ../..)
target_sources(app PRIVATE message_pad.c turnaround.c)
set(controller ${ZEPHYR_BASE}/subsys/bluetooth/controller)
target_include_directories(app PRIVATE ${controller} ${controller}/ll_sw
    ${controller}/ll_sw/nordic)
zephyr_ld_options(-Wl,--wrap=radio_is_ready)
if(CONFIG_BOARD_NRF52840DONGLE)
	target_sources(app PRIVATE ../to_loader.c)
	target_include_directories(app PRIVATE ../../nrf52840dongle ../../glue/boards)
endif()
