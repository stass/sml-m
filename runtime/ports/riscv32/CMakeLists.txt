# SPDX-License-Identifier: BSD-2-Clause
#
# The tests of the Hazard3 on an emulated machine: the runtime archive as the
# core's directory builds and checks it (hazard3/core.cmake), and firmware for
# QEMU's virt machine that runs the ports' shared tests, over each strategy.
# Configured by the top-level Makefile's check-riscv32 with toolchain.cmake and
# SMLM_PORT=riscv32.  QEMU tests architecture, never timing; it has no model of the
# chip; and it carries out a load or a store that is not aligned, on which the core
# faults.

include(${PROJECT_SOURCE_DIR}/ports/${SMLM_CORE}/core.cmake)

find_program(SMLM_LLD NAMES ld.lld REQUIRED)
find_program(SMLM_QEMU NAMES qemu-system-riscv32 REQUIRED)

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
include(${PROJECT_SOURCE_DIR}/ports/arm-m/qualify_float_helpers.cmake)
include(${PROJECT_SOURCE_DIR}/ports/arm-m/stack_bound.cmake)
set(shared ${PROJECT_SOURCE_DIR}/ports/arm-m)
set(shared_test port_test_virt.c ${shared}/port_test.c)

# The machine: one core of the instruction set that the compiler is given, with a
# protection unit of the size and the grain that the Hazard3 has in the RP2350,
# entered where the firmware is loaded.
list(TRANSFORM SMLM_CORE_EXTENSIONS APPEND =on OUTPUT_VARIABLE extensions)
list(JOIN extensions "," extensions)
set(cpu "rv32i,m=on,a=on,${extensions},mmu=off")
string(APPEND cpu ",pmp=on,num-pmp-regions=8,pmp-granularity=32")
set(machine --qemu ${SMLM_QEMU} --machine virt --argument=-cpu
    --argument=${cpu} --argument=-bios --argument=none)

# The stacks of a firmware, for the stack bound.
set(smlm_virt_stacks MCPU ${SMLM_CORE_MCPU} VECTORS smlm_virt_vector
    CODE .text STACK smlm_virt_stack_limit,smlm_virt_stack_top
    SWITCH smlm_virt_exception,smlm_virt_stack_top,smlm_virt_trap_stack_top)

# One firmware over the port and the runtime as strategy builds it.  The link
# takes nothing implicitly, and the linker script asserts the runtime's writable
# sections empty.
function(smlm_virt_link name strategy)
	add_executable(${name} startup.c clock.c ${SMLM_CORE_SOURCES} ${ARGN})
	target_compile_options(${name} PRIVATE ${SMLM_FREESTANDING})
	target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
	    ${PROJECT_SOURCE_DIR}/ports/${SMLM_CORE} ${shared}
	    ${smlm_scripted} ${smlm_float_step_dir}
	    ${PROJECT_SOURCE_DIR}/src)
	set(runtime smlmicro)
	if(NOT strategy STREQUAL SMLM_DISPATCH)
		set(runtime smlmicro_${strategy})
	endif()
	target_link_libraries(${name} PRIVATE ${runtime} smlm_trace_readers
	    smlm_run_lines smlm_tables smlm_hazard3_builtins)
	target_link_options(${name} PRIVATE -nostdlib --ld-path=${SMLM_LLD}
	    -Wl,-T,${CMAKE_CURRENT_SOURCE_DIR}/virt.ld -Wl,--gc-sections
	    -Wl,-Map,$<TARGET_FILE:${name}>.map)
	set_target_properties(${name} PROPERTIES SUFFIX .elf
	    LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/virt.ld)
	set(SMLM_VIRT_RUNTIME ${runtime} PARENT_SCOPE)
endfunction()

# The same, with its stacks held against their bound.
function(smlm_virt_firmware name strategy)
	smlm_virt_link(${name} ${strategy} ${ARGN})
	smlm_stack_bound(${name} ${smlm_virt_stacks} IR ${SMLM_VIRT_RUNTIME}
	    smlm_run_lines smlm_trace_readers ${name})
endfunction()

# The firmware's test: its run under QEMU must end with the status given, and
# a run that is to fail also with the text of its own failure, since a machine
# that does not start fails too.
function(smlm_virt_test name status)
	set(text)
	if(ARGC GREATER 2)
		set(text --expect-text "${ARGV2}")
	endif()
	add_test(NAME qemu_${name} COMMAND ${SMLM_RUBY}
	    ${PROJECT_SOURCE_DIR}/ports/an547/qemu_run.rb ${machine}
	    --timeout 60 --expect-status ${status} ${text}
	    --log ${CMAKE_CURRENT_BINARY_DIR}/${name}.log
	    $<TARGET_FILE:${name}>)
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

