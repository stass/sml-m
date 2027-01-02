# SPDX-License-Identifier: BSD-2-Clause
#
# SML/M as a Zephyr module: the glue, which Zephyr's toolchain compiles,
# and the runtime's archives, which its own compiler has built.
#
#   SMLMICRO_ARCHIVES   the archives to link, a list of paths, the firmware's
#                       own first

# Every firmware of this board, with the engine or without, begins with the board's
# first code, feeds the watchdog by the board's one feeder and never writes the source of
# the slow clock.  SMLMICRO_BANGLEJS2_SEED_CLOCK leaves the clock to Nordic's driver as it
# ships, which does.  A rehearsal on the nRF52840 Dongle has the same code over that
# board's pads, and in three of its cases the seed is a fault of that code.
# SMLMICRO_BANGLEJS2_ON_DONGLE is the watch's own ready-made firmware there.
if(CONFIG_BOARD_BANGLEJS2 OR CONFIG_BOARD_BANGLEJS2_REHEARSAL)
	zephyr_library_named(smlmicro_banglejs2)
	zephyr_library_sources(glue/boards/banglejs2_start.c
	    glue/boards/banglejs2_feed.c)
	zephyr_include_directories(glue/boards)
	if(CONFIG_BOARD_BANGLEJS2_REHEARSAL)
		zephyr_compile_definitions(SMLM_BANGLEJS2_REHEARSAL)
	endif()
	if(SMLMICRO_BANGLEJS2_ON_DONGLE)
		zephyr_compile_definitions(SMLM_BANGLEJS2_ON_DONGLE)
	endif()
	if(CONFIG_REHEARSAL_SEED AND CONFIG_REHEARSAL_BUTTON)
		zephyr_library_compile_definitions(SMLM_BANGLEJS2_SEED_NO_BUTTON)
	elseif(CONFIG_REHEARSAL_SEED AND CONFIG_REHEARSAL_FLASH)
		zephyr_library_compile_definitions(SMLM_BANGLEJS2_SEED_LOWER_OPEN)
	elseif(CONFIG_REHEARSAL_SEED AND CONFIG_REHEARSAL_CLOCK)
		set(SMLMICRO_BANGLEJS2_SEED_CLOCK ON)
	endif()
	if(NOT SMLMICRO_BANGLEJS2_SEED_CLOCK)
		zephyr_library_sources(glue/boards/banglejs2_clock.c)
		set_property(SOURCE
		    ${ZEPHYR_HAL_NORDIC_MODULE_DIR}/nrfx/drivers/src/nrfx_clock_lfclk.c
		    TARGET_DIRECTORY nrfx APPEND PROPERTY COMPILE_OPTIONS
		    "-include;${CMAKE_CURRENT_LIST_DIR}/glue/boards/banglejs2_clock_driver.h")
	endif()
endif()

