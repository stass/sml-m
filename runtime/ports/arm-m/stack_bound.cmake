# SPDX-License-Identifier: BSD-2-Clause
#
# The whole-program stack bound (stack_bound.rb) of a firmware:
# a build step over the linked ELF that writes <firmware>.stack, the bound
# of each stack, and fails the build on any refusal, a stack configured
# below its bound included.  The report is written only when the check
# passes, so a refused firmware is checked again by the next build.
#
# The evidence of the musttail calls, and of the constant tables whose
# functions a call reaches, is the optimized IR of the sources that make
# them, compiled with their target's own options and definitions
# (smlm_stack_ir): the runtime archive the firmware links, whose definitions
# name its dispatch strategy.  A cycle the IR does not show as musttail calls
# is refused.

get_filename_component(smlm_compiler_dir ${CMAKE_C_COMPILER} DIRECTORY)
find_program(SMLM_OBJDUMP NAMES llvm-objdump HINTS ${smlm_compiler_dir}
    REQUIRED)
find_program(SMLM_NM NAMES llvm-nm HINTS ${smlm_compiler_dir} REQUIRED)
set(smlm_stack_bound_dir ${CMAKE_CURRENT_LIST_DIR})

# Defines <target>_stack_ir, the sources of target as text IR, once.
function(smlm_stack_ir target)
	if(TARGET ${target}_stack_ir)
		return()
	endif()
	get_target_property(sources ${target} SOURCES)
	add_library(${target}_stack_ir OBJECT EXCLUDE_FROM_ALL ${sources})
	# -S after the build rule's -c makes the object text IR; the -c it
	# overrides is the one argument left unused.
	target_compile_options(${target}_stack_ir PRIVATE
	    $<TARGET_PROPERTY:${target},COMPILE_OPTIONS>
	    -S -emit-llvm -Wno-unused-command-line-argument)
	target_compile_definitions(${target}_stack_ir PRIVATE
	    $<TARGET_PROPERTY:${target},COMPILE_DEFINITIONS>)
	target_include_directories(${target}_stack_ir PRIVATE
	    $<TARGET_PROPERTY:${target},INCLUDE_DIRECTORIES>)
	target_link_libraries(${target}_stack_ir PRIVATE smlm_tables)
	smlm_follow_profiles(${target}_stack_ir)
endfunction()

# Sets out to the arguments that tell a script over the stack bound's graph what
# the ELF of a firmware is, from the arg_ variables of the caller.
macro(smlm_firmware_arguments out)
	set(${out} --objdump ${SMLM_OBJDUMP} --nm ${SMLM_NM} --mcpu ${arg_MCPU}
	    --vectors ${arg_VECTORS} --code ${arg_CODE}
	    --targets ${smlm_stack_bound_dir}/stack_targets.txt)
	if(arg_INTERRUPTS)
		list(APPEND ${out} --interrupts ${arg_INTERRUPTS})
	endif()
	# The run-time library of the Arm toolchain is assembly in part, which has no
	# record of its frames.
	if(SMLM_ARM_RUNTIMES)
		list(APPEND ${out} --archive ${SMLM_ARM_RUNTIMES}/lib/libc.a
		    --archive ${SMLM_ARM_RUNTIMES}/lib/libclang_rt.builtins.a)
	endif()
	if(arg_BOUNDARIES)
		list(APPEND ${out} --boundaries ${arg_BOUNDARIES})
	endif()
	if(arg_RUNNING)
		list(APPEND ${out} --running ${arg_RUNNING})
	endif()
	if(arg_SPARED)
		list(APPEND ${out} --spared ${arg_SPARED})
	endif()
	if(arg_SELDOM)
		list(APPEND ${out} --seldom ${arg_SELDOM})
	endif()
endmacro()

