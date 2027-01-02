# SPDX-License-Identifier: BSD-2-Clause
#
# The build of the port for the chips of the RP2040's family: the runtime archive
# as the chip's toolchain file builds it for its core, with the core's checks of
# it (its core.cmake); what the chip's boot ROM asks for at a firmware's start
# (the chip's chip.cmake); and the firmwares of the chip's boards, each checked by
# its stack bound and its link check.  Configured by the top-level Makefile's
# check-rp2040 and check-rp2350 with the chip's toolchain.cmake, SMLM_PORT=rp2
# and the pico-sdk that make fetch verified.

# The chip and its core, each a directory with a build file of its own, are
# what the toolchain file of the chip names.
if(NOT SMLM_CHIP OR NOT SMLM_CORE)
	message(FATAL_ERROR "The port builds for a chip and its core: configure "
	    "with the chip's toolchain file, as ports/rp2/rp2040/toolchain.cmake")
endif()
include(${PROJECT_SOURCE_DIR}/ports/${SMLM_CORE}/core.cmake)
set(smlm_core_dir ${PROJECT_SOURCE_DIR}/ports/${SMLM_CORE})
set(smlm_chip_dir ${CMAKE_CURRENT_SOURCE_DIR}/${SMLM_CHIP})

# pico-sdk, unpacked by make fetch after its hash matched the pin.  Only
# named files of it are compiled; none of its CMake runs.
set(SMLM_PICO_SDK "" CACHE PATH "pico-sdk as make fetch unpacked it")
set(smlm_chip_sdk ${SMLM_PICO_SDK}/src/${SMLM_CHIP})
if(NOT IS_DIRECTORY "${smlm_chip_sdk}")
	message(FATAL_ERROR "The port's build compiles parts of pico-sdk: "
	    "set SMLM_PICO_SDK to the directory make fetch unpacked it into; "
	    "\"${smlm_chip_sdk}\" does not exist")
endif()

# TinyUSB, the console's USB device stack, in the same way.
set(SMLM_TINYUSB "" CACHE PATH "TinyUSB as make fetch unpacked it")
if(NOT IS_DIRECTORY "${SMLM_TINYUSB}/src/device")
	message(FATAL_ERROR "The port's build needs TinyUSB: set "
	    "SMLM_TINYUSB to the directory make fetch unpacked it into; "
	    "\"${SMLM_TINYUSB}/src/device\" does not exist")
endif()

# pico-sdk's headers include two files its CMake would generate: the
# configuration header, which the chip's directory supplies, and the version
# header, made here from the SDK's own template with the version the
# fetched tree states, read as data from its pico_sdk_version.cmake.
file(READ ${SMLM_PICO_SDK}/pico_sdk_version.cmake version_text)
foreach(part MAJOR MINOR REVISION)
	if(NOT version_text MATCHES "set\\(PICO_SDK_VERSION_${part} ([0-9]+)\\)")
		message(FATAL_ERROR "${SMLM_PICO_SDK}/pico_sdk_version.cmake "
		    "states no PICO_SDK_VERSION_${part}")
	endif()
	set(PICO_SDK_VERSION_${part} ${CMAKE_MATCH_1})
endforeach()
set(PICO_SDK_VERSION_STRING
    "${PICO_SDK_VERSION_MAJOR}.${PICO_SDK_VERSION_MINOR}.${PICO_SDK_VERSION_REVISION}")
configure_file(
    ${SMLM_PICO_SDK}/src/common/pico_base_headers/include/pico/version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/sdk/pico/version.h)
set(smlm_pico_sdk_includes
    ${CMAKE_CURRENT_SOURCE_DIR}/sdk
    ${smlm_chip_dir}/sdk
    ${CMAKE_CURRENT_BINARY_DIR}/sdk
    ${SMLM_PICO_SDK}/src/boards/include
    ${SMLM_PICO_SDK}/src/common/pico_base_headers/include
    ${smlm_chip_sdk}/hardware_regs/include
    ${smlm_chip_sdk}/pico_platform/include
    ${SMLM_PICO_SDK}/src/rp2_common/pico_platform_common/include
    ${SMLM_PICO_SDK}/src/rp2_common/pico_platform_compiler/include
    ${SMLM_PICO_SDK}/src/rp2_common/pico_platform_panic/include
    ${SMLM_PICO_SDK}/src/rp2_common/pico_platform_sections/include)

enable_language(ASM)
get_filename_component(smlm_compiler_dir ${CMAKE_C_COMPILER} DIRECTORY)
find_program(SMLM_LLD NAMES ld.lld HINTS ${smlm_compiler_dir} REQUIRED)
find_program(SMLM_OBJCOPY NAMES llvm-objcopy HINTS ${smlm_compiler_dir}
    REQUIRED)
include(${smlm_chip_dir}/chip.cmake)

