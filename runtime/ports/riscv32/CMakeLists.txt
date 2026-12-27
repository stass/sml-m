# SPDX-License-Identifier: BSD-2-Clause
#
# The build for a 32-bit RISC-V core, which is a core's and no board's: the
# runtime archive under each dispatch strategy with the link check on each, and
# firmware for QEMU's virt machine that runs the ports' shared tests, over each
# strategy.  Configured by the top-level Makefile's check-riscv32 with
# toolchain.cmake and SMLM_PORT=riscv32.  QEMU tests architecture, never timing;
# and it carries out a load or a store that is not aligned, on which the core
# that toolchain.cmake names faults.

if(NOT SMLM_CORE_SQRT STREQUAL none OR NOT SMLM_NO_BORROW_FLAG
    OR SMLM_PORT_SHARED_WORDS)
	message(FATAL_ERROR "This core has no square root instruction and no "
	    "borrow flag, and has atomic instructions: configure with "
	    "ports/riscv32/toolchain.cmake, which sets SMLM_CORE_SQRT to none "
	    "and SMLM_NO_BORROW_FLAG, and not SMLM_PORT_SHARED_WORDS")
endif()
if(NOT smlm_dispatch_offered STREQUAL "switch;goto;tail")
	message(FATAL_ERROR "${CMAKE_C_COMPILER} builds the dispatch strategies "
	    "${smlm_dispatch_offered} for this core, where all three are expected")
endif()

find_program(SMLM_LLD NAMES ld.lld REQUIRED)
find_program(SMLM_QEMU NAMES qemu-system-riscv32 REQUIRED)

# The floating-point helpers this archive references, which the link check admits
# and no other.
set(SMLM_HELPERS_UNQUALIFIED ON)
set(SMLM_FLOAT_HELPERS ${CMAKE_CURRENT_SOURCE_DIR}/float_helpers.txt)
set(SMLM_SANITIZE OFF)
include(${PROJECT_SOURCE_DIR}/test/link_check.cmake)

# The helper routines that the archive leaves to a firmware's link, from the
# source of compiler-rt's builtins, whose code for this core is the portable C.
set(SMLM_BUILTINS "" CACHE PATH
    "The builtins of LLVM's source: compiler-rt/lib/builtins")
if(NOT EXISTS "${SMLM_BUILTINS}/adddf3.c")
	message(FATAL_ERROR "The firmware links the helper routines that it "
	    "compiles from LLVM's source: set SMLM_BUILTINS to its "
	    "compiler-rt/lib/builtins (make fetch-riscv32 fetches it)")
endif()
add_library(smlm_virt_builtins STATIC)
foreach(source IN ITEMS adddf3 addsf3 comparedf2 comparesf2 divdf3 divdi3 divsf3
    extendsfdf2 fixdfsi fixsfsi floatsidf floatsisf fp_mode moddi3 muldf3 mulsf3
    subdf3 subsf3 truncdfsf2 udivdi3 udivmoddi4 umoddi3)
	target_sources(smlm_virt_builtins PRIVATE ${SMLM_BUILTINS}/${source}.c)
endforeach()
# Outside code: neither the runtime's warnings nor its language.
set_property(TARGET smlm_virt_builtins PROPERTY COMPILE_OPTIONS
    -ffreestanding -ffunction-sections -w)

set(SMLM_APP_IMAGES "" CACHE FILEPATH
    "The app test's programs, app_images.c as app_images.rb wrote it")
set(SMLM_HOST_SMLM "" CACHE FILEPATH "smlm built for this host")
if(NOT EXISTS "${SMLM_APP_IMAGES}" OR NOT EXISTS "${SMLM_HOST_SMLM}")
	message(FATAL_ERROR "The tests load compiled programs and compare with "
	    "smlm on this host: set SMLM_APP_IMAGES and SMLM_HOST_SMLM (make "
	    "check C=riscv32 builds both)")
endif()

include(${PROJECT_SOURCE_DIR}/ports/scripted/schedules.cmake)
include(${PROJECT_SOURCE_DIR}/ports/arm-m/float_steps.cmake)
set(shared ${PROJECT_SOURCE_DIR}/ports/arm-m)
set(shared_test port_test_virt.c ${shared}/port_test.c)

# The machine: one core of the instruction set that toolchain.cmake names, with
# a protection unit of the size and the grain that it has there, entered where
# the firmware is loaded.
set(cpu rv32i m=on a=on zicsr=on zifencei=on zba=on zbb=on zbs=on zbkb=on zca=on
    zcb=on zcmp=on mmu=off pmp=on num-pmp-regions=8 pmp-granularity=32)
list(JOIN cpu "," cpu)
set(machine --qemu ${SMLM_QEMU} --machine virt --argument=-cpu
    --argument=${cpu} --argument=-bios --argument=none)