# smlm_stack_bound(<firmware> MCPU <cpu> VECTORS <symbol> CODE <section>,...
#     [INTERRUPTS <entry>,<table>] [BOUNDARIES <symbol>,...]
#     STACK <limit>,<top> [SWITCH <handler>,<limit>,<top>]
#     [PRIORITIES <symbol>]
#     [ONCE <section> RUNNING <function>,... [SPARED <prefix>,...]
#      [SELDOM <handler>:<function>,...]]
#     [IR <target>...] [SEED])
# CODE names the sections of the port's memory script that hold code,
# and BOUNDARIES the symbols that lie where code starts and are no code: where
# it is copied to, or the end of what lies below.  INTERRUPTS names, on a core that
# stores nothing on a trap, the entry of the interrupts of every line and the table of
# the lines' handlers, which it calls.
# The stacks are named by their limit and top symbols; SWITCH names the
# handler that moves to a stack of its own; PRIORITIES names the
# table of a byte for each interrupt line that the start hands to the interrupt
# controller: handlers of one priority never interrupt one another; IR names the targets whose IR is
# evidence, smlmicro unless given.  ONCE names the section of the code that no
# running program may reach, and RUNNING the functions that run it; the handlers
# are added to them, and a name the firmware does not link is skipped.  SPARED
# starts the names of functions that may lie there though they are reached.  SELDOM
# names a function of an interrupt, and those that it calls so seldom that they and
# what only they reach may lie there; on every other way they may not.  A
# SEED's check is built only by its test.
function(smlm_stack_bound firmware)
	cmake_parse_arguments(PARSE_ARGV 1 arg "SEED" "MCPU;VECTORS;INTERRUPTS;CODE;BOUNDARIES;STACK;SWITCH;PRIORITIES;ONCE;RUNNING;SPARED;SELDOM"
	    "IR")
	if(NOT arg_IR)
		set(arg_IR smlmicro)
	endif()
	set(ir)
	foreach(target IN LISTS arg_IR)
		smlm_stack_ir(${target})
		list(APPEND ir $<TARGET_OBJECTS:${target}_stack_ir>)
	endforeach()
	set(report ${CMAKE_CURRENT_BINARY_DIR}/${firmware}.stack)
	# The relocation records the linker resolved are kept in the ELF, in
	# sections that are not loaded: they say which functions' addresses
	# the image holds.
	target_link_options(${firmware} PRIVATE -Wl,--emit-relocs)
	set(switch)
	if(arg_SWITCH)
		set(switch --switch ${arg_SWITCH})
	endif()
	if(arg_PRIORITIES)
		list(APPEND switch --priorities ${arg_PRIORITIES})
	endif()
	set(once)
	if(arg_ONCE)
		set(once --once ${arg_ONCE})
	endif()
	smlm_firmware_arguments(arguments)
	add_custom_command(OUTPUT ${report}
	    COMMAND ${SMLM_RUBY} ${smlm_stack_bound_dir}/stack_bound.rb
	        ${arguments} --stack ${arg_STACK} ${switch} ${once}
	        --report ${report} $<TARGET_FILE:${firmware}>
	        ${ir}
	    DEPENDS ${firmware} ${smlm_stack_bound_dir}/stack_bound.rb
	        ${smlm_stack_bound_dir}/stack_elf.rb
        ${smlm_stack_bound_dir}/thumb_code.rb
        ${smlm_stack_bound_dir}/../hazard3/riscv_code.rb
	        ${smlm_stack_bound_dir}/stack_targets.txt
	        ${ir}
	    COMMAND_EXPAND_LISTS VERBATIM)
	if(arg_SEED)
		add_custom_target(${firmware}_stack DEPENDS ${report})
	else()
		add_custom_target(${firmware}_stack ALL DEPENDS ${report})
	endif()
endfunction()

# smlm_once_code(<firmware> MCPU <cpu> VECTORS <symbol> CODE <section>,...
#     [INTERRUPTS <entry>,<table>] [BOUNDARIES <symbol>,...] RUNNING <function>,... [SPARED <prefix>,...]
#     [SELDOM <handler>:<function>,...] [CONSTANTS <section>,...] WRITE <file> WRITE_CONSTANTS <file>)
# Writes the parts of the memory script that place the code that runs once and the
# constants that only such code reads, or that only the sections CONSTANTS hold, which
# every link leaves in flash (once_code.rb), from a firmware whose link writes
# <its file>.map and places all its code in RAM.
function(smlm_once_code firmware)
	cmake_parse_arguments(PARSE_ARGV 1 arg ""
	    "MCPU;VECTORS;INTERRUPTS;CODE;BOUNDARIES;RUNNING;SPARED;SELDOM;CONSTANTS;WRITE;WRITE_CONSTANTS" "")
	smlm_stack_ir(smlmicro)
	target_link_options(${firmware} PRIVATE -Wl,--emit-relocs)
	smlm_firmware_arguments(arguments)
	if(arg_CONSTANTS)
		list(APPEND arguments --constants ${arg_CONSTANTS})
	endif()
	add_custom_command(OUTPUT ${arg_WRITE} ${arg_WRITE_CONSTANTS}
	    COMMAND ${SMLM_RUBY} ${smlm_stack_bound_dir}/once_code.rb
	        ${arguments} --map $<TARGET_FILE:${firmware}>.map
	        --write ${arg_WRITE} --write-constants ${arg_WRITE_CONSTANTS}
	        $<TARGET_FILE:${firmware}> $<TARGET_OBJECTS:smlmicro_stack_ir>
	    DEPENDS ${firmware} ${smlm_stack_bound_dir}/once_code.rb
	        ${smlm_stack_bound_dir}/stack_bound.rb
	        ${smlm_stack_bound_dir}/stack_elf.rb
        ${smlm_stack_bound_dir}/thumb_code.rb
        ${smlm_stack_bound_dir}/../hazard3/riscv_code.rb
	        ${smlm_stack_bound_dir}/stack_targets.txt
	        $<TARGET_OBJECTS:smlmicro_stack_ir>
	    COMMAND_EXPAND_LISTS VERBATIM)
	# The links that read the part depend on the file; the target makes CMake
	# write its rule.
	add_custom_target(${firmware}_once DEPENDS ${arg_WRITE} ${arg_WRITE_CONSTANTS})
endfunction()

# A test that a firmware, whose stack bound was built, has nothing that runs once
# outside the sections PLACED; its other arguments are smlm_once_code's.
function(smlm_once_code_test name firmware)
	cmake_parse_arguments(PARSE_ARGV 2 arg ""
	    "MCPU;VECTORS;INTERRUPTS;CODE;BOUNDARIES;RUNNING;SPARED;SELDOM;PLACED;CONSTANTS" "")
	smlm_firmware_arguments(arguments)
	if(arg_CONSTANTS)
		list(APPEND arguments --constants ${arg_CONSTANTS})
	endif()
	add_test(NAME ${name} COMMAND ${SMLM_RUBY}
	    ${smlm_stack_bound_dir}/once_code.rb ${arguments}
	    --map $<TARGET_FILE:${firmware}>.map --placed ${arg_PLACED}
	    $<TARGET_FILE:${firmware}> $<TARGET_OBJECTS:smlmicro_stack_ir>
	    COMMAND_EXPAND_LISTS)
endfunction()