if(CONFIG_SMLMICRO)
	# What of the glue is the architecture's own: its sources, with the
	# directories of headers that they need, and beside the lists below the
	# options that it needs, those of which one is enough, and those that it
	# excludes.
	set(smlm_core ${CMAKE_CURRENT_SOURCE_DIR}/glue/${ARCH})
	if(NOT EXISTS ${smlm_core}/core.cmake)
		message(FATAL_ERROR "SML/M has no glue for the architecture "
		    "${ARCH}")
	endif()
	include(${smlm_core}/core.cmake)
	# The options that the port relies on.  One that a conflict or a
	# firmware's own configuration changed ends the build here, since
	# nothing later would show it.
	foreach(option IN ITEMS MULTITHREADING FPU FPU_SHARING REBOOT
	    TIMEOUT_64BIT TICKLESS_KERNEL USE_DT_CODE_PARTITION LISTS smlm_core_needs)
		if(NOT CONFIG_${option})
			message(FATAL_ERROR "SML/M needs CONFIG_${option}, "
			    "which the resolved configuration leaves off")
		endif()
	endforeach()
	set(found)
	foreach(option IN LISTS smlm_core_needs_one_of)
		if(CONFIG_${option})
			list(APPEND found ${option})
		endif()
	endforeach()
	if(smlm_core_needs_one_of AND NOT found)
		list(JOIN smlm_core_needs_one_of " or CONFIG_" names)
		message(FATAL_ERROR "SML/M needs CONFIG_${names}, and the "
		    "resolved configuration has none of them")
	endif()
	# Each breaks what the port rests on: another writer on the console, or
	# a thread as low as the engine's; a console that cannot be polled; a
	# walk of the faulted stack before the fault is recorded; a second core,
	# on which a handler could still run once the port is quiet; a clock that
	# stops in a long sleep; memory of a thread's stack that its size does not
	# show; and a list of every semaphore, in which one of an arena would stay.
	set(excluded LOG PRINTK BOOT_BANNER)
	if(CONFIG_SMLMICRO_CONSOLE)
		list(APPEND excluded UART_ASYNC_API)
	endif()
	foreach(option IN ITEMS EXCEPTION_STACK_TRACE SMP SYSTEM_CLOCK_SLOPPY_IDLE
	    THREAD_LOCAL_STORAGE OBJ_CORE LISTS excluded smlm_core_excludes)
		if(CONFIG_${option})
			message(FATAL_ERROR "SML/M needs CONFIG_${option} off, "
			    "which the resolved configuration turns on")
		endif()
	endforeach()

	zephyr_library_named(smlmicro_glue)
	zephyr_library_sources(glue/chance.c glue/clock.c glue/fatal.c glue/thread.c
	    ${smlm_core_sources})
	# A board whose slot is RAM has no range of flash but the firmware's, and the
	# ready-made firmware for a loader in ROM has none that Zephyr knows.
	if(NOT CONFIG_SMLMICRO_SLOT_IN_RAM AND NOT CONFIG_SMLMICRO_ROM_LOADER)
		zephyr_library_sources(glue/flash.c)
	endif()
	if(CONFIG_SMLMICRO_CONSOLE)
		if(NOT CONFIG_UART_CONSOLE)
			message(FATAL_ERROR "SML/M needs CONFIG_UART_CONSOLE, "
			    "which the resolved configuration leaves off")
		endif()
		zephyr_library_sources(glue/console.c)
	endif()
	if(CONFIG_PWM)
		zephyr_library_sources(glue/pwm.c)
	endif()
	if(CONFIG_SMLMICRO_READY)
		if(NOT SMLMICRO_SLOT_INCLUDE)
			message(FATAL_ERROR "SML/M's ready-made firmware needs "
			    "SMLMICRO_SLOT_INCLUDE, the directory of the generated "
			    "smlm_slot.h")
		endif()
		# The board's choices: the slot's memory with the watchdog's feeder, and
		# the console.  One that none of the sources makes leaves the firmware
		# unlinked.
		if(CONFIG_SMLMICRO_SLOT_IN_RAM)
			set(of_the_slot glue/boards/banglejs2_ready.c)
			zephyr_library_sources(${of_the_slot})
			zephyr_library_compile_definitions(SMLM_ZEPHYR_SLOT_IN_RAM)
		elseif(CONFIG_SMLMICRO_ROM_LOADER)
			set(of_the_slot glue/boards/esp32s3_ready.c)
			zephyr_library_sources(${of_the_slot})
			zephyr_library_compile_definitions(SMLM_ZEPHYR_ROM_LOADER)
			# The identity line begins the first segment of the boot image.  (An option
			# that zephyr_ld_options cannot try by itself it drops.)
			zephyr_link_libraries(-Wl,-T,${CMAKE_CURRENT_SOURCE_DIR}/glue/identity.ld)
			if(SMLMICRO_SEED_FEEDS_UNSEEN)
				set_property(SOURCE ${of_the_slot} APPEND PROPERTY
				    COMPILE_DEFINITIONS SMLM_ZEPHYR_SEED_FEEDS_UNSEEN)
			endif()
		else()
			zephyr_library_sources(glue/slot.c glue/watchdog.c)
			set(of_the_slot glue/slot.c)
		endif()
		if(CONFIG_SMLMICRO_READY_UART)
			zephyr_library_sources(glue/uart.c)
			list(APPEND of_the_slot glue/uart.c)
		elseif(CONFIG_SMLMICRO_READY_USB)
			zephyr_library_sources(glue/usb.c)
		endif()
		# The generated header is of the runtime's language, not Zephyr's.
		set_property(SOURCE ${of_the_slot} APPEND PROPERTY COMPILE_OPTIONS
		    -std=gnu2x)
		set_property(SOURCE ${of_the_slot} APPEND PROPERTY
		    INCLUDE_DIRECTORIES ${SMLMICRO_SLOT_INCLUDE})
		# The Dongle's delivered loader has RAM of its own at a restart.
		if(CONFIG_SOC_NRF52840 AND NOT CONFIG_SMLMICRO_SLOT_IN_RAM)
			zephyr_linker_sources(SECTIONS glue/mark.ld)
		endif()
	endif()
	if(CONFIG_SMLMICRO_PINS)
		zephyr_library_sources(glue/pins.c)
	endif()
	if(CONFIG_SMLMICRO_ANALOG OR CONFIG_SMLMICRO_TEMPERATURE OR CONFIG_SMLMICRO_TOUCH)
		# A wait by the clock could run out while a handler of the radio's
		# keeps the converter's or the sensor's out, and is too coarse for
		# the two steps of the clock that the timer of light waits.
		if(NOT CONFIG_SOC_FAMILY_NORDIC_NRF OR
		    NOT CONFIG_ARCH_HAS_CUSTOM_BUSY_WAIT)
			message(FATAL_ERROR "SML/M has analog inputs, the "
			    "chip's temperature, touch and light only where "
			    "k_busy_wait counts the processor's instructions")
		endif()
	endif()
	if(CONFIG_SMLMICRO_ANALOG)
		zephyr_library_sources(glue/analog.c)
	endif()
	if(CONFIG_SMLMICRO_VOLTAGES)
		zephyr_library_sources(glue/boards/nrf_saadc.c)
	endif()
	if(CONFIG_SMLMICRO_MICROPHONE)
		if(CONFIG_SOC_ESP32S3)
			zephyr_library_sources(glue/boards/esp32s3_microphone.c)
		else()
			zephyr_library_sources(glue/boards/nrf_microphone.c)
		endif()
	endif()
	if(CONFIG_SMLMICRO_TOUCH)
		zephyr_library_sources(glue/boards/nrf_rise.c glue/boards/nrf_touch.c)
		zephyr_library_include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../pins)
	endif()
	if(CONFIG_SMLMICRO_I2C)
		zephyr_library_sources(glue/i2c_alarm.c)
		if(CONFIG_SOC_ESP32S3)
			zephyr_library_sources(glue/boards/esp32s3_i2c.c)
		else()
			zephyr_library_sources(glue/boards/nrf_twim.c)
		endif()
	endif()
	if(CONFIG_SMLMICRO_SERIAL)
		zephyr_library_sources(glue/boards/nrf_uarte.c)
	endif()
	if(CONFIG_SMLMICRO_SPI)
		if(CONFIG_SOC_ESP32S3)
			zephyr_library_sources(glue/boards/esp32s3_spi.c)
		else()
			zephyr_library_sources(glue/boards/nrf_spim.c)
		endif()
	endif()
	if(CONFIG_SMLMICRO_SPEAKER)
		if(CONFIG_SOC_ESP32S3)
			zephyr_library_sources(glue/boards/esp32s3_i2s.c)
		else()
			zephyr_library_sources(glue/boards/nrf_lists.c)
		endif()
	endif()
	if(CONFIG_SMLMICRO_PULSES)
		zephyr_library_sources(glue/boards/nrf_recorder.c)
	endif()
	if(CONFIG_SMLMICRO_WAVES)
		zephyr_library_sources(glue/boards/nrf_waves.c)
	endif()
	if(CONFIG_SMLMICRO_BLUETOOTH)
		# A phone's calls are those of Zephyr's one plain advertiser and not of the
		# extended ones, which messages between boards have, under the board's
		# one address.  A phone connects, and finds a
		# table and a name that are made while the firmware runs, the characteristic that says that a table can
		# change, and the table's digest, for which one board's flash has no room and
		# another's RAM none beside messages.
		set(needed BROADCASTER HCI_VS PERIPHERAL DEVICE_NAME_DYNAMIC
		    GATT_SERVICE_CHANGED GATT_DYNAMIC_DB)
		if(NOT CONFIG_BOARD_BANGLEJS2 AND
		    NOT (CONFIG_SMLMICRO_MESSAGES AND CONFIG_SOC_NRF52833))
			list(APPEND needed GATT_CACHING)
		endif()
		# A longer packet is one and never a chain of them, and each that is heard is
		# told: the driver knows a repeat by its number, and a filter of Zephyr's would
		# keep a message from it that found no room before.
		set(excluded EXT_ADV OBSERVER)
		if(CONFIG_SMLMICRO_MESSAGES)
			list(APPEND needed EXT_ADV OBSERVER)
			set(excluded)
			if(CONFIG_BT_EXT_ADV_MAX_ADV_SET LESS 2 OR
			    CONFIG_BT_EXT_SCAN_BUF_SIZE LESS 150 OR
			    (CONFIG_BT_LL_SW_SPLIT AND
			    (CONFIG_BT_CTLR_ADV_DATA_LEN_MAX LESS 150 OR
			    CONFIG_BT_CTLR_ADV_DATA_LEN_MAX GREATER 191 OR
			    CONFIG_BT_CTLR_SCAN_DATA_LEN_MAX LESS 150)))
				message(FATAL_ERROR "SML/M's messages need two sets of "
				    "advertising and packets of 150 bytes, which are "
				    "CONFIG_BT_EXT_ADV_MAX_ADV_SET, "
				    "CONFIG_BT_EXT_SCAN_BUF_SIZE and, with Zephyr's own "
				    "controller, CONFIG_BT_CTLR_ADV_DATA_LEN_MAX and "
				    "CONFIG_BT_CTLR_SCAN_DATA_LEN_MAX")
			endif()
		endif()
		foreach(option IN LISTS needed)
			if(NOT CONFIG_BT_${option})
				message(FATAL_ERROR "SML/M's Bluetooth needs "
				    "CONFIG_BT_${option}, which the resolved "
				    "configuration leaves off")
			endif()
		endforeach()
		# With an identity from the settings the host's start would end before
		# it has one.  Nothing is paired and nothing kept of a phone, which
		# writes neither the name nor what the board looks like; and the board
		# connects to no other.
		foreach(option IN ITEMS SETTINGS SMP DEVICE_NAME_GATT_WRITABLE
		    DEVICE_APPEARANCE_GATT_WRITABLE CENTRAL LISTS excluded)
			if(CONFIG_BT_${option})
				message(FATAL_ERROR "SML/M's Bluetooth excludes "
				    "CONFIG_BT_${option}, which the resolved "
				    "configuration turns on")
			endif()
		endforeach()
		# A ready-made firmware leaves out two sorts of the checks of Zephyr's controller, each of
		# which would stop a board that nobody is near: of its own development,
		# and of an event prepared too late.
		foreach(option IN ITEMS DEBUG OVERHEAD_START)
			if(CONFIG_SMLMICRO_READY AND CONFIG_BT_LL_SW_SPLIT AND
			    CONFIG_BT_CTLR_ASSERT_${option})
				message(FATAL_ERROR "SML/M's Bluetooth excludes "
				    "CONFIG_BT_CTLR_ASSERT_${option}, which the "
				    "resolved configuration turns on")
			endif()
		endforeach()
		# The driver knows one phone at a time: Zephyr does not say whose a
		# changed subscription is.
		if(NOT CONFIG_BT_MAX_CONN EQUAL 1 OR
		    CONFIG_BT_DEVICE_NAME_MAX LESS 29)
			message(FATAL_ERROR "SML/M's Bluetooth needs "
			    "CONFIG_BT_MAX_CONN at 1 and CONFIG_BT_DEVICE_NAME_MAX "
			    "at 29 or more")
		endif()
		# A thread of this sort runs past a scheduler that is held.
		if(CONFIG_NUM_METAIRQ_PRIORITIES GREATER 0)
			message(FATAL_ERROR "SML/M's Bluetooth needs "
			    "CONFIG_NUM_METAIRQ_PRIORITIES to be 0")
		endif()
		zephyr_library_sources(glue/bluetooth.c)
		zephyr_library_include_directories(
		    ${CMAKE_CURRENT_SOURCE_DIR}/../bluetooth)
		if(CONFIG_SMLMICRO_MESSAGES)
			zephyr_library_sources(glue/messages.c glue/time_kept.c)
			if(CONFIG_XTENSA)
				zephyr_ld_options(-Wl,--wrap=z_get_next_switch_handle)
			endif()
		endif()
		if(SMLMICRO_SEED_CLOSES_AT_ONCE)
			set_property(SOURCE glue/bluetooth.c APPEND PROPERTY
			    COMPILE_DEFINITIONS SMLM_ZEPHYR_SEED_CLOSES_AT_ONCE)
		endif()
	endif()
	if(CONFIG_SMLMICRO_TEMPERATURE)
		zephyr_library_sources(glue/temperature.c)
	endif()
	# A Nordic chip's own oscillator is not good enough for the speeds of a line, and may run
	# faster than the rate that a line of the SPI bus states as its most.  Nor would the
	# times of a turn by it be within what a recorder of pulses owes.
	if(NOT CONFIG_SOC_ESP32S3 AND (CONFIG_SMLMICRO_TEMPERATURE OR
	    CONFIG_SMLMICRO_SERIAL OR CONFIG_SMLMICRO_SPI OR CONFIG_SMLMICRO_PULSES))
		zephyr_library_sources(glue/boards/nrf_crystal.c)
	endif()
	if(CONFIG_SOC_NRF54L15)
		if(NOT CONFIG_NRF_SYS_EVENT)
			message(FATAL_ERROR "SML/M needs CONFIG_NRF_SYS_EVENT "
			    "on the nRF54L15, which the resolved configuration "
			    "leaves off")
		endif()
		zephyr_library_sources(glue/boards/nrf54l15.c
		    glue/boards/nrf54l15_start.c)
		if(CONFIG_SMLMICRO_CHANCE)
			zephyr_library_sources(glue/boards/nrf54l15_chance.c)
		endif()
		zephyr_library_include_directories(${CMAKE_CURRENT_SOURCE_DIR}/nrf54l15)
	elseif(CONFIG_BOARD_BANGLEJS2)
		# Its other sources are above, beside the first code and with the slot.
		zephyr_library_sources(glue/boards/banglejs2_parts.c)
		zephyr_library_include_directories(${CMAKE_CURRENT_SOURCE_DIR}/banglejs2)
	elseif(CONFIG_SOC_NRF52840)
		zephyr_library_sources(glue/boards/nrf52840.c)
		zephyr_library_include_directories(
		    ${CMAKE_CURRENT_SOURCE_DIR}/nrf52840dongle)
	elseif(CONFIG_SOC_NRF52833)
		zephyr_library_sources(glue/boards/nrf52833.c)
		zephyr_library_include_directories(${CMAKE_CURRENT_SOURCE_DIR}/microbit)
	elseif(CONFIG_BOARD_MPS2_AN386)
		zephyr_library_sources(glue/boards/mps2_an386.c)
	elseif(CONFIG_SOC_ESP32S3)
		# A sleep stops the chip's USB device, and one pair of values for it
		# damages the chip.  The compare-and-swap does not work on the RAM outside
		# the chip.  Encrypted flash needs eFuses, and the second USB controller
		# would have the pads of the first.
		set(excluded PM PM_DEVICE POWEROFF ESP_SPIRAM ESP_FLASH_ENCRYPTION
		    UDC_DRIVER UHC_DRIVER)
		if(CONFIG_SMLMICRO_READY)
			# The slot changes in the loader alone, and the watchdog is the
			# board file's.
			list(APPEND excluded FLASH WATCHDOG)
		endif()
		foreach(option IN LISTS excluded)
			if(CONFIG_${option})
				message(FATAL_ERROR "SML/M needs CONFIG_${option} "
				    "off on the ESP32-S3, which the resolved "
				    "configuration turns on")
			endif()
		endforeach()
		zephyr_library_sources(glue/boards/esp32s3.c)
		if(CONFIG_SMLMICRO_BLUETOOTH)
			zephyr_library_sources(glue/boards/esp32s3_radio.c)
		endif()
		if(CONFIG_BOARD_TDECK)
			zephyr_library_include_directories(${CMAKE_CURRENT_SOURCE_DIR}/tdeck)
		endif()
	else()
		message(FATAL_ERROR "SML/M has no board file for "
		    "${CONFIG_SOC}")
	endif()
	# The start copies the kernel's region for code in RAM out of flash.  Where the
	# architecture's options ask for memory protection the kernel maps it to be
	# read and executed and not written.
	zephyr_linker_sources(RAMFUNC_SECTION glue/loop.ld)
	zephyr_linker_sources(SECTIONS glue/stack_sizes.ld)
	zephyr_library_include_directories(${CMAKE_CURRENT_SOURCE_DIR}
	    ${CMAKE_CURRENT_SOURCE_DIR}/glue ${smlm_core_includes})

	if(NOT SMLMICRO_ARCHIVES)
		message(FATAL_ERROR "Set SMLMICRO_ARCHIVES to the runtime's "
		    "archives for this core")
	endif()
	set(previous smlmicro_glue)
	foreach(archive IN LISTS SMLMICRO_ARCHIVES)
		if(NOT EXISTS ${archive})
			message(FATAL_ERROR "SMLMICRO_ARCHIVES names ${archive}, "
			    "which does not exist")
		endif()
		get_filename_component(name ${archive} NAME_WE)
		add_library(${name} STATIC IMPORTED GLOBAL)
		set_target_properties(${name} PROPERTIES
		    IMPORTED_LOCATION ${archive})
		# The firmware is linked anew when an archive changes.
		set_property(GLOBAL APPEND PROPERTY GLOBAL_LINK_DEPENDS ${archive})
		target_link_libraries(${previous} INTERFACE ${name})
		zephyr_link_libraries(${name})
		set(previous ${name})
	endforeach()
endif()
