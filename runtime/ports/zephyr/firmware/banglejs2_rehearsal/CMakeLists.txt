# SPDX-License-Identifier: BSD-2-Clause
#
# A firmware that rehearses the way back of the Bangle.js 2 on an nRF52840 Dongle: one
# of the cases below, with the watch's own first code, feeder and start of the slow
# clock, and the glue's console and pins.
cmake_minimum_required(VERSION 3.28)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(smlmicro_banglejs2_rehearsal)

set(glue ${CMAKE_CURRENT_SOURCE_DIR}/../../glue)
target_sources(app PRIVATE main.c ${glue}/usb.c)
target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../..)
if(CONFIG_REHEARSAL_HANGS)
	target_sources(app PRIVATE hangs.c)
elseif(CONFIG_REHEARSAL_BUTTON)
	target_sources(app PRIVATE button.c ${glue}/pins.c)
elseif(CONFIG_REHEARSAL_FLASH)
	target_sources(app PRIVATE flash.c flash_writer.c)
else()
	target_sources(app PRIVATE clock.c)
endif()
