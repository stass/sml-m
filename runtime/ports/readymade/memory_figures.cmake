# SPDX-License-Identifier: BSD-2-Clause
#
# The figures of where a ready-made firmware's RAM goes (memory_figures.rb): a build
# step over the linked ELF and its map that prints them, writes <firmware>.elf.memory, and
# fails the build where a source keeps other bytes in RAM than the list states.  They
# need a core of the M profile, as which the firmware's start runs on QEMU.

set(smlm_memory_figures_dir ${CMAKE_CURRENT_LIST_DIR})

# smlm_memory_figures(<firmware> LIST <file> ARENA <symbols> [FLOOR <symbol>] [COPIED <symbols>]
#     [TAKE <function>,<start>,<end>,<from>] [BOARDS <symbol>...] [WITHOUT <kind>] [SEED])
# The firmware's link writes <its file>.map; its tables of a board are smlm_board alone
# where none is named.  A SEED is built only by name.
function(smlm_memory_figures firmware)
	cmake_parse_arguments(PARSE_ARGV 1 arg "SEED"
	    "LIST;ARENA;FLOOR;COPIED;TAKE;WITHOUT" "BOARDS")
	set(report ${CMAKE_CURRENT_BINARY_DIR}/${firmware}.elf.memory)
	set(options)
	if(arg_COPIED)
		list(APPEND options --copied ${arg_COPIED})
	endif()
	if(arg_FLOOR)
		list(APPEND options --floor ${arg_FLOOR})
	endif()
	if(arg_TAKE)
		list(APPEND options --take ${arg_TAKE})
	endif()
	if(arg_WITHOUT)
		list(APPEND options --without ${arg_WITHOUT})
	endif()
	if(NOT arg_BOARDS)
		set(arg_BOARDS smlm_board)
	endif()
	foreach(board IN LISTS arg_BOARDS)
		list(APPEND options --board ${board})
	endforeach()
	add_custom_command(OUTPUT ${report}
	    COMMAND ${SMLM_RUBY} ${smlm_memory_figures_dir}/memory_figures.rb
	        --cc ${CMAKE_C_COMPILER} --qemu ${SMLM_QEMU}
	        --include ${smlm_tables_dir} --include ${SMLM_KINDS}
	        --arena ${arg_ARENA} --list ${arg_LIST} ${options}
	        --report ${report} $<TARGET_FILE:${firmware}>
	        $<TARGET_FILE:${firmware}>.map
	    DEPENDS ${firmware} ${arg_LIST}
	        ${smlm_memory_figures_dir}/memory_figures.rb
	        ${smlm_memory_figures_dir}/start_figures.c
	        ${smlm_memory_figures_dir}/start_figures.ld
	        ${smlm_memory_figures_dir}/../an547/qemu_run.rb
	        ${smlm_memory_figures_dir}/../arm-m/semihost.h
	        ${smlm_memory_figures_dir}/../arm-m/stack_elf.rb
	    VERBATIM)
	if(arg_SEED)
		add_custom_target(${firmware}_memory DEPENDS ${report})
	else()
		add_custom_target(${firmware}_memory ALL DEPENDS ${report})
	endif()
endfunction()