# The qualification of the core's floating-point helpers, each applied to its
# vectors as a firmware links it; and the seed, helpers that flush subnormals.
smlm_float_helper_vectors(vectors_dir)
foreach(case IN ITEMS float_helpers float_helpers_seed_flush)
	smlm_virt_firmware(virt_${case} ${SMLM_DISPATCH} test_float_helpers.c
	    ${shared}/qualify_float_helpers.c
	    ${vectors_dir}/smlm_float_helper_vectors.h)
	target_include_directories(virt_${case} PRIVATE ${vectors_dir})
endforeach()
target_compile_definitions(virt_float_helpers_seed_flush PRIVATE
    SMLM_QUALIFY_SEED_FLUSH)
smlm_virt_test(virt_float_helpers 0)
smlm_virt_test(virt_float_helpers_seed_flush 1 "mismatch __")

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
# range closed to other modes alone, below which the firmware writes.  Neither has a
# bound, since what overruns is a recursion.
smlm_virt_link(virt_stack ${SMLM_DISPATCH} test_stack.c)
smlm_virt_test(virt_stack 3 "fault: cause 00000007 at [0-9a-f]+ value 808f")
smlm_virt_link(virt_stack_seed_unlocked_guard ${SMLM_DISPATCH} test_stack.c)
target_compile_definitions(virt_stack_seed_unlocked_guard PRIVATE
    SMLM_HAZARD3_SEED_UNLOCKED_GUARD)
smlm_virt_test(virt_stack_seed_unlocked_guard 1
    "stack: written below its end")

# The region that reset closed, as the core gives it back, is told from every other;
# and the seeds, a region at another place and one of half the size.
smlm_virt_firmware(virt_guard ${SMLM_DISPATCH} test_guard.c)
smlm_virt_test(virt_guard 0)
foreach(seed IN ITEMS elsewhere half)
	string(TOUPPER ${seed} definition)
	smlm_virt_firmware(virt_guard_seed_${seed} ${SMLM_DISPATCH} test_guard.c)
	target_compile_definitions(virt_guard_seed_${seed} PRIVATE
	    SMLM_HAZARD3_SEED_GUARD_${definition})
	smlm_virt_test(virt_guard_seed_${seed} 1 "guard: another region")
endforeach()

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

# The stack bound's reader of this core's code, over small firmwares whose bound is
# known, and with one fault each, which is refused for its own reason.  One of a
# source file, which begins at entry, the bound's arguments behind what its text must
# say.
function(smlm_riscv32_seed source entry seed expected)
	set(name riscv32_${source}_${seed})
	set(elf ${CMAKE_CURRENT_BINARY_DIR}/${name}.elf)
	add_custom_command(OUTPUT ${elf}
	    COMMAND ${CMAKE_C_COMPILER} --target=${CMAKE_C_COMPILER_TARGET}
	        ${SMLM_DEVICE_FLAGS} -DSMLM_SEED_${seed} -c ${CMAKE_CURRENT_SOURCE_DIR}/${source}.S
	        -o ${elf}.o
	    COMMAND ${SMLM_LLD} --entry=${entry} --emit-relocs
	        -T ${CMAKE_CURRENT_SOURCE_DIR}/seed_code.ld ${elf}.o -o ${elf}
	    DEPENDS ${source}.S ${PROJECT_SOURCE_DIR}/ports/${SMLM_CORE}/trap.S
	        seed_code.ld VERBATIM)
	add_custom_target(${name} ALL DEPENDS ${elf})
	add_test(NAME ${name} COMMAND ${SMLM_RUBY} ${shared}/stack_bound.rb
	    --objdump ${SMLM_OBJDUMP} --nm ${SMLM_NM} --mcpu ${SMLM_CORE_MCPU}
	    --stack stack_limit,stack_top ${ARGN}
	    --targets ${CMAKE_CURRENT_SOURCE_DIR}/seed_code_targets.txt ${elf})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "${expected}")
endfunction()