# The code that a running program reaches lies in SRAM, which a program's memory
# then lacks, so all of the runtime but the interpreter's loop is compiled for
# size, here and as the IR that the stack bound reads.
get_target_property(smlm_rp2_small smlmicro SOURCES)
list(FILTER smlm_rp2_small EXCLUDE REGEX "/interp\\.c$")
list(APPEND smlm_rp2_small ${SMLM_STORE_SOURCES})
foreach(directory IN ITEMS ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
	set_property(SOURCE ${smlm_rp2_small} DIRECTORY ${directory}
	    APPEND PROPERTY COMPILE_OPTIONS -Os)
endforeach()

# The firmware: startup (startup.c, the chip's part and map) and pico-sdk's PLL and clock
# drivers, compiled from the fetched tree with the port's configuration
# header.  The include path holds the SDK's register, structure and driver
# headers the port uses and no flash or boot ROM header, so no firmware
# source can name a flash routine; firmware_check.rb refuses one in the link
# too.
find_program(SMLM_LLVM_OBJDUMP NAMES llvm-objdump HINTS ${smlm_compiler_dir}
    REQUIRED)
find_program(SMLM_LLVM_NM NAMES llvm-nm HINTS ${smlm_compiler_dir} REQUIRED)
set(smlm_rp2_sdk_drivers base clocks gpio irq pll resets sync
    sync_spin_lock xosc)
if(SMLM_CORE STREQUAL "hazard3")
	list(APPEND smlm_rp2_sdk_drivers hazard3 riscv)
	# The SDK's headers of this core use a word that is no keyword of the C standard.
	list(APPEND SMLM_FREESTANDING -fasm)
endif()
# pico-sdk's base headers include two headers of a C library, assert.h and
# sys/cdefs.h; they come from SMLM_C_HEADERS, by default the C library of the
# run-time library, whose memory functions the firmware links.  With NDEBUG and the
# SDK's parameter assertions off, nothing else of it is called.  A core with helper
# routines and memory functions of its own takes the headers alone.
if(NOT SMLM_C_HEADERS)
	set(SMLM_C_HEADERS ${SMLM_ARM_RUNTIMES}/include
	    ${SMLM_ARM_RUNTIMES}/../include)
endif()
if(SMLM_CORE STREQUAL "hazard3")
	set(smlm_rp2_libraries smlm_hazard3_memory smlm_hazard3_builtins)
	set(smlm_rp2_helpers $<TARGET_FILE:smlm_hazard3_builtins>)
	set_source_files_properties(${SMLM_CORE_ENTRY} PROPERTIES
	    COMPILE_DEFINITIONS "SMLM_PORT_STACK_TOP=smlm_rp2_stack_top;SMLM_PORT_RESET=smlm_rp2_reset;SMLM_PORT_FAULT=smlm_rp2_force_reset;SMLM_PORT_HANDLERS=smlm_rp2_vectors")
else()
	set(smlm_rp2_helpers ${SMLM_ARM_RUNTIMES}/lib/libclang_rt.builtins.a)
	set(smlm_rp2_libraries ${SMLM_ARM_RUNTIMES}/lib/libc.a
	    ${smlm_rp2_helpers})
endif()
set(smlm_rp2_includes ${smlm_pico_sdk_includes}
    ${smlm_chip_sdk}/hardware_structs/include
    ${SMLM_PICO_SDK}/src/common/pico_util/include
    ${SMLM_CHIP_SDK_INCLUDES}
    ${SMLM_C_HEADERS})
foreach(driver IN LISTS smlm_rp2_sdk_drivers)
	list(APPEND smlm_rp2_includes
	    ${SMLM_PICO_SDK}/src/rp2_common/hardware_${driver}/include)
endforeach()
set(smlm_rp2_sdk_sources
    ${SMLM_PICO_SDK}/src/rp2_common/hardware_clocks/clocks.c
    ${SMLM_PICO_SDK}/src/rp2_common/hardware_pll/pll.c)
# The SDK's own code is compiled as its authors wrote it, without the
# project's warnings.
set_source_files_properties(${smlm_rp2_sdk_sources} PROPERTIES
    COMPILE_OPTIONS "-w")

# One port library per startup: the plain one, and one for each seed that the chip
# names in SMLM_CHIP_START_SEEDS, by its definition.  Every other library of the port
# stands on one, and so does each firmware, so the C library and the helpers come behind
# them all in a link by coming with it: a memory function of the core's own, in the engine's
# library, is found before the C library's, whichever start the engine stands on.
function(smlm_rp2_start variant)
	add_library(smlm_rp2_${variant} STATIC startup.c priorities.c unit_turn.c held.c
	    ${SMLM_CORE_ENTRY} ${smlm_rp2_sdk_sources})
	target_compile_options(smlm_rp2_${variant} PRIVATE
	    ${SMLM_FREESTANDING})
	target_compile_definitions(smlm_rp2_${variant} PRIVATE ${ARGN})
	target_link_libraries(smlm_rp2_${variant} PUBLIC smlm_run_lines
	    ${smlm_rp2_libraries})
	target_include_directories(smlm_rp2_${variant} SYSTEM PUBLIC
	    ${smlm_rp2_includes})
	target_include_directories(smlm_rp2_${variant} PUBLIC
	    ${CMAKE_CURRENT_SOURCE_DIR} ${smlm_chip_dir} ${smlm_core_dir}
	    ${PROJECT_SOURCE_DIR}/ports/arm-m ${PROJECT_SOURCE_DIR}/include)
endfunction()
smlm_rp2_start(plain)
foreach(seed IN LISTS SMLM_CHIP_START_SEEDS)
	string(TOUPPER ${seed} definition)
	smlm_rp2_start(${seed} SMLM_RP2_SEED_${definition})
endforeach()

# No other source of the port has a way into a reset, so each has the pads at rest first.
add_test(NAME resets COMMAND ${SMLM_RUBY} ${CMAKE_CURRENT_SOURCE_DIR}/test_resets.rb)

# The USB console and the frame of a run on it, over TinyUSB: its device
# half, its console class and its RP2040 controller driver, compiled as its
# authors wrote them with the port's tusb_config.h.
set(smlm_rp2_tinyusb_sources
    ${SMLM_TINYUSB}/src/tusb.c
    ${SMLM_TINYUSB}/src/common/tusb_fifo.c
    ${SMLM_TINYUSB}/src/device/usbd.c
    ${SMLM_TINYUSB}/src/device/usbd_control.c
    ${SMLM_TINYUSB}/src/class/cdc/cdc_device.c
    ${SMLM_TINYUSB}/src/portable/raspberrypi/rp2040/dcd_rp2040.c
    ${SMLM_TINYUSB}/src/portable/raspberrypi/rp2040/rp2040_usb.c
    # The chip's revision, which the controller driver asks for.
    ${smlm_chip_sdk}/pico_platform/platform.c)
set_source_files_properties(${smlm_rp2_tinyusb_sources} PROPERTIES
    COMPILE_OPTIONS "-w;-Os")
add_library(smlm_rp2_console STATIC console.c run.c
    ${smlm_rp2_tinyusb_sources})
target_compile_options(smlm_rp2_console PRIVATE ${SMLM_FREESTANDING})
target_include_directories(smlm_rp2_console SYSTEM PRIVATE
    ${SMLM_TINYUSB}/src ${SMLM_TINYUSB}/src/portable/raspberrypi/rp2040
    ${SMLM_PICO_SDK}/src/common/pico_usb_reset_interface_headers/include
    ${SMLM_PICO_SDK}/src/rp2_common/hardware_timer/include)
target_link_libraries(smlm_rp2_console PUBLIC smlm_rp2_plain)
target_link_options(smlm_rp2_console INTERFACE
    -Wl,--wrap=dcd_event_handler)

smlm_need_kinds("the tables of the port's boards")

# The two buses, the recorder of timed pulses and the serial lines, whose code runs in
# the time of their exchanges and in no loop, with the alarm that they share.  They are
# compiled for the least size, but with no function of the compiler's own making, whose
# calls no line of the stack bound's targets could name.
set(smlm_rp2_waiting i2c.c recorder.c shared_alarm.c spi.c uart.c
    ${PROJECT_SOURCE_DIR}/ports/bus/bus.c
    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c
    ${PROJECT_SOURCE_DIR}/ports/bus/pulse_driver.c
    ${PROJECT_SOURCE_DIR}/ports/bus/spi_driver.c
    ${PROJECT_SOURCE_DIR}/ports/serial/serial.c)
set_source_files_properties(${smlm_rp2_waiting} PROPERTIES
    COMPILE_OPTIONS "-Oz;-mno-outline")
# So is, for size, what a frame of color LEDs, an input's level and the
# console take of the processor: some microseconds each, with no bound that a pulse rests
# on.
set_source_files_properties(console.c color_led.c input.c
    ${PROJECT_SOURCE_DIR}/ports/pins/color_led.c PROPERTIES COMPILE_OPTIONS -Os)

# The engine on the board: the runtime with the port's clock, alarm, idle
# and shared words, over the console.  The seeds: a passed time that is
# armed with no test of the clock after, a match taken for the time itself,
# whatever its lap, a sleep that nothing bounds before the next feed, and an
# engine that hangs in its clock.  The next two have a test device interrupt inside the stop's exchange,
# and the second of them has the exchange leave interrupts on.  The last two are of
# the color LED's generator: pulses too short, and a latch time cut.  The chip names
# the drivers and the board's table that the engine takes, and the seeds.
foreach(variant IN ITEMS engine ${SMLM_CHIP_ENGINE_SEEDS})
	add_library(smlm_rp2_${variant} STATIC clock.c idle.c
	    chance.c copy_row.c drivers.c
	    ${SMLM_CORE_SOURCES} pin.c input.c ${smlm_rp2_waiting}
	    ${SMLM_CHIP_DRIVERS}
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${SMLM_CHIP_SHARED_DRIVERS})
	target_include_directories(smlm_rp2_${variant} PUBLIC
	    ${PROJECT_SOURCE_DIR}/ports/arm-m ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/bus ${PROJECT_SOURCE_DIR}/ports/serial
	    ${PROJECT_SOURCE_DIR}/ports/store)
	# The drivers keep some bytes for each pin: the GPIOs and no more.
	target_compile_definitions(smlm_rp2_${variant} PUBLIC
	    SMLM_PINS=${SMLM_CHIP_PADS})
	target_compile_options(smlm_rp2_${variant} PRIVATE
	    ${SMLM_FREESTANDING})
	target_link_libraries(smlm_rp2_${variant} PUBLIC
	    smlm_rp2_console smlmicro smlm_kinds smlm_store)
	if(NOT variant STREQUAL "engine")
		string(TOUPPER ${variant} seed)
		target_compile_definitions(smlm_rp2_${variant} PRIVATE
		    SMLM_RP2_SEED_${seed})
	endif()
endforeach()

# A firmware: source over a port library, with what the chip asks for at its start,
# linked with nothing implicit (the builtins give the run-time ABI helpers,
# the C library the memory functions alone), and any further arguments its
# definitions.  Its build identifier is the first word of the SHA-256 of its
# name, as the other boards' firmware's, written beside the ELF as ELF.build
# for the runner.  Its stack is 4 KB unless its SMLM_STACK_BYTES property
# says otherwise, or its SMLM_STACK_FILE property names a file that holds the link's
# argument for it.  Its link leaves the engine's arena at least 128 KiB, or
# what its SMLM_ARENA_BYTES property says.  What runs once stays in flash, as the
# list names it that its SMLM_ONCE_LIST property says, the chip's SMLM_CHIP_ONCE_LIST
# by default, unless its SMLM_ALL_IN_RAM property is set; the board's table does in
# every link.  With its SMLM_IN_SRAM property set the whole image lies in SRAM,
# on a chip that has a map for it.  Its link
# check runs as a test, but for one that smlm_rp2_link_unchecked makes; its stack bound is
# smlm_rp2_bound's.  The check lets a firmware link the operations on flash (flash.h) only
# with its SMLM_WRITES_FLASH property set.
set(smlm_rp2_once ${CMAKE_CURRENT_BINARY_DIR}/once)
set(smlm_rp2_once_none ${CMAKE_CURRENT_BINARY_DIR}/once_none)
foreach(part IN ITEMS once_code once_constants driver_code driver_kinds)
	file(CONFIGURE OUTPUT ${smlm_rp2_once_none}/${part}.ld CONTENT "")
endforeach()
function(smlm_rp2_link_unchecked name source port deadline_us)
	string(SHA256 build ${name})
	string(SUBSTRING ${build} 0 8 build)
	set(once ${smlm_rp2_once}/$<TARGET_PROPERTY:${name},SMLM_ONCE_LIST>)
	set(stack_file $<TARGET_PROPERTY:${name},SMLM_STACK_FILE>)
	set(stack_bytes $<TARGET_PROPERTY:${name},SMLM_STACK_BYTES>)
	set(stack_bytes $<IF:$<BOOL:${stack_bytes}>,${stack_bytes},4096>)
	add_executable(${name} ${source})
	smlm_chip_image(${name})
	target_compile_options(${name} PRIVATE ${SMLM_FREESTANDING})
	target_compile_definitions(${name} PRIVATE SMLM_RP2_BUILD=0x${build}u
	    SMLM_RP2_RUN_DEADLINE_US=${deadline_us} ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_rp2_${port})
	target_link_options(${name} PRIVATE -nostdlib --ld-path=${SMLM_LLD}
	    -Wl,-L,$<IF:$<BOOL:$<TARGET_PROPERTY:${name},SMLM_ALL_IN_RAM>>,${smlm_rp2_once_none},${once}>
	    "SHELL:$<$<BOOL:$<TARGET_PROPERTY:${name},SMLM_ROW>>:-Wl,-L,$<TARGET_PROPERTY:${name},SMLM_ROW>>"
	    -Wl,-L,${smlm_rp2_once_none}
	    -Wl,-T,$<IF:$<BOOL:$<TARGET_PROPERTY:${name},SMLM_IN_SRAM>>,${SMLM_CHIP_SRAM_MAP},${SMLM_CHIP_MAP}>
	    -Wl,--gc-sections
	    -Wl,--orphan-handling=error
	    -Wl,-Map,$<TARGET_FILE:${name}>.map
	    -Wl,$<IF:$<BOOL:${stack_file}>,@${stack_file},--defsym=SMLM_RP2_STACK_BYTES=${stack_bytes}>
	    -Wl,--defsym=SMLM_RP2_ARENA_BYTES=$<IF:$<BOOL:$<TARGET_PROPERTY:${name},SMLM_ARENA_BYTES>>,$<TARGET_PROPERTY:${name},SMLM_ARENA_BYTES>,131072>)
	set_target_properties(${name} PROPERTIES SUFFIX .elf
	    SMLM_ONCE_LIST ${SMLM_CHIP_ONCE_LIST}
	    LINK_DEPENDS "${SMLM_CHIP_MAP};${SMLM_CHIP_SRAM_MAP};${once}/once_code.ld;${once}/once_constants.ld")
	file(GENERATE OUTPUT $<TARGET_FILE:${name}>.build CONTENT "${build}\n")
endfunction()
function(smlm_rp2_link name source port deadline_us)
	smlm_rp2_link_unchecked(${name} ${source} ${port} ${deadline_us} ${ARGN})
	add_test(NAME firmware_check_${name} COMMAND ${SMLM_RUBY}
	    ${CMAKE_CURRENT_SOURCE_DIR}/firmware_check.rb
	    ${SMLM_LLVM_OBJDUMP} ${SMLM_LLVM_NM} $<TARGET_FILE:${name}>
	    $<TARGET_FILE:${name}>.map
	    ${smlm_rp2_helpers} ${SMLM_CHIP}
	    $<$<BOOL:$<TARGET_PROPERTY:${name},SMLM_READY_MADE>>:${smlm_tables_dir}/smlm_slot.h>
	    $<$<BOOL:$<TARGET_PROPERTY:${name},SMLM_WRITES_FLASH>>:--writes-flash>)
endfunction()

# The stack bound of a firmware (arm-m/stack_bound.rb), a build step.  With
# a finding, the bound must refuse the firmware for it: a test builds the
# bound and wants its text.
include(${PROJECT_SOURCE_DIR}/ports/arm-m/stack_bound.cmake)
# What runs while a program does, and so lies in SRAM, is the engine's entry, the
# idle that a wake ends and the handlers; where the measurement runs a program with
# no engine, the interpreter's entry and what stands between two of its calls.  The
# pass of the ready-made firmware's loop between two runs may wait for flash.  So
# may the functions that write a trace: no bound on a stop is stated for an engine
# that traces.  And so may what TinyUSB does in USB's interrupt when the host asks what
# the device is, sets it up or a program there opens or closes the console, each once or a few
# times, and none of it for the bytes of the console: its functions for those are named, and
# what only they reach follows.  A name that is no longer linked fails the lists' derivation.
# The vector table is the core's, or the table of handlers that the core's entry of the
# interrupts calls by.
set(smlm_rp2_usb_asked process_get_descriptor process_set_config configuration_reset
    class_open class_request cdcd_init cdcd_open cdcd_reset cdcd_control_xfer_cb)
set(smlm_rp2_entries VECTORS smlm_rp2_vectors CODE .boot,.load,.drivers,.text)
if(SMLM_CORE_INTERRUPT)
	set(smlm_rp2_entries VECTORS ${SMLM_CORE_TRAPS}
	    INTERRUPTS ${SMLM_CORE_INTERRUPT},smlm_rp2_vectors
	    CODE .vectors,.boot,.load,.text)
endif()
set(smlm_rp2_image MCPU ${SMLM_CORE_MCPU} ${smlm_rp2_entries}
    BOUNDARIES smlm_rp2_drivers_start,smlm_rp2_drivers_end,smlm_rp2_arena_end,smlm_rp2_sram_start,smlm_rp2_sram_load,smlm_rp2_stack_top,smlm_rp2350_image_start)
set(smlm_rp2_stack STACK smlm_rp2_stack_limit,smlm_rp2_stack_top
    PRIORITIES smlm_rp2_priorities)
list(JOIN smlm_rp2_usb_asked , smlm_rp2_seldom)
set(smlm_rp2_spared SPARED smlm_trace_ SELDOM smlm_rp2_usb:${smlm_rp2_seldom})
set(smlm_rp2_running RUNNING smlm_run,smlm_rp2_idle_until ${smlm_rp2_spared})
function(smlm_rp2_bound name)
	set(bound ${smlm_rp2_image} ${smlm_rp2_stack} ONCE .load
	    RUNNING smlm_run,smlm_rp2_idle_until,smlm_interpret,smlm_measure_between_calls
	    ${smlm_rp2_spared})
	if(ARGC EQUAL 1)
		smlm_stack_bound(${name} ${bound})
		return()
	endif()
	smlm_stack_bound(${name} ${bound} SEED)
	smlm_building_test(${name}_stack ${name}_stack
	    "${name}[.]elf: stack bound: ${ARGV1}")
endfunction()

# The decisions and words of the ready-made firmware, which a test firmware that
# loads a program as it does links too.
add_library(smlm_readymade STATIC
    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c
    ${PROJECT_SOURCE_DIR}/ports/readymade/report.c)
target_compile_options(smlm_readymade PRIVATE ${SMLM_FREESTANDING})
target_include_directories(smlm_readymade PUBLIC
    ${PROJECT_SOURCE_DIR}/ports/readymade)
target_link_libraries(smlm_readymade PUBLIC smlm_slot smlmicro)

# The firmwares that write flash, each named so, for its link check.
function(smlm_rp2_writes_flash name)
	target_sources(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/flash.c)
	set_target_properties(${name} PROPERTIES SMLM_WRITES_FLASH ON)
endfunction()

# What a ready-made firmware links that keeps values without power, which the definition
# SMLM_READY_KEEPS among its others says: the store and its operations on the flash.
function(smlm_rp2_may_keep name)
	if("SMLM_READY_KEEPS" IN_LIST ARGN)
		smlm_rp2_writes_flash(${name})
		target_sources(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/keep.c
		    ${CMAKE_CURRENT_SOURCE_DIR}/keep_arena.c)
		set_target_properties(${name} PROPERTIES SMLM_KEEPS ON)
		target_link_libraries(${name} PRIVATE smlm_store)
	endif()
endfunction()

# The ready-made firmware (ready.c) of a board, over the port's engine: the one
# firmware with an app slot, and with no run deadline.  A board whose start is not the
# plain one names the engine over it in SMLM_READY_ENGINE.
function(smlm_rp2_ready name tables board)
	set(engine engine)
	if(SMLM_READY_ENGINE)
		set(engine ${SMLM_READY_ENGINE})
	endif()
	smlm_rp2_link(${SMLM_CHIP}_${name} ready.c ${engine} SMLM_NEVER
	    "SMLM_READY_BOARD=\"${board}\""
	    "SMLM_READY_RELEASE=\"${SMLM_RELEASE}\"" ${ARGN})
	target_sources(${SMLM_CHIP}_${name} PRIVATE ${tables})
	target_link_libraries(${SMLM_CHIP}_${name} PRIVATE smlm_readymade)
	smlm_rp2_may_keep(${SMLM_CHIP}_${name} ${ARGN})
	# The stack is no more than the greatest bound of the chip's ready-made firmwares,
	# and the arena's floor is the memory that a program may count on: a build that
	# goes deeper or leaves less is refused.
	set_target_properties(${SMLM_CHIP}_${name} PROPERTIES SMLM_READY_MADE ON
	    SMLM_STACK_BYTES ${SMLM_CHIP_READY_STACK}
	    SMLM_ARENA_BYTES ${SMLM_CHIP_READY_ARENA})
	smlm_rp2_bound(${SMLM_CHIP}_${name})
endfunction()

# The list called list of what a firmware leaves in flash, which the build derives
# from the link of a ready-made firmware with all its code in RAM; that link is no
# firmware for a board.
function(smlm_rp2_derive_once list tables board)
	smlm_rp2_ready(${list}_in_ram "${tables}" "${board}" ${ARGN})
	set(name ${SMLM_CHIP}_${list}_in_ram)
	set(once ${smlm_rp2_once}/${list})
	file(MAKE_DIRECTORY ${once})
	set_target_properties(${name} PROPERTIES SMLM_ALL_IN_RAM ON
	    SMLM_ARENA_BYTES 8 LINK_DEPENDS ${SMLM_CHIP_MAP})
	smlm_once_code(${name} ${smlm_rp2_image}
	    ${smlm_rp2_running} CONSTANTS .load_constants WRITE ${once}/once_code.ld
	    WRITE_CONSTANTS ${once}/once_constants.ld)
	# The check finds in that link a function of the firmware's own and one of
	# an archive's.
	smlm_once_code_test(once_code_${name} ${name}
	    ${smlm_rp2_image} ${smlm_rp2_running} PLACED .boot,.load)
	set_tests_properties(once_code_${name} PROPERTIES
	    PASS_REGULAR_EXPRESSION
	    "once_in_ram: nothing that runs reaches [*]/ready[.]c[.]obj.*once_in_ram: nothing that runs reaches [*]:")
	# A function named as seldom called that is linked no more fails the derivation.
	smlm_once_code_test(once_code_${name}_seldom_gone ${name} ${smlm_rp2_image}
	    RUNNING smlm_run SELDOM smlm_rp2_usb:class_open,class_opened
	    PLACED .boot,.load)
	set_tests_properties(once_code_${name}_seldom_gone PROPERTIES
	    PASS_REGULAR_EXPRESSION "function class_opened is not linked")
endfunction()

# The check that a ready-made firmware keeps in flash all that runs once, and that
# no interrupt reads a constant there, but for USB's descriptors.
function(smlm_rp2_once_test name)
	smlm_once_code_test(once_code_${SMLM_CHIP}_${name} ${SMLM_CHIP}_${name}
	    ${smlm_rp2_image} ${smlm_rp2_running} PLACED .boot,.load
	    CONSTANTS .load_constants)
endfunction()

# What a ready-made firmware of a board links, over an engine, for a check that it is
# made for: with the arena's floor of every firmware, and no stack bound or link check.
# Its other arguments are definitions.
function(smlm_rp2_ready_for_check name engine tables board)
	smlm_rp2_link_unchecked(${name} ready.c ${engine} SMLM_NEVER
	    "SMLM_READY_BOARD=\"${board}\""
	    "SMLM_READY_RELEASE=\"${SMLM_RELEASE}\"" ${ARGN})
	target_sources(${name} PRIVATE ${tables})
	target_link_libraries(${name} PRIVATE smlm_readymade)
	smlm_rp2_may_keep(${name} ${ARGN})
	set_target_properties(${name} PROPERTIES
	    SMLM_STACK_BYTES ${SMLM_CHIP_READY_STACK})
endfunction()

# Links firmware with the drivers' row that was derived for the ready-made one called name.
function(smlm_rp2_lies_in_row firmware name)
	set(row ${smlm_rp2_once}/${name}_row)
	set_target_properties(${firmware} PROPERTIES SMLM_ROW ${row})
	set_property(TARGET ${firmware} APPEND PROPERTY LINK_DEPENDS
	    ${row}/driver_code.ld ${row}/driver_kinds.ld)
endfunction()

# A board's ready-made firmware, as smlm_rp2_ready makes it, that copies the drivers of its
# program alone (drivers.h).  file has the board's table and tables what else it links.
# ROW is the kinds whose code has a part, by their names in board_without.c, from
# the arena's end on: a program pays for the parts up to the last that it names, so the small
# ones and those that programs name most come first.  A kind that is not in ROW keeps
# its code in SRAM for every program.  The parts are derived from links of this
# same firmware, the first without the kinds of ROW and each next with one more.
function(smlm_rp2_ready_taking_drivers name file tables board)
	cmake_parse_arguments(PARSE_ARGV 4 arg "" "" "ROW")
	set(definitions ${arg_UNPARSED_ARGUMENTS} SMLM_READY_TAKES_DRIVERS)
	set(firmware ${SMLM_CHIP}_${name})
	set(row ${smlm_rp2_once}/${name}_row)
	file(MAKE_DIRECTORY ${row})
	set(left_out ${arg_ROW})
	set(links)
	set(files)
	foreach(kind IN ITEMS none ${arg_ROW})
		list(REMOVE_ITEM left_out ${kind})
		string(TOUPPER "${left_out}" without)
		list(TRANSFORM without PREPEND SMLM_WITHOUT_)
		set(link ${firmware}_to_${kind})
		smlm_rp2_ready_for_check(${link} engine "board_without.c;${tables}"
		    "${board}" "SMLM_BOARD_FILE=\"${file}\"" ${without}
		    ${definitions})
		target_link_options(${link} PRIVATE -Wl,--emit-relocs)
		list(APPEND links ${link})
		list(APPEND files $<TARGET_FILE:${link}>)
	endforeach()
	add_custom_command(OUTPUT ${row}/driver_code.ld ${row}/driver_kinds.ld
	    COMMAND ${SMLM_RUBY} ${CMAKE_CURRENT_SOURCE_DIR}/driver_code.rb
	        --write ${row}/driver_code.ld --write-kinds ${row}/driver_kinds.ld
	        --archive ${SMLM_ARM_RUNTIMES}/lib/libc.a
	        --archive ${SMLM_ARM_RUNTIMES}/lib/libclang_rt.builtins.a ${files}
	    DEPENDS ${links} ${CMAKE_CURRENT_SOURCE_DIR}/driver_code.rb
	        ${PROJECT_SOURCE_DIR}/ports/arm-m/once_code.rb
	        ${PROJECT_SOURCE_DIR}/ports/arm-m/stack_bound.rb
	        ${PROJECT_SOURCE_DIR}/ports/arm-m/stack_elf.rb
	    VERBATIM)
	# The link depends on the files; the target makes CMake write their rule.
	add_custom_target(${firmware}_row
	    DEPENDS ${row}/driver_code.ld ${row}/driver_kinds.ld)
	smlm_rp2_ready(${name} "${file};${tables}" "${board}" ${definitions})
	smlm_rp2_lies_in_row(${firmware} ${name})
endfunction()

# A seed that takes more of the stack than sound, the firmware that differs from it by the
# seed alone: its stack is the bound of sound, read from that one's report and rounded up
# to the 8 bytes that a stack is aligned to, fewer than any handler's frame.  So its own
# bound must refuse it, whatever the chip's ready-made firmwares have.
function(smlm_rp2_ready_overfull name sound engine tables board)
	smlm_rp2_ready_for_check(${name} ${engine} "${tables}" "${board}" ${ARGN})
	set(report ${CMAKE_CURRENT_BINARY_DIR}/${sound}.stack)
	set(file ${CMAKE_CURRENT_BINARY_DIR}/${name}.stack_bytes)
	add_custom_command(OUTPUT ${file}
	    COMMAND sed -n
	        "s/^main stack: bound \\([0-9]*\\) bytes,.*/--defsym=SMLM_RP2_STACK_BYTES=(\\1+7)\\&~7/p"
	        ${report} > ${file}
	    DEPENDS ${report} VERBATIM)
	# The link depends on the file; the target makes CMake write its rule.
	add_custom_target(${name}_stack_bytes DEPENDS ${file})
	set_target_properties(${name} PROPERTIES SMLM_STACK_FILE ${file})
	set_property(TARGET ${name} APPEND PROPERTY LINK_DEPENDS ${file})
	smlm_rp2_bound(${name} "stack_below_bound: the main stack")
endfunction()

# The figures of where a ready-made firmware's RAM goes, held to the chip's list of
# what each driver keeps there, and for one with a drivers' row to a start that copies it.
# Its other arguments are smlm_memory_figures's.  Not on a RISC-V core, whose code no Arm
# machine runs.
include(${PROJECT_SOURCE_DIR}/ports/readymade/memory_figures.cmake)
function(smlm_rp2_figures name)
	if(SMLM_CORE STREQUAL "hazard3")
		return()
	endif()
	get_target_property(row ${name} SMLM_ROW)
	get_target_property(keeps ${name} SMLM_KEEPS)
	set(take smlm_rp2_take_drivers)
	if(keeps)
		set(take smlm_rp2_keep_take)
	endif()
	if(row)
		list(APPEND ARGN TAKE ${take},smlm_rp2_drivers_start,smlm_rp2_drivers_end,smlm_rp2_drivers_load)
	endif()
	smlm_memory_figures(${name} LIST ${smlm_chip_dir}/driver_data.txt
	    ARENA smlm_rp2_arena_start,smlm_rp2_arena_end FLOOR SMLM_RP2_ARENA_BYTES
	    COPIED smlm_rp2_sram_load,smlm_rp2_sram_start,smlm_rp2_sram_end
	    ${ARGN})
endfunction()

# The figures of a board's firmware with a kind left out of its table, one for each of
# the kinds named after file, the board's: every other source keeps what it did, and
# nothing of the kind is left in RAM.
function(smlm_rp2_figures_without file board)
	foreach(kind IN LISTS ARGN)
		set(name ${SMLM_CHIP}_ready_without_${kind})
		string(TOUPPER ${kind} definition)
		smlm_rp2_ready_for_check(${name} engine board_without.c "${board}"
		    "SMLM_BOARD_FILE=\"${file}\"" SMLM_WITHOUT_${definition})
		smlm_rp2_figures(${name} WITHOUT ${kind})
	endforeach()
endfunction()

# The seeds of the checks of what an interrupt may do, on a board of the chip.  One
# whose input pins' handler has a priority of its own, so that it may interrupt USB's:
# the stack that holds one of the two is too small.  And one where it reads the table
# of kinds, which lies in flash.  The ready_unseeded firmware is the same without a seed.
function(smlm_rp2_handler_seeds tables board)
	set(sound ${SMLM_CHIP}_ready_unseeded)
	smlm_rp2_ready_for_check(${sound} engine "${tables}" "${board}")
	smlm_rp2_bound(${sound})
	smlm_rp2_ready_overfull(${SMLM_CHIP}_ready_seed_priority_apart ${sound} engine
	    "${tables};priorities.c" "${board}" SMLM_RP2_SEED_PRIORITY_APART)
	smlm_rp2_ready(ready_seed_kinds_in_handler ${tables} "${board}"
	    SMLM_RP2_SEED_KINDS_IN_HANDLER)
	set(name ${SMLM_CHIP}_ready_seed_kinds_in_handler)
	target_sources(${name} PRIVATE input.c)
	set_property(TARGET ${name} PROPERTY SMLM_ARENA_BYTES)
	smlm_rp2_once_test(ready_seed_kinds_in_handler)
	set_tests_properties(once_code_${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "flash_in_handler: .*smlm_kinds_table.*: smlm_rp2_input_irq")
endfunction()

# A firmware of a test to the contract of the ports' shared tests
# (arm-m/port_test.h), over port_test_rp2.c.  Its deadline leaves the
# long idle and the runner their time, unless a longer test names its own behind
# DEADLINE_US.
function(smlm_rp2_port_test name test port)
	cmake_parse_arguments(PARSE_ARGV 3 arg "" "DEADLINE_US" "")
	if(NOT arg_DEADLINE_US)
		set(arg_DEADLINE_US 60000000)
	endif()
	smlm_rp2_link(${name} port_test_rp2.c ${port} ${arg_DEADLINE_US}
	    ${arg_UNPARSED_ARGUMENTS})
	target_sources(${name} PRIVATE ${test}
	    ${PROJECT_SOURCE_DIR}/ports/arm-m/port_test.c)
	target_include_directories(${name} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/arm-m ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_tables)
	smlm_rp2_bound(${name})
endfunction()

# What looks at twelve pads cost and how late they come (measure_looks_board.c), with nothing
# wired: a measurement of some nine minutes, by a runner whose deadline leaves it them.
# The link puts the measurement around the port's two handlers.
function(smlm_rp2_looks_figures name port)
	smlm_rp2_link(${name} measure_looks_board.c ${port} 700000000 ${ARGN})
	target_sources(${name} PRIVATE ${PROJECT_SOURCE_DIR}/ports/pins/measure_looks.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/looks.c)
	target_link_options(${name} PRIVATE -Wl,--wrap=smlm_rp2_shared_irq
	    -Wl,--wrap=smlm_rp2_input_irq)
	smlm_rp2_bound(${name})
endfunction()

# The recorder of timed pulses by its entry in a board's table, held to what a state
# machine of the first block samples from its pads, beside the board's SPI bus: name,
# with nothing wired, and name_wire, over a wire from GP0 to GP1 too.  Its seeds, each
# with nothing wired: a pulse that is short; a look that comes late; a line's own pad that
# is driven high; a port that is quiet while a turn's times are still written to their
# room; and a turn that is never reported, by which the port's feed forces the reset.  The
# list called names has all of them.
function(smlm_rp2_recorder_tests prefix board names)
	set(tests)
	foreach(test IN ITEMS "recorder|" "recorder_wire|SMLM_RP2_RECORDER_WIRE"
	    "seed_short_pulse|SMLM_RP2_SEED_SHORT_PULSE"
	    "seed_coarse|SMLM_RP2_SEED_COARSE"
	    "seed_drives_high|SMLM_RP2_SEED_DRIVES_HIGH"
	    "seed_turn_cut|SMLM_RP2_SEED_TURN_CUT"
	    "seed_pulse_never_reports|SMLM_RP2_SEED_TURN_NEVER_REPORTS")
		string(REPLACE "|" ";" test "${test}")
		list(GET test 0 name)
		list(GET test 1 definition)
		set(sources test_recorder.c ${board})
		if(name MATCHES "^seed_")
			list(APPEND sources recorder.c)
		endif()
		if(name STREQUAL "seed_turn_cut")
			list(APPEND sources clock.c)
		endif()
		smlm_rp2_port_test(${prefix}_${name} "${sources}" engine ${definition})
		list(APPEND tests ${prefix}_${name})
	endforeach()
	set_target_properties(${tests} PROPERTIES SMLM_ARENA_BYTES 98304)
	set(${names} ${tests} PARENT_SCOPE)
endfunction()

# The serial lines of a board by their entries in its table, from GP0 to GP1: through the
# UART's own loop with nothing wired, and over a wire between the two; and a seed, whose
# pads fall between two engines, so that over the wire a byte is heard that nobody sent.  A
# thousand holders restarted and two hundred engines given up take a minute.  Two more seeds,
# with nothing wired: a holder's end that leaves what waits in the UART's queue to the next
# holder, and a quiet that nobody is told of, so that a host that waits for it sleeps on.
# Further arguments are such rows of the chip's own, a name and its definitions.  The list
# called names has all of them.
function(smlm_rp2_serial_tests prefix board names)
	set(tests)
	foreach(test IN ITEMS "serial_line" "serial_wire|SMLM_RP2_SERIAL_WIRE"
	    "seed_pad_falls|SMLM_RP2_SERIAL_WIRE|SMLM_RP2_SEED_PAD_FALLS"
	    "seed_queue_kept|SMLM_SERIAL_SEED=8"
	    "seed_quiet_unrung|SMLM_RP2_SEED_QUIET_UNRUNG" ${ARGN})
		string(REPLACE "|" ";" definitions "${test}")
		list(POP_FRONT definitions name)
		set(sources test_serial_line.c ${board})
		if(name STREQUAL "seed_queue_kept")
			list(APPEND sources ${PROJECT_SOURCE_DIR}/ports/serial/serial.c)
		elseif(name MATCHES "^seed_")
			list(APPEND sources uart.c)
		endif()
		smlm_rp2_port_test(${prefix}_${name} "${sources}" engine
		    DEADLINE_US 120000000 ${definitions})
		list(APPEND tests ${prefix}_${name})
	endforeach()
	set_target_properties(${tests} PROPERTIES SMLM_ARENA_BYTES 98304)
	set(${names} ${tests} PARENT_SCOPE)
endfunction()

# The analog inputs of a board by their entries in its table, at the rails that the pads
# give themselves, and the chip's temperature read in turn with one.  The seeds: the
# converter's own count handed out, another board's reference, a wait for the converter's
# flag, a conversion begun while another is at work, a claim that leaves the pad's input on,
# a conversion's word without the temperature sensor's bias, and a converter that is read as
# it comes on.  The list called names has all of them.
function(smlm_rp2_analog_tests prefix board names)
	set(tests)
	foreach(test IN ITEMS "analog"
	    "seed_analog_count|${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c|SMLM_ANALOG_SEED_COUNT"
	    "seed_analog_reference||SMLM_ANALOG_SEED_REFERENCE"
	    "seed_analog_unbounded|analog.c|SMLM_RP2_SEED_WAIT_UNBOUNDED"
	    "seed_analog_overdue|analog.c|SMLM_RP2_SEED_OVERDUE_TAKEN"
	    "seed_analog_input_on|analog.c|SMLM_RP2_SEED_ANALOG_INPUT_ON"
	    "seed_analog_no_bias|analog.c|SMLM_RP2_SEED_NO_BIAS"
	    "seed_analog_cold|analog.c|SMLM_RP2_SEED_CONVERTER_COLD")
		string(REPLACE "|" ";" test "${test}")
		list(POP_FRONT test name source)
		smlm_rp2_port_test(${prefix}_${name} "test_analog.c;${board};${source}"
		    engine ${test})
		list(APPEND tests ${prefix}_${name})
	endforeach()
	set_target_properties(${tests} PROPERTIES SMLM_ARENA_BYTES 98304)
	set(${names} ${tests} PARENT_SCOPE)
endfunction()

# The PWM outputs by the entries of a board's table, each wave measured through its pad by
# a state machine, with the seeds of a high time one count off, of a period written while
# the wave runs, of a quiesce that leaves a load due, of a slice left on the pad that the
# engine before held, and of a release that leaves its pad driven.  The list called names
# has all of them.  No engine runs in these: the room is the test's own.
function(smlm_rp2_pwm_tests prefix board names)
	set(tests)
	foreach(test IN ITEMS "pwm||"
	    "seed_high_one_off|pwm.c|SMLM_RP2_SEED_HIGH_ONE_OFF"
	    "seed_wave_at_once|pwm.c|SMLM_RP2_SEED_WAVE_AT_ONCE"
	    "seed_load_left_due|clock.c|SMLM_RP2_SEED_LOAD_LEFT_DUE"
	    "seed_slice_left_on_pad|pwm.c|SMLM_RP2_SEED_SLICE_LEFT_ON_PAD"
	    "seed_release_drives|pwm.c|SMLM_RP2_SEED_RELEASE_DRIVES")
		string(REPLACE "|" ";" test "${test}")
		list(GET test 0 name)
		list(GET test 1 seeded)
		list(GET test 2 definition)
		smlm_rp2_port_test(${prefix}_${name} "test_pwm.c;${board};${seeded}"
		    engine ${definition})
		list(APPEND tests ${prefix}_${name})
	endforeach()
	set_target_properties(${tests} PROPERTIES SMLM_ARENA_BYTES 98304)
	set(${names} ${tests} PARENT_SCOPE)
endfunction()

# The signal of a strip of color LEDs by its entry in a board's table, read back from its
# pad with nothing wired, with the programs that lie in images; and its seeds: pulses too
# short, and a frame that is reported while the line still has to rest.  The samples and the
# engine's arena share the memory.  The list called names has all of them.
function(smlm_rp2_color_led_tests prefix board images names)
	set(tests)
	foreach(test IN ITEMS "color_led" "seed_fast_pulses|SMLM_RP2_SEED_FAST_PULSES"
	    "seed_short_latch|SMLM_RP2_SEED_SHORT_LATCH")
		string(REPLACE "|" ";" definitions "${test}")
		list(POP_FRONT definitions name)
		set(sources test_color_led.c test_pin.c ${board})
		if(name MATCHES "^seed_")
			list(APPEND sources color_led.c)
		endif()
		set(name ${prefix}_${name})
		smlm_rp2_port_test(${name} "${sources}" engine ${definitions})
		target_compile_options(${name} PRIVATE --embed-dir=${images})
		target_link_libraries(${name} PRIVATE smlm_readymade)
		list(APPEND tests ${name})
	endforeach()
	set_target_properties(${tests} PROPERTIES SMLM_ARENA_BYTES 98304)
	foreach(program IN ITEMS racing rainbow restarting)
		set_property(SOURCE test_color_led.c APPEND PROPERTY OBJECT_DEPENDS
		    ${images}/${program}.img)
	endforeach()
	set(${names} ${tests} PARENT_SCOPE)
endfunction()

# The firmwares of a chip that lists its own.
if(EXISTS ${smlm_chip_dir}/firmwares.cmake)
	include(${smlm_chip_dir}/firmwares.cmake)
	return()
endif()

# test_seeds.c built for one case.  The run deadline is three seconds, so a
# healthy firmware reaches BOOTSEL soon after.
function(smlm_rp2040_firmware name case port)
	smlm_rp2_link(${name} test_seeds.c ${port} 3000000
	    SMLM_RP2040_CASE_${case} ${ARGN})
endfunction()

foreach(case IN ITEMS healthy hang handler_hang fault guard below_sram clocks)
	smlm_rp2040_firmware(rp2040_${case} ${case} plain)
	smlm_rp2_bound(rp2040_${case})
endforeach()
smlm_rp2040_firmware(rp2040_fault_aligned fault plain SMLM_RP2040_ALIGNED)
smlm_rp2040_firmware(rp2040_early_hang healthy early_hang)
smlm_rp2040_firmware(rp2040_seed_guard_off guard guard_off)
foreach(name IN ITEMS fault_aligned early_hang seed_guard_off)
	smlm_rp2_bound(rp2040_${name})
endforeach()

# The console's firmware: its deadline leaves the runner half a minute from
# the load to the end line.
smlm_rp2_link(rp2040_console test_console.c console 30000000)
smlm_rp2_bound(rp2040_console)
smlm_rp2_looks_figures(rp2040_looks engine)

# The operations on each of the ranges that the board keeps without power, on the board.  The
# rows' has units enough for more than a minute of erases at the flash's longest.
smlm_rp2_link(rp2040_flash test_flash.c console 30000000)
smlm_rp2_link(rp2040_flash_rows test_flash.c console 120000000
    SMLM_TEST_FLASH_ROWS)
foreach(name IN ITEMS flash flash_rows)
	smlm_rp2_writes_flash(rp2040_${name})
	smlm_rp2_bound(rp2040_${name})
endforeach()
# The Pico's half of the rig that cuts its power (cut/README.md), and its seed, which writes
# a byte more than it was asked for.
foreach(name IN ITEMS cut_pico seed_cut_spills)
	smlm_rp2_link(rp2040_${name} cut/cut_pico.c plain SMLM_NEVER)
	smlm_rp2_writes_flash(rp2040_${name})
	smlm_rp2_bound(rp2040_${name})
endforeach()
target_compile_definitions(rp2040_seed_cut_spills PRIVATE SMLM_RP2_SEED_CUT_SPILLS)

function(smlm_rp2040_port_test name test port)
	smlm_rp2_port_test(rp2040_${name} "${test}" ${port} ${ARGN})
endfunction()
foreach(test IN ITEMS loop post)
	smlm_rp2040_port_test(${test}
	    ${PROJECT_SOURCE_DIR}/ports/arm-m/test_${test}.c engine)
endforeach()
# The port's time and its long idle, with their seeds, for the board.
smlm_rp2040_port_test(clock test_clock.c engine)
smlm_rp2040_port_test(exchange test_clock.c exchange_probed
    SMLM_RP2040_EXCHANGE)
smlm_rp2040_port_test(seed_exchange_unmasked test_clock.c exchange_unmasked
    SMLM_RP2040_EXCHANGE)
foreach(seed IN ITEMS passed_unseen lap_unseen sleep_unbounded)
	smlm_rp2040_port_test(seed_${seed} test_clock.c ${seed})
endforeach()

# Every pin of the board's table through the driver, with its seed; and the same
# firmware with each other board's table, which takes the place of the KB2040's.
# The Pico W's is in the Pico's file, under a name of its own.
set(pins ${PROJECT_SOURCE_DIR}/ports/arm-m/test_pins.c test_pin.c)
smlm_rp2040_port_test(pins "${pins}" engine)
smlm_rp2040_port_test(seed_wrong_pin "${pins}" engine SMLM_PINS_SEED_WRONG_PIN)
smlm_rp2040_port_test(pins_pico "${pins};board_pico.c" engine)
smlm_rp2040_port_test(pins_feather_dvi "${pins};board_feather_dvi.c" engine)
add_library(smlm_rp2_picos STATIC board_pico.c)
target_compile_options(smlm_rp2_picos PRIVATE ${SMLM_FREESTANDING})
target_link_libraries(smlm_rp2_picos PUBLIC smlm_rp2_engine)
smlm_rp2040_port_test(pins_pico_w "${pins}" picos
    smlm_board=smlm_board_pico_w)

# The PWM outputs of the KB2040.
smlm_rp2_pwm_tests(rp2040 "" pwm_tests)

# The recorder of timed pulses by its entry in the Pico's table.
smlm_rp2_recorder_tests(rp2040 board_pico.c recorder_tests)

# The analog inputs of the KB2040; and the same on a Pico, by its table, with a knob on A0.
smlm_rp2_analog_tests(rp2040 board_kb2040.c analog_tests)
smlm_rp2040_port_test(analog_pico "test_analog.c;board_pico.c" engine
    SMLM_RP2_ANALOG_ON_A_PICO)
set_target_properties(rp2040_analog_pico PROPERTIES SMLM_ARENA_BYTES 98304)

# The times of the I2C bus at each of its speeds, read back from its pads, behind an
# engine that had the bus on others; with the seeds of a clock whose high time is too
# short for a repeated start at 100 kHz, and of a controller left on those pads.
smlm_rp2040_port_test(i2c_times test_i2c_times.c engine)
smlm_rp2040_port_test(i2c_times_400 test_i2c_times.c engine
    SMLM_TEST_I2C_HZ=400000)
smlm_rp2040_port_test(seed_short_high "test_i2c_times.c;i2c.c" engine
    SMLM_RP2_SEED_SHORT_HIGH)
smlm_rp2040_port_test(seed_i2c_pads_kept "test_i2c_times.c;i2c.c" engine
    SMLM_RP2_SEED_I2C_PADS_KEPT)
set_target_properties(rp2040_i2c_times rp2040_i2c_times_400
    rp2040_seed_short_high rp2040_seed_i2c_pads_kept PROPERTIES SMLM_ARENA_BYTES 65536)

# The serial lines of the Pico.
smlm_rp2_serial_tests(rp2040 board_pico.c serial_tests)

# The SPI bus of the Pico: with nothing wired, and over a wire from GP19 to GP16; and a seed
# whose turn is never reported, by which the port's feed forces the reset.
smlm_rp2040_port_test(spi_bus "test_spi_pads.c;board_pico.c" engine)
smlm_rp2040_port_test(spi_wire "test_spi_pads.c;board_pico.c" engine SMLM_RP2_SPI_WIRE)
smlm_rp2040_port_test(seed_turn_never_reports "test_spi_pads.c;board_pico.c;spi.c" engine
    SMLM_RP2_SEED_TURN_NEVER_REPORTS)
set_target_properties(rp2040_spi_bus rp2040_spi_wire rp2040_seed_turn_never_reports
    PROPERTIES SMLM_ARENA_BYTES 98304)

# The float vectors through the runtime's own steps, with its seed.
include(${PROJECT_SOURCE_DIR}/ports/arm-m/float_steps.cmake)
smlm_rp2040_port_test(float_steps "${smlm_float_step_sources}" engine)
smlm_rp2040_port_test(seed_float_word "${smlm_float_step_sources}" engine
    SMLM_FLOAT_STEPS_SEED_WRONG_WORD)
foreach(name IN ITEMS float_steps seed_float_word)
	target_include_directories(rp2040_${name} PRIVATE
	    ${smlm_float_step_dir})
endforeach()

# The compiled programs of the ports' shared app test, when a build is given
# them, as the Makefile's check-rp2040 does, with the test's seeds.
set(SMLM_APP_IMAGES "" CACHE FILEPATH
    "The app test's programs, app_images.c as app_images.rb wrote it")
if(SMLM_APP_IMAGES)
	set(app ${PROJECT_SOURCE_DIR}/ports/arm-m/test_app.c ${SMLM_APP_IMAGES})
	smlm_rp2040_port_test(app "${app}" engine)
	foreach(seed IN ITEMS wrong_word no_start room_enough)
		string(TOUPPER ${seed} definition)
		smlm_rp2040_port_test(app_seed_${seed} "${app}" engine
		    SMLM_APP_SEED_${definition})
	endforeach()
	smlm_rp2040_port_test(seed_engine_hang "${app}" engine_hang)

	# The blinking pin (arm-m/test_blink.c), whose images lie beside the app
	# test's.  Its seeds: for the board, an end policy that leaves the pin as
	# it is; and, built only by its test, which expects the stack bound's
	# refusal, a driver whose function no target of the bound names.
	get_filename_component(images ${SMLM_APP_IMAGES} DIRECTORY)
	set(blink ${PROJECT_SOURCE_DIR}/ports/arm-m/test_blink.c test_pin.c
	    ${images}/blink_images.c)
	smlm_rp2040_port_test(blink "${blink}" engine)
	smlm_rp2040_port_test(blink_seed_held "${blink}" engine
	    SMLM_BLINK_SEED_HELD)
	set(seed rp2040_seed_stack_driver_unnamed)
	smlm_rp2040_port_test(seed_stack_driver_unnamed "${blink}" engine
	    SMLM_BLINK_SEED_UNNAMED)
	# Room for two apps of 16 KiB, beside the code of a refusal's text.
	set_target_properties(rp2040_blink rp2040_blink_seed_held ${seed}
	    PROPERTIES SMLM_ARENA_BYTES 98304)
	set_target_properties(${seed} ${seed}_stack PROPERTIES
	    EXCLUDE_FROM_ALL ON)
	set_tests_properties(firmware_check_${seed} PROPERTIES DISABLED ON)
	smlm_building_test(${seed} ${seed}_stack
	    "stack bound: undeclared_target: the address of unnamed_call")
endif()

# What programs that state no size reserve, with the board's table, and the time
# their load takes (arm-m/test_default_memory.c), in the smallest arena.
if(SMLM_APP_IMAGES)
	smlm_rp2040_port_test(default_memory
	    "${PROJECT_SOURCE_DIR}/ports/arm-m/test_default_memory.c;test_pin.c"
	    engine)
	target_compile_options(rp2040_default_memory PRIVATE
	    --embed-dir=${images})
	target_compile_definitions(rp2040_default_memory PRIVATE
	    SMLM_DEFAULT_MEMORY_BOARD)
	target_link_libraries(rp2040_default_memory PRIVATE smlm_readymade)
	set_target_properties(rp2040_default_memory PROPERTIES
	    SMLM_ARENA_BYTES 131072)
	set_property(SOURCE ${PROJECT_SOURCE_DIR}/ports/arm-m/test_default_memory.c
	    APPEND PROPERTY OBJECT_DEPENDS
	    "${images}/numbers.img;${images}/nine.img")
endif()

# The input pins, whose pads the test drives itself, with a program that follows one
# of them; and its seed, a handler that rings no doorbell, whose loop sleeps on.
if(SMLM_APP_IMAGES)
	foreach(test IN ITEMS "input|" "seed_input_unrung|SMLM_RP2_SEED_INPUT_UNRUNG")
		string(REPLACE "|" ";" test "${test}")
		list(GET test 0 name)
		list(GET test 1 seed)
		smlm_rp2040_port_test(${name} "test_input.c;input.c;test_pin.c"
		    engine ${seed})
		target_compile_options(rp2040_${name} PRIVATE
		    --embed-dir=${images})
		target_link_libraries(rp2040_${name} PRIVATE smlm_readymade)
		set_target_properties(rp2040_${name} PROPERTIES
		    SMLM_ARENA_BYTES 98304)
	endforeach()
	set_property(SOURCE test_input.c APPEND PROPERTY OBJECT_DEPENDS
	    ${images}/button.img)
endif()

# The signal of the KB2040's own color LED, and that of a strip on the Pico's edge.
if(SMLM_APP_IMAGES)
	smlm_rp2_color_led_tests(rp2040 "" ${images} color_led_tests)
	smlm_rp2_color_led_tests(rp2040_pico board_pico.c ${images}/edge_strip
	    color_led_tests)
endif()

# The store's operations between the runs of a program that has a strip at work, on a Pico.
if(SMLM_APP_IMAGES)
	smlm_rp2_link(rp2040_keep test_keep_board.c engine 60000000)
	smlm_rp2_writes_flash(rp2040_keep)
	target_sources(rp2040_keep PRIVATE keep.c board_pico.c)
	target_compile_options(rp2040_keep PRIVATE --embed-dir=${images}/edge_strip)
	target_link_libraries(rp2040_keep PRIVATE smlm_store smlm_readymade)
	set_target_properties(rp2040_keep PROPERTIES SMLM_ARENA_BYTES 98304)
	smlm_rp2_bound(rp2040_keep)
	set_property(SOURCE test_keep_board.c APPEND PROPERTY OBJECT_DEPENDS
	    ${images}/edge_strip/rainbow.img)
endif()

# The same with the log of rows beside the store, until its range is full.  At the flash's
# longest its erases alone take more than two minutes.
if(SMLM_APP_IMAGES)
	smlm_rp2_link(rp2040_rows test_rows_board.c engine 300000000)
	smlm_rp2_writes_flash(rp2040_rows)
	target_sources(rp2040_rows PRIVATE keep.c keep_rows.c board_pico.c)
	target_compile_options(rp2040_rows PRIVATE --embed-dir=${images}/edge_strip)
	target_link_libraries(rp2040_rows PRIVATE smlm_range_turn smlm_readymade)
	set_target_properties(rp2040_rows PROPERTIES SMLM_ARENA_BYTES 98304)
	smlm_rp2_bound(rp2040_rows)
	set_property(SOURCE test_rows_board.c APPEND PROPERTY OBJECT_DEPENDS
	    ${images}/edge_strip/rainbow.img)
endif()

# The two boards of the Pico's name, which the firmware tells apart at its start.
set(smlm_rp2040_picos board_pico.c which_pico.c)
set(smlm_rp2040_picos_name "Raspberry Pi Pico")

# The ready-made firmwares: one for each board,
# the Pico and the Pico W sharing one, from whose link the list of what runs once is
# derived, since its start does what every other's does and looks for the board
# besides; the KB2040's that also counts in the witness
# the changes of the pin D7; and seeds: for the board, one that faults; and for the
# link check, one that reads the console, one that waits for a reader, one without an
# identity line, one that reaches the slot, one that keeps the slot's header, and a
# test firmware that has the start decision.
smlm_rp2_derive_once(ready "${smlm_rp2040_picos}" "${smlm_rp2040_picos_name}"
    SMLM_READY_PICOS SMLM_READY_KEEPS SMLM_READY_TAKES_DRIVERS)

# One order of the kinds' code for every board of the chip, and in it the chip's
# temperature, which the Picos alone list.
set(smlm_rp2040_row ROW inputs analog spi i2c pwm color_leds pulses serial)
set(smlm_rp2040_picos_row ROW store inputs analog temperature spi i2c pwm color_leds pulses
    serial)
smlm_rp2_ready_taking_drivers(ready_pico board_pico.c which_pico.c
    "${smlm_rp2040_picos_name}" SMLM_READY_PICOS SMLM_READY_KEEPS
    ${smlm_rp2040_picos_row})
smlm_rp2_ready_taking_drivers(ready_feather_dvi board_feather_dvi.c ""
    "Feather RP2040 DVI" ${smlm_rp2040_row})
smlm_rp2_ready_taking_drivers(ready board_kb2040.c "" "KB2040" ${smlm_rp2040_row})
foreach(name IN ITEMS ready ready_pico ready_feather_dvi)
	smlm_rp2_once_test(${name})
endforeach()
smlm_rp2_figures(rp2040_ready)
smlm_rp2_figures(rp2040_ready_feather_dvi)
smlm_rp2_figures(rp2040_ready_pico BOARDS smlm_board smlm_board_pico_w)
smlm_rp2_figures_without(board_kb2040.c "KB2040" pins inputs pwm analog color_leds
    i2c serial spi pulses)
# A driver with a room of its own, which the figures refuse though the arena keeps its
# floor.
smlm_rp2_ready_for_check(rp2040_ready_seed_static_room engine
    "board_kb2040.c;pwm.c" "KB2040" SMLM_RP2_SEED_STATIC_ROOM)
smlm_rp2_figures(rp2040_ready_seed_static_room SEED)
smlm_building_test(rp2040_ready_seed_static_room_memory rp2040_ready_seed_static_room_memory
    "driver_data: pwm[.]c keeps 288 bytes of data in RAM for every program, and its line of pwm states 32")
# An arena over the code that the start has just copied, and a start that takes each kind's
# part for the one before it: the figures refuse both.
foreach(seed IN ITEMS arena_over_drivers part_too_near)
	set(name rp2040_ready_seed_${seed})
	string(TOUPPER ${seed} definition)
	smlm_rp2_ready_for_check(${name} engine
	    "board_pico.c;which_pico.c;drivers.c;copy_row.c"
	    "${smlm_rp2040_picos_name}" SMLM_READY_PICOS
	    SMLM_READY_TAKES_DRIVERS SMLM_RP2_SEED_${definition})
	smlm_rp2_lies_in_row(${name} ready_pico)
	smlm_rp2_figures(${name} SEED)
	smlm_building_test(${name}_memory ${name}_memory
	    "no code for a program that names Analog_input.* I2c_device")
endforeach()
smlm_rp2_ready(ready_watched board_kb2040.c "KB2040"
    SMLM_READY_WATCH_PIN=7)
# What counts the pin's changes is no part of a firmware for programs, which
# promises them the arena.
set_target_properties(rp2040_ready_watched PROPERTIES SMLM_ARENA_BYTES 166400)
smlm_rp2_ready(ready_seed_fault board_kb2040.c "KB2040"
    SMLM_READY_SEED_FAULT)
# One whose watchdog ends the slowest load of a full slot, on each board that the
# suite of that load runs on.
add_library(smlm_rp2_short_period_engine INTERFACE)
target_link_libraries(smlm_rp2_short_period_engine INTERFACE
    smlm_rp2_short_period smlm_rp2_engine)
set(SMLM_READY_ENGINE short_period_engine)
smlm_rp2_ready(ready_seed_short_period board_kb2040.c "KB2040")
smlm_rp2_ready(ready_pico_seed_short_period "board_pico.c;which_pico.c"
    "${smlm_rp2040_picos_name}" SMLM_READY_PICOS)
unset(SMLM_READY_ENGINE)
foreach(seed_finding IN ITEMS "reads|console_input: the firmware links"
    "waits|console_waits: the firmware links smlm_rp2_console_write"
    "identity|identity_place: no identity line"
    "reaches_slot|reaches_slot: the firmware ends at"
    "slot_header|slot_header: the firmware does not erase")
	string(REPLACE "|" ";" seed_finding "${seed_finding}")
	list(GET seed_finding 0 seed)
	list(GET seed_finding 1 finding)
	string(TOUPPER ${seed} definition)
	smlm_rp2_ready(ready_seed_${seed} board_kb2040.c "KB2040"
	    SMLM_READY_SEED_${definition})
	# A seed links more than a firmware for programs, whose arena it does not owe.
	set_property(TARGET rp2040_ready_seed_${seed} PROPERTY SMLM_ARENA_BYTES)
	set_tests_properties(firmware_check_rp2040_ready_seed_${seed} PROPERTIES
	    PASS_REGULAR_EXPRESSION "${finding}")
endforeach()
target_sources(rp2040_ready_seed_reaches_slot PRIVATE seed_reaches_slot.c)
# One with an interrupt that runs what the list leaves in flash, for the stack
# bound.
smlm_rp2_link(rp2040_ready_seed_rechecks ready.c engine SMLM_NEVER
    "SMLM_READY_BOARD=\"KB2040\"" "SMLM_READY_RELEASE=\"${SMLM_RELEASE}\""
    SMLM_READY_SEED_RECHECKS)
target_link_libraries(rp2040_ready_seed_rechecks PRIVATE smlm_readymade)
set_target_properties(rp2040_ready_seed_rechecks PROPERTIES SMLM_READY_MADE ON)
smlm_rp2_bound(rp2040_ready_seed_rechecks
    "running_from_flash: smlm_ready_start lies in .load")
# And one with an interrupt other than USB's that calls USB's handler, whose seldom steps
# lie there for USB's own interrupt alone.
smlm_rp2_ready_for_check(rp2040_ready_seed_seldom_elsewhere engine board_kb2040.c
    "KB2040" SMLM_READY_SEED_SELDOM_ELSEWHERE)
smlm_rp2_bound(rp2040_ready_seed_seldom_elsewhere
    "running_from_flash: process_set_config lies in .load, and runs while a program does: smlm_rp2_device_irq > smlm_rp2_usb > ")
smlm_rp2_handler_seeds(board_kb2040.c "KB2040")
smlm_rp2_link(rp2040_seed_app_slot ready.c engine SMLM_NEVER
    "SMLM_READY_BOARD=\"KB2040\""
    "SMLM_READY_RELEASE=\"${SMLM_RELEASE}\"")
target_link_libraries(rp2040_seed_app_slot PRIVATE smlm_readymade)
set_tests_properties(firmware_check_rp2040_seed_app_slot PROPERTIES
    PASS_REGULAR_EXPRESSION "app_slot: the firmware links smlm_ready_start")

# The measurement firmware of compiled programs (test_figures.c over the
# shared measure.c), when a build is given them: over the runtime of the
# strategy that library names, plain for the platform's own; case, which the
# shared build passes to every port, is always programs.  It has no
# engine, so no arena: a heap of 96 KiB takes that memory.  Its deadline is
# longer than any set of programs that is measured.
string(TOUPPER ${SMLM_CHIP} smlm_chip_cmsis)
function(smlm_rp2040_figures name case library)
	set(runtime smlmicro)
	if(NOT library STREQUAL "plain")
		set(runtime smlmicro_${library})
	endif()
	smlm_rp2_link(rp2040_${name} test_figures.c console 600000000
	    ${ARGN})
	set_target_properties(rp2040_${name} PROPERTIES SMLM_ARENA_BYTES 8)
	target_sources(rp2040_${name} PRIVATE ${SMLM_CORE_SOURCES}
	    ${PROJECT_SOURCE_DIR}/ports/arm-m/measure.c)
	target_include_directories(rp2040_${name} SYSTEM PRIVATE
	    ${SMLM_PICO_SDK}/src/rp2_common/cmsis/stub/CMSIS/Core/Include
	    ${SMLM_PICO_SDK}/src/rp2_common/cmsis/stub/CMSIS/Device/${smlm_chip_cmsis})
	target_include_directories(rp2040_${name} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/arm-m ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(rp2040_${name} PRIVATE ${runtime} smlm_tables)
	smlm_rp2_bound(rp2040_${name})
endfunction()
include(${PROJECT_SOURCE_DIR}/ports/arm-m/programs.cmake)
smlm_measure_programs(rp2040 24576 2048)

# The scripted mode (ports/scripted): a firmware for each schedule and one of
# the changed schedule, whose traces are compared with smlm's.  The mode keeps
# 64 KB of its own for a schedule's records, which the arena gives up.
include(${PROJECT_SOURCE_DIR}/ports/scripted/schedules.cmake)
add_library(smlm_rp2_scripted STATIC ${smlm_scripted}/scripted.c)
target_compile_options(smlm_rp2_scripted PRIVATE ${SMLM_FREESTANDING})
target_include_directories(smlm_rp2_scripted PRIVATE
    ${PROJECT_SOURCE_DIR}/src PUBLIC ${smlm_scripted})
target_link_libraries(smlm_rp2_scripted PUBLIC smlm_rp2_engine
    smlm_trace_readers PRIVATE smlm_tables)
# Its clock reads the trace as the program runs and sizes the arenas there, so
# it does run code that lies in flash; its time is the trace's.
function(smlm_rp2040_script name schedule)
	smlm_rp2_link(rp2040_script_${name} test_script.c scripted 30000000
	    SMLM_RP2040_SCHEDULE="${schedule}")
	set_target_properties(rp2040_script_${name} PROPERTIES
	    SMLM_ARENA_BYTES 32768)
	smlm_stack_bound(rp2040_script_${name} ${smlm_rp2_image}
	    ${smlm_rp2_stack})
endfunction()
foreach(name IN LISTS smlm_schedules)
	smlm_rp2040_script(${name} ${smlm_scripted}/schedules/${name}.sched)
endforeach()
smlm_rp2040_script(seed_changed ${smlm_changed_schedule})

# The arena's floor: a firmware whose stack leaves the arena less is refused
# by its link, which its test runs.
smlm_rp2_link(rp2040_seed_small_arena test_console.c console 30000000)
set_target_properties(rp2040_seed_small_arena PROPERTIES
    SMLM_STACK_BYTES 140000 EXCLUDE_FROM_ALL ON)
set_tests_properties(firmware_check_rp2040_seed_small_arena PROPERTIES
    DISABLED ON)
smlm_building_test(rp2040_seed_small_arena rp2040_seed_small_arena
    "leave the arena less than its floor")

# Firmware the stack bound or the link check refuses, each with the finding its test expects.
# The overrun firmware, its seed on a stack above check words and the flash
# probe also run on the board; the others are seeds of the check alone.
function(smlm_rp2040_refused name finding)
	set_tests_properties(firmware_check_${name} PROPERTIES
	    PASS_REGULAR_EXPRESSION "${finding}")
endfunction()

smlm_rp2040_firmware(rp2040_overrun overrun plain)
smlm_rp2_bound(rp2040_overrun "recursion")
smlm_rp2040_firmware(rp2040_overrun_above overrun_above plain)
smlm_rp2_bound(rp2040_overrun_above "unknown_stack_write: call_on_stack")
# Its calls into the boot ROM's flash routines are what refuse it.
smlm_rp2040_firmware(rp2040_flash_probe flash_probe plain)
smlm_rp2_bound(rp2040_flash_probe "undeclared_indirect: flash_probe")
smlm_rp2040_refused(rp2040_flash_probe
    "no_flash_routine: the firmware links flash_probe")
# Enough for the handlers, and for reset's path only when the linker's thunk
# into the third phase is not followed: its size lies between the two bounds,
# 220 and 300 bytes.
smlm_rp2040_firmware(rp2040_seed_small_stack healthy plain)
set_target_properties(rp2040_seed_small_stack PROPERTIES SMLM_STACK_BYTES 256)
smlm_rp2_bound(rp2040_seed_small_stack "stack_below_bound: the main stack")
smlm_rp2040_firmware(rp2040_seed_flash_routine healthy plain)
target_sources(rp2040_seed_flash_routine PRIVATE seed_flash_routine.c)
smlm_rp2040_refused(rp2040_seed_flash_routine
    "no_flash_routine: the firmware links flash_range_erase")
# The port's own operations in a firmware that is not named as writing flash; and in one
# that is, with the span that no read of flash may fall into left in flash, and with one
# that reads a word there.
smlm_rp2_link(rp2040_seed_flash_unnamed test_flash.c console 30000000)
target_sources(rp2040_seed_flash_unnamed PRIVATE flash.c)
smlm_rp2040_refused(rp2040_seed_flash_unnamed
    "no_flash_routine: the firmware links smlm_rp2_flash_erase")
smlm_rp2_link(rp2040_seed_flash_span test_flash.c console 30000000
    SMLM_RP2_SEED_FLASH_SPAN_IN_FLASH)
smlm_rp2_writes_flash(rp2040_seed_flash_span)
smlm_rp2040_refused(rp2040_seed_flash_span
    "flash_span: flash_span lies in .boot")
smlm_rp2_link(rp2040_seed_flash_word test_flash.c console 30000000
    SMLM_RP2_SEED_FLASH_WORD)
smlm_rp2_writes_flash(rp2040_seed_flash_word)
smlm_rp2040_refused(rp2040_seed_flash_word
    "flash_span: flash_span holds the address 0x10100234")
# One more definition of a qualified helper, which the link takes before the
# library's.
smlm_rp2040_port_test(seed_float_helper "${smlm_float_step_sources}" engine)
target_sources(rp2040_seed_float_helper PRIVATE seed_float_helper.c)
target_include_directories(rp2040_seed_float_helper PRIVATE
    ${smlm_float_step_dir})
smlm_rp2040_refused(rp2040_seed_float_helper
    "helper_origin: __aeabi_i2f comes from .*seed_float_helper.c.obj")
smlm_rp2040_firmware(rp2040_seed_boot_call healthy boot_call)
smlm_rp2040_refused(rp2040_seed_boot_call
    "boot_calls: smlm_rp2_reset calls clock_get_hz")
smlm_rp2040_firmware(rp2040_seed_reset_in_sram healthy reset_in_sram)
smlm_rp2040_refused(rp2040_seed_reset_in_sram
    "boot_calls: the reset vector names smlm_rp2_reset")
