# SPDX-License-Identifier: BSD-2-Clause
#
# The libraries that Espressif gives without their source, for a firmware with the chip's
# radio; to be included before Zephyr is found.  The module of Espressif's chips names each
# as a target with a file in its own tree, and leaves a target alone that is there.  So these
# are the pinned files of SMLMICRO_VENDOR_LIBRARIES, each a NAME=FILE, and the four for
# Wi-Fi, which the module names with every radio, are nothing.
foreach(pair IN LISTS SMLMICRO_VENDOR_LIBRARIES)
	string(REGEX MATCH "^([^=]+)=(.+)$" matched "${pair}")
	if(NOT matched)
		message(FATAL_ERROR "SMLMICRO_VENDOR_LIBRARIES has \"${pair}\", which is no NAME=FILE")
	endif()
	add_library(esp_blob_${CMAKE_MATCH_1} STATIC IMPORTED GLOBAL)
	set_target_properties(esp_blob_${CMAKE_MATCH_1} PROPERTIES IMPORTED_LOCATION ${CMAKE_MATCH_2})
endforeach()
if(SMLMICRO_VENDOR_LIBRARIES)
	foreach(name IN ITEMS net80211 espnow core pp)
		add_library(esp_blob_${name} INTERFACE IMPORTED GLOBAL)
	endforeach()
endif()