# One firmware over the port and the runtime as strategy builds it.  The link
# takes nothing implicitly, and the linker script asserts the runtime's writable
# sections empty.
function(smlm_virt_firmware name strategy)
	add_executable(${name} startup.c clock.c memory.c ${ARGN})
	target_compile_options(${name} PRIVATE ${SMLM_FREESTANDING})
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
	    ${shared} ${smlm_scripted} ${smlm_float_step_dir}
	    ${PROJECT_SOURCE_DIR}/src)
	set(runtime smlmicro)
	if(NOT strategy STREQUAL SMLM_DISPATCH)
		set(runtime smlmicro_${strategy})
	endif()
	target_link_libraries(${name} PRIVATE ${runtime} smlm_trace_readers
	    smlm_run_lines smlm_tables smlm_virt_builtins)
	target_link_options(${name} PRIVATE -nostdlib --ld-path=${SMLM_LLD}
	    -Wl,-T,${CMAKE_CURRENT_SOURCE_DIR}/virt.ld -Wl,--gc-sections
	    -Wl,-Map,$<TARGET_FILE:${name}>.map)
	set_target_properties(${name} PROPERTIES SUFFIX .elf
	    LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/virt.ld)
endfunction()

# The firmware's test: its run under QEMU must end with the status given, and
# a run that is to fail also with the text of its own failure, since a machine
# that does not start fails too.
function(smlm_virt_test name status)
	add_test(NAME qemu_${name} COMMAND ${SMLM_RUBY}
	    ${PROJECT_SOURCE_DIR}/ports/an547/qemu_run.rb ${machine}
	    --timeout 60 --expect-status ${status}
	    --log ${CMAKE_CURRENT_BINARY_DIR}/${name}.log
	    $<TARGET_FILE:${name}>)
	if(ARGC GREATER 2)
		set_tests_properties(qemu_${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "${ARGV2}")
	endif()
endfunction()

foreach(strategy IN LISTS smlm_dispatch_offered)
	smlm_virt_firmware(virt_app_${strategy} ${strategy} ${shared_test}
	    ${shared}/test_app.c ${SMLM_APP_IMAGES})
	smlm_virt_firmware(virt_float_steps_${strategy} ${strategy}
	    ${shared_test} ${smlm_float_step_sources})
	smlm_virt_test(virt_app_${strategy} 0)
	smlm_virt_test(virt_float_steps_${strategy} 0)
endforeach()
foreach(case IN ITEMS loop post)
	smlm_virt_firmware(virt_${case} ${SMLM_DISPATCH} ${shared_test}
	    ${shared}/test_${case}.c)
	smlm_virt_test(virt_${case} 0)
endforeach()

# An alarm stops a run in the middle of a turn; and the seed, an alarm that is
# never set.  The machine's clock counts instructions here: a turn is some
# microseconds of the host's, which can deliver an interrupt later than that.
set(machine_by_time ${machine})
list(APPEND machine --argument=-icount
    --argument=shift=0,sleep=off,align=off)
smlm_virt_firmware(virt_alarm ${SMLM_DISPATCH} ${shared_test} test_alarm.c
    ${SMLM_APP_IMAGES})
smlm_virt_test(virt_alarm 0)
smlm_virt_firmware(virt_alarm_seed_no_alarm ${SMLM_DISPATCH} ${shared_test}
    test_alarm.c ${SMLM_APP_IMAGES})
target_compile_definitions(virt_alarm_seed_no_alarm PRIVATE
    SMLM_VIRT_SEED_NO_ALARM)
smlm_virt_test(virt_alarm_seed_no_alarm 1 "alarm: stopped runs 00000000")
set(machine ${machine_by_time})

# What overruns the stack faults in the closed range below it; and the seed, a
# range closed to other modes alone, below which the firmware writes.
smlm_virt_firmware(virt_stack ${SMLM_DISPATCH} test_stack.c)
smlm_virt_test(virt_stack 3 "fault: cause 00000007 at [0-9a-f]+ value 808f")
smlm_virt_firmware(virt_stack_seed_unlocked_guard ${SMLM_DISPATCH} test_stack.c)
target_compile_definitions(virt_stack_seed_unlocked_guard PRIVATE
    SMLM_VIRT_SEED_UNLOCKED_GUARD)
smlm_virt_test(virt_stack_seed_unlocked_guard 1
    "stack: written below its end")

# The scripted mode: one firmware for each schedule, whose trace is byte for byte
# the one that smlm writes of the same schedule on this host.  The statuses are
# the firmware's (scripted.h) and smlm's (tools/smlm/host_loop.h).
function(smlm_virt_script name status smlm_status)
	set(schedule ${smlm_scripted}/schedules/${name}.sched)
	smlm_virt_firmware(virt_script_${name} ${SMLM_DISPATCH} test_script.c
	    ${smlm_scripted}/scripted.c)
	target_compile_definitions(virt_script_${name} PRIVATE
	    SMLM_VIRT_SCHEDULE="${schedule}")
	add_test(NAME qemu_virt_script_${name} COMMAND ${SMLM_RUBY}
	    ${PROJECT_SOURCE_DIR}/ports/an547/script_check.rb ${machine}
	    --timeout 60 --smlm ${SMLM_HOST_SMLM} --schedule ${schedule}
	    --log ${CMAKE_CURRENT_BINARY_DIR}/virt_script_${name}.log
	    --expect-status ${status} --expect-smlm-status ${smlm_status}
	    $<TARGET_FILE:virt_script_${name}>)
endfunction()
smlm_virt_script(follow 0 0)
smlm_virt_script(malformed 2 118)
smlm_virt_script(ring_full 2 118)
smlm_virt_script(diverge 4 120)
smlm_virt_script(load 2 118)