# The calls, jumps, addresses and frames of code (seed_code.S).
set(alone_taken "undeclared_target: the address of alone is taken")
foreach(row IN ITEMS "none|main stack: bound 5120 bytes.*stack: bound 48 bytes"
    "far_recursion|recursion: .*far, start"
    "short_record|misread_frame: worker: its code takes 48 bytes"
    "variable_frame|unknown_stack_write: worker: sub sp, sp, a0"
    "held_in_data|${alone_taken}" "made_high|${alone_taken}"
    "made_near|${alone_taken}"
    "pointer_call|undeclared_indirect: worker calls or jumps"
    "pointer_jump|undeclared_indirect: deep calls or jumps"
    "held_pointer|unbalanced_stack: leaf: jr a5"
    "held_jump|unbalanced_stack: leaf: j"
    "biased_table|the main stack holds 8192 bytes, below its bound of 9184"
    "far_field|the main stack holds 8192 bytes, below its bound of 9184"
    "joined_pointer|undeclared_indirect: worker calls or jumps"
    "nested|nested_handler: .* > leaf" "nested_register|nested_handler: .* > leaf"
    "trap_return|undecoded_code: leaf: csrw mepc"
    "returns_elsewhere|return_elsewhere: leaf"
    "returns_stored|return_elsewhere: leaf" "returns_pushed|return_elsewhere: leaf"
    "returns_behind|return_elsewhere: leaf"
    "returns_from_trap|wrong_return: leaf" "returns_from_call|wrong_return: interrupt"
    "returns_by_table|wrong_return: interrupt ends a handler and leaves"
    "leaves_by_table|wrong_return: exception: jr a5"
    "returns_on_own|wrong_return: alone returns by ret from"
    "returns_unsaved|return_elsewhere: leaf"
    "called_handler|wrong_return: interrupt is a handler and is called"
    "below_stack|unbalanced_stack: leaf: sw a0"
    "other_link|undecoded_code: worker: jal t0"
    "breakpoint|the main stack holds 8192 bytes, below its bound of 9216"
    "pops_more|unbalanced_stack: leaf" "growing|unbounded_frame: worker"
    "runs_on|runs_on: interrupt: it ends with addi"
    "word_in_code|undecoded_code: worker"
    "wrong_stack|misplaced_stack: exception sets"
    "no_stack|misplaced_stack: exception sets no stack pointer"
    "one_way_stack|unknown_stack_write: exception"
    "shared_stack|exception_stack: exception"
    "late_stack|unknown_stack_write: exception"
    "inside|branch_into_function: worker"
    "made_within|unseen_address: worker" "named_place|names code by place"
    "stray_code|unowned_code: j .* lies in no function"
    "short_table|the table of traps traps has fewer than 12 jumps"
    "global_pointer|the image defines __global_pointer"
    "runs_once|running_from_flash: far lies in .once.*: start > far")
	string(REGEX REPLACE "\\|.*$" "" seed "${row}")
	string(REGEX REPLACE "^[^|]*\\|" "" expected "${row}")
	# What the code that runs once is held against: worker reaches none of it, and
	# start, which the last seed names as running, does.
	set(running worker)
	set(stack_of_exception --switch exception,stack_top,trap_stack_top)
	if(seed STREQUAL shared_stack)
		set(stack_of_exception)
	endif()
	if(seed STREQUAL runs_once)
		set(running start)
	endif()
	smlm_riscv32_seed(seed_code reset ${seed} "${expected}" --code .text,.once
	    --vectors traps ${stack_of_exception} --once .once --running ${running})
endforeach()

# The interrupts' entry that lets a higher priority in (seed_entry.S).
set(lets_in "nested_handler: a handler may let .*smlm_hazard3_interrupt > later")
foreach(row IN ITEMS "none|main stack: bound 352 bytes"
    "apart|main stack: bound 480 bytes" "shared|main stack: bound 688 bytes"
    "table_at_page|main stack: bound 352 bytes"
    "left_open|other_entry: .* where the entry's form has csrci mstatus, 0x8"
    "undecoded|undecoded_code: smlm_hazard3_interrupt: nothing is decoded"
    "entered|wrong_return: start goes on to a handler and is none"
    "line_untested|other_entry: .* where the entry's form has bltz a0"
    "state_unread|other_entry: .* where the entry's form has csrr s0, mepc"
    "other_table|other_entry: .* where the entry's form has addi a1"
    "handler_unmasks|main stack: bound 352 bytes"
    "exception_unmasks|nested_handler: .*: smlm_hazard3_exception > halt"
    "handler_lowers|${lets_in}"
    "handler_raises|${lets_in}" "handler_returns|undecoded_code: later: csrc mepc"
    "handler_missing|the table of handlers holds 0x0, which is no function's")
	string(REGEX REPLACE "\\|.*$" "" seed "${row}")
	string(REGEX REPLACE "^[^|]*\\|" "" expected "${row}")
	set(table handlers)
	if(seed STREQUAL other_table)
		set(table others)
	endif()
	smlm_riscv32_seed(seed_entry smlm_hazard3_reset ${seed} "${expected}"
	    --code .text
	    --vectors smlm_hazard3_traps --priorities priorities
	    --interrupts smlm_hazard3_interrupt,${table})
