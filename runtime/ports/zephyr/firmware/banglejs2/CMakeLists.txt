# SPDX-License-Identifier: BSD-2-Clause
#
# A trial firmware of the Bangle.js 2 under Zephyr, without the engine: it shows that
# Zephyr starts behind the maker's loader, and with feeds that a held button stops them.
cmake_minimum_required(VERSION 3.28)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(smlmicro_banglejs2)

target_sources(app PRIVATE main.c)
