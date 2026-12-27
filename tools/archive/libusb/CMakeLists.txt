# SPDX-License-Identifier: BSD-2-Clause
#
# libusb for macOS, from the sources that the archive carries: the shared library
# lib/libusb-1.0.0.dylib that the archive's picotool loads.  A person who wants
# another libusb builds it with this file, or in any other way, and puts it there.
#
#   cmake -S DIRECTORY-OF-THIS-FILE -B BUILD [-DLIBUSB_SOURCE=DIRECTORY]
#   cmake --build BUILD
#
# LIBUSB_SOURCE is a source tree of libusb, by default the directory of this file.
cmake_minimum_required(VERSION 3.20)
project(libusb LANGUAGES C)

if(NOT APPLE)
	message(FATAL_ERROR "This builds libusb for macOS alone.")
endif()

set(LIBUSB_SOURCE ${CMAKE_CURRENT_SOURCE_DIR} CACHE PATH "a source tree of libusb")

add_library(usb-1.0 SHARED)
foreach(source IN ITEMS core.c descriptor.c hotplug.c io.c strerror.c sync.c
    os/darwin_usb.c os/events_posix.c os/threads_posix.c)
	target_sources(usb-1.0 PRIVATE ${LIBUSB_SOURCE}/libusb/${source})
endforeach()
target_include_directories(usb-1.0 PRIVATE ${LIBUSB_SOURCE}/Xcode
    PUBLIC ${LIBUSB_SOURCE}/libusb)
target_compile_options(usb-1.0 PRIVATE -std=gnu11 -fvisibility=hidden)
target_link_libraries(usb-1.0 PRIVATE "-framework IOKit"
    "-framework CoreFoundation" "-framework Security")
# The name by which picotool asks for it, whose own path says where @rpath is.
# The version numbers are those of libusb's own build of 1.0.
set_target_properties(usb-1.0 PROPERTIES OUTPUT_NAME usb-1.0.0
    INSTALL_NAME_DIR "@rpath" BUILD_WITH_INSTALL_NAME_DIR ON
    LINK_FLAGS "-Wl,-compatibility_version,7 -Wl,-current_version,7")