endforeach()

# The bound's seeds that every core has: of its rules (arm-m/seed_stack.c), and of
# the dispatch (arm-m/seed_steps.c), whose unplanted firmware is accepted.  Each is
# built only by its test.  A goto to an address from elsewhere reads as a call
# through a pointer here, since inline assembly makes it.
function(smlm_virt_seed source seed expected)
	set(name virt_${source}_${seed})
	string(TOUPPER ${source} define)
	smlm_virt_link(${name} ${SMLM_DISPATCH} seed_main.c
	    ${shared}/seed_stack_unrecorded.c ${shared}/${source}.c)
	target_compile_definitions(${name} PRIVATE SMLM_${define}_${seed}
	    SMLM_SEED_CODE_SECTION=".text.seed")
	smlm_stack_bound(${name} ${smlm_virt_stacks}
	    IR ${SMLM_VIRT_RUNTIME} smlm_run_lines ${name} SEED)
	set_target_properties(${name} ${name}_stack PROPERTIES EXCLUDE_FROM_ALL ON)
	add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR}
	    --target ${name}_stack)
	if(expected)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "stack bound: ${expected}")
	endif()
endfunction()
smlm_virt_seed(seed_stack recursion "recursion: ")
smlm_virt_seed(seed_stack undeclared_indirect "undeclared_indirect: ")
smlm_virt_seed(seed_stack undeclared_target "undeclared_target: ")
smlm_virt_seed(seed_stack stack_below_bound "stack_below_bound: ")
smlm_virt_seed(seed_stack code_in_data "unnamed_code: ")
smlm_virt_seed(seed_stack data_in_code "data_in_code: ")
set(add_taken "undeclared_target: the address of step_add is taken at")
set(add_calls "undeclared_indirect: step_add calls or jumps")
smlm_virt_seed(seed_steps none "")
smlm_virt_seed(seed_steps kept_frame "recursion: .*step_add, step_sub")
smlm_virt_seed(seed_steps unmarked "unproven_tail_cycle: .*step_add, step_sub")
smlm_virt_seed(seed_steps held_elsewhere
    "undeclared_target: the address of step_halt is taken at")
smlm_virt_seed(seed_steps entry_read "${add_taken}")
smlm_virt_seed(seed_steps large_frame "stack_below_bound: the main stack")
smlm_virt_seed(seed_steps writable_table "${add_calls}")
smlm_virt_seed(seed_steps altered_table "${add_calls}")
smlm_virt_seed(seed_steps kept_table "${add_taken}")
smlm_virt_seed(seed_steps assembly_table "${add_taken}")
smlm_virt_seed(seed_steps declared_step
    "undeclared_indirect: step_declared calls or jumps")
smlm_virt_seed(seed_steps aliased_step "${add_calls}")
smlm_virt_seed(seed_steps branched_step "${add_calls}")
smlm_virt_seed(seed_steps unknown_call "${add_taken}")
smlm_virt_seed(seed_steps goto_anywhere
    "undeclared_indirect: seed_jump calls or jumps")
smlm_virt_seed(seed_steps label_held "label_without_goto: .* inside seed_place,")

# The code that nothing running reaches, as a port's link is given it to leave in
# flash (arm-m/once_code.rb): the loader's, and none of the engine's loop.
smlm_once_code(virt_app_${SMLM_DISPATCH} MCPU ${SMLM_CORE_MCPU} VECTORS smlm_virt_vector
    CODE .text RUNNING smlm_run
    WRITE ${CMAKE_CURRENT_BINARY_DIR}/once.txt
    WRITE_CONSTANTS ${CMAKE_CURRENT_BINARY_DIR}/once_constants.txt)
add_custom_target(virt_once ALL DEPENDS virt_app_${SMLM_DISPATCH}_once)
add_test(NAME virt_once COMMAND ${CMAKE_COMMAND} -E cat
    ${CMAKE_CURRENT_BINARY_DIR}/once.txt)
set_tests_properties(virt_once PROPERTIES
    PASS_REGULAR_EXPRESSION "loader.c.obj\\(.text.smlm_load"
    FAIL_REGULAR_EXPRESSION "text.goto_call;text.smlm_sched_run;text.smlm_run\\)")
