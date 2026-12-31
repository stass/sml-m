# SPDX-License-Identifier: BSD-2-Clause
#
# The boards that a page draws, each as a WebAssembly module: page_BOARD.wasm; and of the
# Pico three with a seeded fault each that check_page.rb must find, and one that judges in
# the role of the tests, in which most forbidden samples are written.
#
# The module's memory is the stack, the constants and the board (page.c), all of it
# there from the start, and it never grows.  The stack lies first, so that one that is
# too deep leaves the memory, which ends the call, and writes over nothing.

find_program(SMLM_WASM_LD wasm-ld)
if(NOT SMLM_WASM_LD)
	message(FATAL_ERROR "The page's module is linked by LLVM's wasm-ld, and none is "
	    "in PATH: install LLVM's lld of the same release as clang (Homebrew: "
	    "brew install lld), or set SMLM_WASM_LD")
endif()

execute_process(COMMAND ${SMLM_WASM_LD} --version OUTPUT_VARIABLE version)
if(NOT version MATCHES "LLD ([0-9]+)" OR CMAKE_MATCH_1 LESS 20)
	message(FATAL_ERROR "The page's module needs LLVM's wasm-ld 20 or later; "
	    "${SMLM_WASM_LD} says: ${version}")
endif()

# 128-bit products are calls of compiler-rt's helper routines.
set(SMLM_BUILTINS "" CACHE PATH
    "The builtins of LLVM's source: compiler-rt/lib/builtins")
if(NOT EXISTS "${SMLM_BUILTINS}/multi3.c")
	message(FATAL_ERROR "The page's module links a helper routine that this build "
	    "compiles from LLVM's source: set SMLM_BUILTINS to its "
	    "compiler-rt/lib/builtins (make fetch-web fetches it)")
endif()
add_library(smlm_page_builtins STATIC ${SMLM_BUILTINS}/multi3.c)
# Outside code: neither the runtime's warnings nor its language.
set_property(TARGET smlm_page_builtins PROPERTY COMPILE_OPTIONS -ffreestanding -w)

include(${CMAKE_CURRENT_LIST_DIR}/page.cmake)

function(smlm_page_module name board)
	add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/../hazard3/memory.c)
	smlm_page_board(${name} ${board} ${ARGN})
	set_target_properties(${name} PROPERTIES SUFFIX .wasm)
	target_link_libraries(${name} PRIVATE smlm_page_builtins)
	# The map says what the module has of others, whose notices go with it.
	target_link_options(${name} PRIVATE -nostdlib -fuse-ld=${SMLM_WASM_LD}
	    -Wl,--no-entry -Wl,--gc-sections -Wl,--strip-all -Wl,--fatal-warnings
	    -Wl,--stack-first -Wl,-z,stack-size=65536 -Wl,--no-growable-memory
	    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${name}.map)
endfunction()
foreach(board IN LISTS smlm_page_boards)
	smlm_page_module(page_${board} ${board})
endforeach()
smlm_page_module(page_pico_seed_inverted pico SMLM_PAGE_SEED_INVERTED)
smlm_page_module(page_pico_seed_one_word pico SMLM_WORDS_SEED_ONE_WORD)
smlm_page_module(page_pico_seed_unjudged pico SMLM_PAGE_SEED_UNJUDGED)
smlm_page_module(page_pico_test_role pico SMLM_PAGE_ROLE=SMLM_ISA_ROLE_TEST)
