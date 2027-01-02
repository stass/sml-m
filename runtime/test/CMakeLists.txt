# SPDX-License-Identifier: BSD-2-Clause
#
# The runtime's host tests.  Every test_*.c is one executable on the runner
# in unit.c, and one CTest test.

# The interface header compiles alone, with the runtime's flags.
add_library(header_alone OBJECT header_alone.c)
target_link_libraries(header_alone PRIVATE smlmicro)
target_compile_options(header_alone PRIVATE ${SMLM_FREESTANDING})

# The header is also compiled by firmware hosts whose own toolchain is older
# than the runtime's: it compiles
# as C99 and as C11, with clang and, where one is installed, with gcc, the
# compiler of such hosts.  A gcc is taken by a versioned name first, oldest
# first since the oldest hosts matter most, and a plain "gcc" last, since it
# may be clang under another name, which the check below refuses.
find_program(SMLM_HEADER_GCC NAMES gcc-12 gcc-13 gcc-14 gcc-15 gcc-16
    gcc12 gcc13 gcc14 gcc15 gcc16 gcc)
set(header_compilers "clang|${CMAKE_C_COMPILER}")
if(SMLM_HEADER_GCC)
	execute_process(COMMAND ${SMLM_HEADER_GCC} -dM -E -x c /dev/null
	    OUTPUT_VARIABLE gcc_macros RESULT_VARIABLE gcc_result)
	if(gcc_result EQUAL 0 AND NOT gcc_macros MATCHES "__clang__")
		list(APPEND header_compilers "gcc|${SMLM_HEADER_GCC}")
	endif()
endif()
foreach(compiler IN LISTS header_compilers)
	string(REPLACE "|" ";" compiler "${compiler}")
	list(GET compiler 0 kind)
	list(GET compiler 1 program)
	foreach(standard IN ITEMS c99 c11)
		add_test(NAME header_${standard}_${kind} COMMAND ${program}
		    -std=${standard} -Werror -Wall -Wextra -Wpedantic
		    -ffreestanding -fsyntax-only -I${PROJECT_SOURCE_DIR}/include
		    ${CMAKE_CURRENT_SOURCE_DIR}/header_alone.c)
	endforeach()
endforeach()

# With the runtime's flags a C library header does not compile; without them
# it does, so the refusal comes from the flags.
set(libc_header ${CMAKE_CURRENT_SOURCE_DIR}/compile_seeds/libc_header.c)
list(JOIN SMLM_FREESTANDING "|" freestanding_flags)
# The compiler as the negative compile tests run it, in the form
# expect_compile_error.cmake takes.
set(syntax_check "${CMAKE_C_COMPILER}|${SMLM_C_STANDARD}|-fsyntax-only")
add_test(NAME freestanding_refuses_libc_header COMMAND ${CMAKE_COMMAND}
    "-DCOMMAND=${syntax_check}|${freestanding_flags}"
    -DSOURCE=${libc_header}
    -DEXPECT=stdio.h
    -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_compile_error.cmake)
add_test(NAME hosted_finds_libc_header COMMAND ${CMAKE_C_COMPILER}
    ${SMLM_C_STANDARD} -fsyntax-only ${libc_header})

# A program's text reaches a terminal through the tools' funnel alone.
set(said_text ${CMAKE_CURRENT_SOURCE_DIR}/compile_seeds/said_text_printed.c)
set(said_text_check "${syntax_check}|-Wall|-Werror|-I${PROJECT_SOURCE_DIR}/src|-I${smlm_tables_dir}|-I${PROJECT_SOURCE_DIR}/../tools/smlm-verify")
add_test(NAME said_text_is_no_string COMMAND ${CMAKE_COMMAND}
    "-DCOMMAND=${said_text_check}|-DSMLM_WHOLE_TEXT"
    -DSOURCE=${said_text}
    "-DEXPECT=to parameter of incompatible type"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_compile_error.cmake)
add_test(NAME said_text_bytes_are_no_string COMMAND ${CMAKE_COMMAND}
    "-DCOMMAND=${said_text_check}"
    -DSOURCE=${said_text}
    "-DEXPECT=converts between pointers to integer types"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_compile_error.cmake)
string(REPLACE "|" ";" said_text_command "${said_text_check}|-DSMLM_FUNNEL")
add_test(NAME said_text_goes_through_funnel COMMAND ${said_text_command}
    ${said_text})

# The shared words are lock-free here, so a build that states its port
# supplies their access functions is refused: it would declare functions
# nothing calls.  The Armv6-M build checks the other half.
add_test(NAME shared_words_lock_free_refuse_port COMMAND ${CMAKE_COMMAND}
    "-DCOMMAND=${syntax_check}|${freestanding_flags}|-DSMLM_PORT_SHARED_WORDS|-I${PROJECT_SOURCE_DIR}/include|-I${PROJECT_SOURCE_DIR}/src|-I${smlm_tables_dir}"
    -DSOURCE=${PROJECT_SOURCE_DIR}/src/ring.c
    "-DEXPECT=lock-free, or the port's access functions"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_compile_error.cmake)

# The registers of an ESP32-S3 that smlm can have its ROM write are those of the
# operations that rom_command.h names: neither an address nor an operation that is
# made elsewhere compiles.
foreach(seed_case IN ITEMS "ADDRESS|integer to pointer conversion"
    "OPERATION|incomplete type")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 expect)
	string(TOLOWER "${seed}" seed_name)
	add_test(NAME rom_register_by_${seed_name}_refused COMMAND ${CMAKE_COMMAND}
	    "-DCOMMAND=${syntax_check}|-DSEED_${seed}|-I${smlm_root}/tools/smlm|-I${PROJECT_SOURCE_DIR}/src|-I${PROJECT_SOURCE_DIR}/include|-I${smlm_tables_dir}"
	    -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/seed_rom_register.c
	    "-DEXPECT=${expect}"
	    -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_compile_error.cmake)
endforeach()

# Admitted code is made by admission alone, a process by the interpreter
# alone, and the object memory (object.h) by object.c alone, whose
# accesses the interpreter inlines: outside admission.c, interp.c and
# object.c none can be declared or written.  No other source can include
# steps.h, where the process type is complete, or object_access.h, where
# the object memory's is (and object_access_chokepoint refuses a source
# that defines the macro either asks for).  One seed for each type:
# declaring one or writing a field of one fails for the one reason that
# the type is incomplete.  A shape table view, whose count its decoder
# trusts, is written by admission, the object memory and the interpreter
# alone: no other source can include shape_table.h, where it is complete
# (shape_table_chokepoint and object_access_chokepoint refuse a source
# that defines one of the macros it asks for); its seed fails on the
# header's refusal.  A store takes
# the reference word, never a report of an object the resolver gave: passing a
# report fails as no word.
# Every write to an object takes a writable_t, which only the heap and
# the scratch give: passing a report, which an object of the
# constant section is, fails as no writable_t.
# test_admission.c, test_process.c and test_object.c hold the calls that
# compile.  Inside the interpreter, neither a step nor a strategy can
# rebind the call's constants (the pointers to the process and its object
# memory) or the code bytes: the home holds the constants
# as a const member, and the hot state reaches them through a const pointer
# to const and holds the code as a const member.  One seed for each
# qualifier, each failing on that qualifier; the interpreter's own reads
# are the uses that compile.  window_debited_outside takes fuel from the
# window beside the operation of fuel_window.h that pays.
foreach(seed_expect IN ITEMS "code_declared|incomplete type"
    "frontier_moved|incomplete definition of type"
    "process_declared|incomplete type"
    "store_through_report|incompatible pointer to integer conversion"
    "write_through_report|incompatible type 'writable_t'"
    "steps_outside_interpreter|interpreter's own header"
    "step_writes_call_constants|with const-qualified type"
    "step_rebinds_call_constants|member 'call' with const-qualified type"
    "step_writes_code|member 'call' with const-qualified type"
    "window_debited_outside|invalid operands to binary expression"
    "strategy_writes_call_constants|member 'constants' with const-qualified type"
    "objects_outside_access|object memory's own header"
    "shapes_outside_owners|admission's and the object memory's own header")
	string(REPLACE "|" ";" seed_expect "${seed_expect}")
	list(GET seed_expect 0 seed)
	list(GET seed_expect 1 expect)
	add_test(NAME opaque_${seed}_refused COMMAND ${CMAKE_COMMAND}
	    "-DCOMMAND=${syntax_check}|-I${PROJECT_SOURCE_DIR}/include|-I${PROJECT_SOURCE_DIR}/src|-I${smlm_tables_dir}"
	    -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/compile_seeds/${seed}.c
	    "-DEXPECT=${expect}"
	    -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_compile_error.cmake)
endforeach()

# A build that selects a dispatch strategy its platform does not offer fails
# at configure, naming the strategy and the platform.  The test selects
# threaded, a name that
# is no strategy and so is offered on no platform: it shows the refusal and
# its message.  It cannot show a known strategy refused, since the host test
# build needs a compiler that builds all of them.
add_test(NAME dispatch_not_offered_refused COMMAND ${CMAKE_COMMAND}
    "-DCOMMAND=${CMAKE_COMMAND}|-G|${CMAKE_GENERATOR}|-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}|-DSMLM_DISPATCH=threaded|-B|${CMAKE_CURRENT_BINARY_DIR}/dispatch_refusal|-S"
    -DSOURCE=${PROJECT_SOURCE_DIR}
    "-DEXPECT=dispatch strategy threaded is not offered on ${smlm_platform}"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_compile_error.cmake)

# The runtime's test-only archive: the selected strategy as smlm_interpret,
# plus every strategy through smlm_interpret_by (src/interp.h), which the
# tests call and which also reports the call's work, for the counting tests.
# No archive that ships counts it.
# Only the targets that name a strategy, or reach one through the test
# support, link this archive; every other test links smlmicro, the archive
# that ships.
smlm_runtime_archive(smlmicro_counting ${SMLM_DISPATCH_DEFINITION}
    SMLM_EVERY_DISPATCH)

# The build check on opcode names:
# no runtime source but the step definitions and admission's rules names an
# opcode, and the seed that does is refused.
# The soak run's reading of its programs: a program's output is read whole,
# and a run without its summary line is refused.
add_test(NAME soak_reader COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/test_soak.rb)

add_test(NAME opcode_names COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/opcode_names.rb)
set_tests_properties(opcode_names PROPERTIES ENVIRONMENT
    "SMLM_ISA_HEADER=${smlm_tables_dir}/smlm_isa.h;SMLM_RUNTIME_ROOT=${PROJECT_SOURCE_DIR}")

# Values of different units are of different types (src/units.h), so one
# passed or stored where another is expected does not compile.  A bare
# integer initializing a member of a unit type is valid C (the braces of the
# one-member struct may be left out); -Wall's -Wmissing-braces, an error in
# the warning set, refuses it, so the seeds compile with that set.
# test_process.c and test_admission.c hold the correct calls, which compile.
list(JOIN SMLM_WARNINGS "|" warning_flags)
foreach(seed_expect IN ITEMS "start_bytes_as_words|missing-braces"
    "start_words_as_bytes|incompatible type"
    "function_id_as_pc|incompatible type"
    "fuel_as_code_units|incompatible type" "bytes_as_fuel|incompatible type")
	string(REPLACE "|" ";" seed_expect "${seed_expect}")
	list(GET seed_expect 0 seed)
	list(GET seed_expect 1 expect)
	add_test(NAME units_${seed}_refused COMMAND ${CMAKE_COMMAND}
	    "-DCOMMAND=${syntax_check}|${warning_flags}|-I${PROJECT_SOURCE_DIR}/include|-I${PROJECT_SOURCE_DIR}/src|-I${smlm_tables_dir}"
	    -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/compile_seeds/${seed}.c
	    "-DEXPECT=${expect}"
	    -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_compile_error.cmake)
endforeach()

# In a program written by hand (assembly.h) a branch takes a label, never a
# number, and an instruction takes every operand of its row, so neither seed
# compiles.  test_assembly.c holds the correct calls.
foreach(seed_expect IN ITEMS "number_as_label|incompatible type"
    "operand_missing|too few arguments")
	string(REPLACE "|" ";" seed_expect "${seed_expect}")
	list(GET seed_expect 0 seed)
	list(GET seed_expect 1 expect)
	add_test(NAME assembly_${seed}_refused COMMAND ${CMAKE_COMMAND}
	    "-DCOMMAND=${syntax_check}|${warning_flags}|-I${CMAKE_CURRENT_SOURCE_DIR}|-I${smlm_tables_dir}"
	    -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/compile_seeds/${seed}.c
	    "-DEXPECT=${expect}"
	    -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_compile_error.cmake)
endforeach()

# What every test may use, naming no dispatch strategy: smlm_test_base, the
# test runner, instr.h, the reader of admitted instructions, and assembly.h,
# programs written by hand; and
# smlm_unit, which is that and the access to the vectors.  A program that
# reads no vector links the first, and is built without generating them.  It
# calls the runtime but links no runtime archive, so each
# executable links the one it runs against, after smlm_unit (GNU ld reads
# archives in order).
add_library(smlm_test_base_objects OBJECT unit.c instr.c memory.c
    assembly.c)
add_library(smlm_test_base STATIC $<TARGET_OBJECTS:smlm_test_base_objects>)
add_library(smlm_unit STATIC vectors.c
    $<TARGET_OBJECTS:smlm_test_base_objects>)
foreach(library IN ITEMS smlm_test_base_objects smlm_unit)
	target_include_directories(${library} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/include)
	target_link_libraries(${library} PRIVATE smlm_tables)
endforeach()
target_link_libraries(smlm_unit PRIVATE smlm_vectors)
# What the interpreter's tests and the fuzz target share, naming the
# strategies: support.h, and the runner of a suite under each (strategies.h).
add_library(smlm_support STATIC support.c strategies.c)
target_include_directories(smlm_support PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(smlm_support PRIVATE smlm_test_base smlmicro_counting
    smlm_tables)

# The admission vectors (smlm_admission_vectors.h): every program and image
# of the samples of spec/isa and spec/image, with the verdict each
# specification derives; and the process vectors (smlm_process_vectors.h):
# every process of spec/isa that starts, with the state its model derives.
# tools/gen/vectors.rb writes both into a directory it owns.  The command
# reruns when a specification, the Ruby that lays out its samples and cases,
# the float vectors, the generator or the Strata library changes.
set(smlm_vectors_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/vectors)
set(smlm_vectors_outputs ${smlm_vectors_dir}/smlm_admission_vectors.h
    ${smlm_vectors_dir}/smlm_process_vectors.h)
file(GLOB smlm_samples CONFIGURE_DEPENDS ${smlm_root}/spec/image/samples.rb
    ${smlm_root}/spec/isa/samples.rb
    ${smlm_root}/spec/isa/float_vectors.rb
    ${smlm_root}/spec/isa/instruction_layout.rb
    ${smlm_root}/spec/isa/float_vectors.txt)
add_custom_command(
    OUTPUT ${smlm_vectors_outputs}
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/vectors.rb ${smlm_vectors_dir}
    DEPENDS ${smlm_tables_inputs} ${smlm_samples}
    COMMENT "Generating the test vectors of spec/isa and spec/image"
    VERBATIM)
add_library(smlm_vectors INTERFACE ${smlm_vectors_outputs})
target_include_directories(smlm_vectors INTERFACE ${smlm_vectors_dir})

# The trace reader's vectors (smlm_trace_vectors.h): spec/trace's cases and
# edits of them, encoded as bytes, with the reading its model gives each.
# tools/gen/trace_vectors.rb writes them; the header includes
# trace_vectors.h, so a target that links them also reaches src/.
set(smlm_trace_vectors_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/trace_vectors)
file(GLOB_RECURSE smlm_trace_inputs CONFIGURE_DEPENDS
    ${smlm_root}/spec/trace/*.dl ${smlm_root}/spec/budget/policy.dl
    ${smlm_root}/spec/image/entry.dl ${smlm_root}/tools/gen/trace_vectors.rb
    ${smlm_root}/tools/strata/lib/*)
add_custom_command(
    OUTPUT ${smlm_trace_vectors_dir}/smlm_trace_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/trace_vectors.rb
        ${smlm_trace_vectors_dir}
    DEPENDS ${smlm_trace_inputs}
    COMMENT "Generating the test vectors of spec/trace"
    VERBATIM)
add_library(smlm_trace_vectors INTERFACE
    ${smlm_trace_vectors_dir}/smlm_trace_vectors.h)
target_include_directories(smlm_trace_vectors INTERFACE
    ${smlm_trace_vectors_dir} ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/src)

# The scheduler vectors (smlm_sched_vectors.h): the configuration of each
# case of spec/sched that runs processes and every state its model reaches,
# which tools/gen/sched_vectors.rb writes into a directory it owns.  Deriving
# the states takes about a minute, so only the tests that replay
# them depend on it.
set(smlm_sched_vectors_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/sched)
add_custom_command(
    OUTPUT ${smlm_sched_vectors_dir}/smlm_sched_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/sched_vectors.rb
        ${smlm_sched_vectors_dir}
    DEPENDS ${smlm_tables_inputs}
    COMMENT "Generating the scheduler vectors of spec/sched"
    VERBATIM)
add_library(smlm_sched_vectors INTERFACE
    ${smlm_sched_vectors_dir}/smlm_sched_vectors.h)
target_include_directories(smlm_sched_vectors INTERFACE
    ${smlm_sched_vectors_dir})

# The timer vectors (smlm_timer_vectors.h): the tables of spec/mailbox on an
# instant, a timer served late and a receive with a deadline, and the steps of
# such a receive on a ring, for test_timers and test_deadlines.
set(smlm_timer_vectors_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/timers)
add_custom_command(
    OUTPUT ${smlm_timer_vectors_dir}/smlm_timer_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/timer_vectors.rb
        ${smlm_timer_vectors_dir}
    DEPENDS ${smlm_tables_inputs} ${smlm_root}/spec/mailbox/timer.dl
        ${smlm_root}/spec/mailbox/timer_cases.dl
        ${smlm_root}/spec/mailbox/mailbox.dl
        ${smlm_root}/spec/mailbox/monitor.dl
        ${smlm_root}/spec/mailbox/cases/bounds.dl
        ${smlm_root}/spec/mailbox/cases/messages_in_order.dl
        ${smlm_root}/spec/mailbox/cases/full_refused.dl
    COMMENT "Generating the timer vectors of spec/mailbox"
    VERBATIM)
add_library(smlm_timer_vectors INTERFACE
    ${smlm_timer_vectors_dir}/smlm_timer_vectors.h)
target_include_directories(smlm_timer_vectors INTERFACE
    ${smlm_timer_vectors_dir})

# The draws of spec/isa (smlm_chance_vectors.h), for test_chance.
set(smlm_chance_vectors_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/chance)
add_custom_command(
    OUTPUT ${smlm_chance_vectors_dir}/smlm_chance_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/chance_vectors.rb
        ${smlm_chance_vectors_dir}
    DEPENDS ${smlm_tables_inputs}
    COMMENT "Generating the draws of spec/isa"
    VERBATIM)
add_library(smlm_chance_vectors INTERFACE
    ${smlm_chance_vectors_dir}/smlm_chance_vectors.h)
target_include_directories(smlm_chance_vectors INTERFACE
    ${smlm_chance_vectors_dir})

# The messages of spec/bluetooth (smlm_radio_message_vectors.h), for test_radio_message and
# the seeds of its fuzz target.
set(smlm_radio_message_vectors_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/radio_message)
add_custom_command(
    OUTPUT ${smlm_radio_message_vectors_dir}/smlm_radio_message_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/radio_message_vectors.rb
        ${smlm_radio_message_vectors_dir}
    DEPENDS ${smlm_root}/tools/gen/radio_message_vectors.rb
        ${smlm_root}/tools/gen/gen.rb ${smlm_root}/spec/bluetooth/bluetooth.dl
        ${smlm_root}/spec/bluetooth/cases/messages.dl
    COMMENT "Generating the messages of spec/bluetooth"
    VERBATIM)
add_library(smlm_radio_message_vectors INTERFACE
    ${smlm_radio_message_vectors_dir}/smlm_radio_message_vectors.h)
target_include_directories(smlm_radio_message_vectors INTERFACE
    ${smlm_radio_message_vectors_dir} ${PROJECT_SOURCE_DIR}/ports/bluetooth)
target_link_libraries(smlm_radio_message_vectors INTERFACE smlm_tables)

# The blocks of spec/speech (smlm_speech_vectors.h), for test_speech and the seeds of its
# fuzz target.
set(smlm_speech_vectors_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/speech)
add_custom_command(
    OUTPUT ${smlm_speech_vectors_dir}/smlm_speech_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/speech_vectors.rb
        ${smlm_speech_vectors_dir}
    DEPENDS ${smlm_tables_inputs} ${smlm_root}/spec/speech/vectors.rb
        ${smlm_root}/spec/speech/vectors.txt
    COMMENT "Generating the blocks of spec/speech"
    VERBATIM)
add_library(smlm_speech_vectors INTERFACE
    ${smlm_speech_vectors_dir}/smlm_speech_vectors.h)
target_include_directories(smlm_speech_vectors INTERFACE
    ${smlm_speech_vectors_dir})
target_link_libraries(smlm_speech_vectors INTERFACE smlm_tables)

# The scheduler model's exported traces:
# spec/tla/run.sh checks the trace rows, each of which writes its trace into
# this build, and tools/gen/sched_traces.rb turns them into
# smlm_sched_traces.h for test_sched_replay.  TLC runs on a JVM, from the jar
# TLA_TOOLS_JAR names in the environment of the build (about a minute), or
# from the runner's cache, which TLA_CACHE_DIR in that environment names
# (make sets it under its BUILD, shared by every runtime build).
set(smlm_trace_rows Sched_witness_grants Sched_witness_deadline
    Sched_witness_alarm Sched_broken_overdraw_deadline
    Sched_broken_slot_passed_over_16 Sched_owes_short_grant
    Sched_witness_window)
set(smlm_tla_dir ${CMAKE_CURRENT_BINARY_DIR}/tla)
set(smlm_traces_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/traces)
list(TRANSFORM smlm_trace_rows APPEND .cfg OUTPUT_VARIABLE smlm_trace_cfgs)
list(TRANSFORM smlm_trace_cfgs PREPEND ${smlm_root}/spec/tla/)
add_custom_command(
    OUTPUT ${smlm_traces_dir}/smlm_sched_traces.h
    COMMAND ${CMAKE_COMMAND} -E env TLA_TRACE_DIR=${smlm_tla_dir}/traces
        TLA_LOG_DIR=${smlm_tla_dir}/logs
        RUBY=${SMLM_RUBY} sh ${smlm_root}/spec/tla/run.sh ${smlm_trace_rows}
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/sched_traces.rb
        ${smlm_tla_dir}/traces ${smlm_traces_dir} ${smlm_trace_rows}
    DEPENDS ${smlm_root}/spec/tla/Sched.tla ${smlm_trace_cfgs}
        ${smlm_root}/spec/tla/run.sh ${smlm_root}/spec/tla/export_trace.rb
        ${smlm_root}/tools/gen/sched_traces.rb ${smlm_root}/tools/gen/gen.rb
    COMMENT "Exporting the G2 model's traces and generating their test data"
    VERBATIM)

# The executions of the model of a device's watch, for test_watches.
set(smlm_watch_rows WatchRuns_merged_then_loss WatchRuns_room_grows
    WatchRuns_signal_between)
list(TRANSFORM smlm_watch_rows APPEND .cfg OUTPUT_VARIABLE smlm_watch_cfgs)
list(TRANSFORM smlm_watch_cfgs PREPEND ${smlm_root}/spec/tla/)
set(smlm_watch_traces_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/watch_traces)
set(smlm_watch_tla_dir ${CMAKE_CURRENT_BINARY_DIR}/tla_watch)
add_custom_command(
    OUTPUT ${smlm_watch_traces_dir}/smlm_watch_traces.h
    COMMAND ${CMAKE_COMMAND} -E env TLA_TRACE_DIR=${smlm_watch_tla_dir}/traces
        TLA_LOG_DIR=${smlm_watch_tla_dir}/logs
        RUBY=${SMLM_RUBY} sh ${smlm_root}/spec/tla/run.sh ${smlm_watch_rows}
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/watch_traces.rb
        ${smlm_watch_tla_dir}/traces ${smlm_watch_traces_dir}
        ${smlm_watch_rows}
    DEPENDS ${smlm_root}/spec/tla/Watch.tla ${smlm_root}/spec/tla/WatchRuns.tla
        ${smlm_root}/spec/tla/Execution.tla ${smlm_watch_cfgs}
        ${smlm_root}/spec/tla/run.sh ${smlm_root}/spec/tla/export_trace.rb
        ${smlm_root}/tools/gen/watch_traces.rb ${smlm_root}/tools/gen/gen.rb
    COMMENT "Exporting the executions of the watch's model"
    VERBATIM)
add_library(smlm_watch_traces INTERFACE
    ${smlm_watch_traces_dir}/smlm_watch_traces.h)
target_include_directories(smlm_watch_traces INTERFACE ${smlm_watch_traces_dir})
# The executions of the model of who owns what a device works with, for
# test_scoped_ends.
set(smlm_device_rows DeviceRuns_callback_kept DeviceRuns_ends_beside
    DeviceRuns_ends_at_work DeviceRuns_ends_in_a_call
    DeviceRuns_ends_in_nested DeviceRuns_ends_twice DeviceRuns_given_up
    DeviceRuns_in_order DeviceRuns_late_report DeviceRuns_old_work_first)
list(TRANSFORM smlm_device_rows APPEND .cfg OUTPUT_VARIABLE smlm_device_cfgs)
list(TRANSFORM smlm_device_cfgs PREPEND ${smlm_root}/spec/tla/)
set(smlm_device_traces_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/device_traces)
set(smlm_device_tla_dir ${CMAKE_CURRENT_BINARY_DIR}/tla_device)
add_custom_command(
    OUTPUT ${smlm_device_traces_dir}/smlm_device_traces.h
    COMMAND ${CMAKE_COMMAND} -E env TLA_TRACE_DIR=${smlm_device_tla_dir}/traces
        TLA_LOG_DIR=${smlm_device_tla_dir}/logs
        RUBY=${SMLM_RUBY} sh ${smlm_root}/spec/tla/run.sh ${smlm_device_rows}
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/device_traces.rb
        ${smlm_device_tla_dir}/traces ${smlm_device_traces_dir}
        ${smlm_device_rows}
    DEPENDS ${smlm_root}/spec/tla/Device.tla ${smlm_root}/spec/tla/DeviceRuns.tla
        ${smlm_root}/spec/tla/Execution.tla ${smlm_device_cfgs}
        ${smlm_root}/spec/tla/run.sh ${smlm_root}/spec/tla/export_trace.rb
        ${smlm_root}/tools/gen/device_traces.rb ${smlm_root}/tools/gen/gen.rb
    COMMENT "Exporting the executions of the devices' model"
    VERBATIM)
add_library(smlm_device_traces INTERFACE
    ${smlm_device_traces_dir}/smlm_device_traces.h)
target_include_directories(smlm_device_traces INTERFACE
    ${smlm_device_traces_dir})
# What the specification of ownership says of a client of a shared bus, for
# test_bus; and the bus itself, a source of the ports, which each test compiles in.
set(smlm_bus_vectors_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/bus)
add_custom_command(
    OUTPUT ${smlm_bus_vectors_dir}/smlm_bus_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/bus_vectors.rb
        ${smlm_bus_vectors_dir}
    DEPENDS ${smlm_root}/tools/gen/bus_vectors.rb ${smlm_root}/tools/gen/gen.rb
        ${smlm_root}/spec/ownership/ownership.dl
    COMMENT "Generating the vectors of spec/ownership"
    VERBATIM)
add_library(smlm_bus_vectors INTERFACE
    ${smlm_bus_vectors_dir}/smlm_bus_vectors.h)
target_include_directories(smlm_bus_vectors INTERFACE ${smlm_bus_vectors_dir})
add_library(smlm_bus INTERFACE)
target_sources(smlm_bus INTERFACE ${PROJECT_SOURCE_DIR}/ports/bus/bus.c)
target_include_directories(smlm_bus INTERFACE ${PROJECT_SOURCE_DIR}/ports/bus)
# The looks at pads that change, a source of the ports, with the model of a port.
add_library(smlm_looks INTERFACE)
target_sources(smlm_looks INTERFACE ${PROJECT_SOURCE_DIR}/ports/pins/looks.c
    ${CMAKE_CURRENT_SOURCE_DIR}/looks_model.c)
target_include_directories(smlm_looks INTERFACE
    ${PROJECT_SOURCE_DIR}/ports/pins)
# The packets that the specification of Bluetooth makes of each of its boards,
# for test_advertisement; and the advertisement itself, sources of the ports.
set(smlm_advertisement_vectors_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/advertisement)
file(GLOB smlm_bluetooth_cases CONFIGURE_DEPENDS
    ${smlm_root}/spec/bluetooth/cases/*.dl)
add_custom_command(
    OUTPUT ${smlm_advertisement_vectors_dir}/smlm_advertisement_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/advertisement_vectors.rb
        ${smlm_advertisement_vectors_dir}
    DEPENDS ${smlm_root}/tools/gen/advertisement_vectors.rb
        ${smlm_root}/tools/gen/gen.rb ${smlm_root}/spec/bluetooth/bluetooth.dl
        ${smlm_bluetooth_cases}
    COMMENT "Generating the vectors of spec/bluetooth's packets"
    VERBATIM)
add_library(smlm_advertisement_vectors INTERFACE
    ${smlm_advertisement_vectors_dir}/smlm_advertisement_vectors.h)
target_include_directories(smlm_advertisement_vectors INTERFACE
    ${smlm_advertisement_vectors_dir})
# The gestures and the descriptors of a board that is a USB keyboard, sources of the
# ports, which each test compiles in; and a reader of descriptors that shares nothing
# with them.
add_library(smlm_usb INTERFACE)
target_sources(smlm_usb INTERFACE ${PROJECT_SOURCE_DIR}/ports/usb/gestures.c
    ${PROJECT_SOURCE_DIR}/ports/usb/descriptors.c
    ${CMAKE_CURRENT_SOURCE_DIR}/hid_reader.c)
target_include_directories(smlm_usb INTERFACE ${PROJECT_SOURCE_DIR}/ports/usb)
add_library(smlm_advertisement INTERFACE)
target_sources(smlm_advertisement INTERFACE
    ${PROJECT_SOURCE_DIR}/ports/bluetooth/advertisement.c
    ${PROJECT_SOURCE_DIR}/ports/bluetooth/identifier.c
    ${PROJECT_SOURCE_DIR}/ports/bluetooth/packets.c)
target_include_directories(smlm_advertisement INTERFACE
    ${PROJECT_SOURCE_DIR}/ports/bluetooth)
# The devices of both kinds over what a board keeps for them (bluetooth_devices.h).
add_library(smlm_bluetooth_devices INTERFACE)
target_sources(smlm_bluetooth_devices INTERFACE
    ${PROJECT_SOURCE_DIR}/ports/bluetooth/characteristic.c
    ${PROJECT_SOURCE_DIR}/ports/bluetooth/bluetooth_devices.c)
target_link_libraries(smlm_bluetooth_devices INTERFACE smlm_advertisement)
# A board's own check of its radio, sources of the ports too; and what the
# specification says of every board that it admits or refuses.
add_library(smlm_bluetooth_check INTERFACE)
target_sources(smlm_bluetooth_check INTERFACE
    ${PROJECT_SOURCE_DIR}/ports/bluetooth/check.c
    ${PROJECT_SOURCE_DIR}/ports/bluetooth/identifier.c
    ${PROJECT_SOURCE_DIR}/ports/bluetooth/packets.c)
target_include_directories(smlm_bluetooth_check INTERFACE
    ${PROJECT_SOURCE_DIR}/ports/bluetooth ${PROJECT_SOURCE_DIR}/src)
set(smlm_bluetooth_check_vectors_dir
    ${CMAKE_CURRENT_BINARY_DIR}/gen/bluetooth_check)
add_custom_command(
    OUTPUT ${smlm_bluetooth_check_vectors_dir}/smlm_bluetooth_check_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/bluetooth_check_vectors.rb
        ${smlm_bluetooth_check_vectors_dir}
    DEPENDS ${smlm_root}/tools/gen/bluetooth_check_vectors.rb
        ${smlm_root}/tools/gen/gen.rb ${smlm_root}/spec/bluetooth/bluetooth.dl
        ${smlm_root}/spec/bluetooth/samples.rb ${smlm_bluetooth_cases}
    COMMENT "Generating the vectors of spec/bluetooth's check"
    VERBATIM)
add_library(smlm_bluetooth_check_vectors INTERFACE
    ${smlm_bluetooth_check_vectors_dir}/smlm_bluetooth_check_vectors.h)
target_include_directories(smlm_bluetooth_check_vectors INTERFACE
    ${smlm_bluetooth_check_vectors_dir} ${CMAKE_CURRENT_SOURCE_DIR})
# A board's entry of the values that it keeps without power, and its check of them,
# sources of the ports too.
add_library(smlm_store_devices INTERFACE)
target_sources(smlm_store_devices INTERFACE
    ${PROJECT_SOURCE_DIR}/ports/store/store_check.c
    ${PROJECT_SOURCE_DIR}/ports/store/store_devices.c)
target_include_directories(smlm_store_devices INTERFACE
    ${PROJECT_SOURCE_DIR}/ports/store)
target_link_libraries(smlm_store_devices INTERFACE smlm_store smlm_kinds)
add_library(smlm_sched_traces INTERFACE
    ${smlm_traces_dir}/smlm_sched_traces.h)
target_include_directories(smlm_sched_traces INTERFACE ${smlm_traces_dir})

# The tests reach the runtime's own interfaces (src/*.h) as well as its
# public header.  A test runs against the archive that ships unless it
# names a strategy or reaches one through the test support (the fuzz
# target, for test_fuzz_admission).
set(counting_tests test_build test_fuzz_admission test_object test_process
    test_schedules test_window)
file(GLOB unit_tests CONFIGURE_DEPENDS test_*.c)
# test_watches needs an archive whose observation it can interrupt (below).
list(FILTER unit_tests EXCLUDE REGEX "/test_watches\\.c$")
# test_store_cut and test_rows_cut have a range of few units (below).
list(FILTER unit_tests EXCLUDE REGEX "/test_(store|rows)_cut\\.c$")
# test_rows_pass has a log whose check is counted (below).
list(FILTER unit_tests EXCLUDE REGEX "/test_rows_pass\\.c$")
foreach(source IN LISTS unit_tests)
	get_filename_component(name "${source}" NAME_WE)
	add_executable(${name} ${source})
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_vectors smlm_trace_readers)
	if(name IN_LIST counting_tests)
		target_link_libraries(${name} PRIVATE smlm_support
		    smlmicro_counting)
	else()
		target_link_libraries(${name} PRIVATE smlmicro)
	endif()
	add_test(NAME ${name} COMMAND ${name})
	if(SMLM_SANITIZE)
		# A test may leave to the plain build a case that the
		# sanitizers slow down and find nothing more in.
		target_compile_definitions(${name} PRIVATE SMLM_SANITIZED)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

target_link_libraries(test_sched PRIVATE smlm_sched_vectors)
target_link_libraries(test_requests PRIVATE smlm_container_samples)
target_link_libraries(test_places PRIVATE smlm_container_samples)
target_link_libraries(test_settings PRIVATE smlm_container_samples)
target_link_libraries(test_pads PRIVATE smlm_container_samples)
target_link_libraries(test_wholes PRIVATE smlm_container_samples)
target_link_libraries(test_scoped_ends PRIVATE smlm_container_samples
    smlm_device_traces smlm_bus)
target_link_libraries(test_bus PRIVATE smlm_bus_vectors smlm_bus)
target_link_libraries(test_bus_finish PRIVATE smlm_bus)
target_link_libraries(test_looks PRIVATE smlm_looks)
target_link_libraries(test_usb_gestures PRIVATE smlm_usb)
target_link_libraries(test_usb_descriptors PRIVATE smlm_usb)
target_link_libraries(test_advertisement PRIVATE smlm_advertisement_vectors
    smlm_advertisement)
target_link_libraries(test_timers PRIVATE smlm_timer_vectors
    smlm_container_samples)
target_link_libraries(test_sched_replay PRIVATE smlm_sched_traces)

# The seeded faults of the scheduler (src/sched.c): test_sched built over a
# scheduler compiled with one fault, which passes only if the test reports
# the failure that exposes it on its case: a state outside spec/sched or a
# hand-out beyond the scheduler's bounds on a spec example, or a failed
# check of a unit case, whose line names the case after FAIL.
#
# The seeds of service work run test_sched_service, whose failed check names
# the case after FAIL and its line; those of the trace replay run
# test_sched_replay, whose failure names the trace and where it departs.
#
# A seeded test runs only what exposes its seed: the unit case named after
# FAIL, or else test_spec_examples over the one spec example named
# (SMLM_SCHED_SEED_EXAMPLE), so a seed costs a fraction of a second.  Under
# the sanitizers it is built and run as the unit tests are (SMLM_SANITIZED,
# the sanitizers' options).
set(smlm_sched_miss "[a-z]+ state not a state of spec/sched")
set(smlm_sched_hand_out "a hand-out broke")
set(smlm_sched_check ".*test_sched\.c:[0-9]+")
set(smlm_service_check ".*test_sched_service\.c:[0-9]+")
set(smlm_next_turn_check ".*test_next_turn\\.c:[0-9]+")
set(smlm_replay_check ".*test_sched_replay\.c:[0-9]+")
foreach(seed_case IN ITEMS
    "first_in_line|test_sched|remainder_three_procs|${smlm_sched_miss}"
    "charge_after|test_sched|share_128_256|${smlm_sched_miss}"
    "no_period|test_sched|period_144|${smlm_sched_miss}"
    "ignore_waiting|test_sched|remainder_two_procs|${smlm_sched_miss}"
    "beyond_credit|test_sched|share_128_256|${smlm_sched_hand_out}"
    "short_hand_out|test_sched|FAIL test_one_call_a_turn|${smlm_sched_check}"
    "stop_settles|test_sched|FAIL test_stopped_worker|${smlm_sched_check}"
    "stop_polls_again|test_sched|FAIL test_stopped_worker|${smlm_sched_check}"
    "ring_from_zero|test_sched|explore_both|${smlm_sched_miss}"
    "no_carry|test_sched|explore_caps|${smlm_sched_miss}"
    "ended_waits|test_sched|explore_procs|${smlm_sched_miss}"
    "dispatch_first|test_sched|FAIL test_grant_dispatches_nothing|${smlm_sched_check}"
    "dispatch_first|test_sched|FAIL test_grant_then_wakeup|${smlm_sched_check}"
    "dispatch_first|test_sched|FAIL test_grant_then_period|${smlm_sched_check}"
    "pass_unfit|test_sched|FAIL test_remainder_fits_or_not|${smlm_sched_check}"
    "turn_first|test_sched_service|FAIL test_mandatory_goes_first|${smlm_service_check}"
    "mand_credit|test_sched_service|FAIL test_mandatory_goes_first|${smlm_service_check}"
    "judge_every_call|test_sched_service|FAIL test_turn_judged_when_next|${smlm_service_check}"
    "service_uncapped|test_sched_service|FAIL test_service_cap|${smlm_service_check}"
    "source_cursor_stuck|test_sched_service|FAIL test_sources_rotate|${smlm_service_check}"
    "no_alternation|test_sched_service|FAIL test_service_alternates|${smlm_service_check}"
    "source_missed|test_next_turn|FAIL test_same_as_a_call_a_turn|${smlm_next_turn_check}"
    "app_missed|test_next_turn|FAIL test_same_as_a_call_a_turn|${smlm_next_turn_check}"
    "mandatory_missed|test_next_turn|FAIL test_same_as_a_call_a_turn|${smlm_next_turn_check}"
    "stop_missed|test_next_turn|FAIL test_same_as_a_call_a_turn|${smlm_next_turn_check}"
    "wake_uncounted|test_next_turn|FAIL test_same_as_a_call_a_turn|${smlm_next_turn_check}"
    "sibling_missed|test_next_turn|FAIL test_same_as_a_call_a_turn|${smlm_next_turn_check}"
    "allowance_missed|test_next_turn|FAIL test_same_as_a_call_a_turn|${smlm_next_turn_check}"
    "grant_missed|test_next_turn|FAIL test_same_as_a_call_a_turn|${smlm_next_turn_check}"
    "spent_twice|test_next_turn|FAIL test_same_as_a_call_a_turn|${smlm_next_turn_check}"
    "turn_uncounted|test_next_turn|FAIL test_same_as_a_call_a_turn|${smlm_next_turn_check}"
    "stop_after_grant|test_sched_replay|FAIL test_replay|${smlm_replay_check}: Sched_witness_alarm: line [0-9]+: departs, took GRANT"
    "service_round|test_sched_replay|FAIL test_replay|${smlm_replay_check}: Sched_witness_grants: line [0-9]+: departs, took ROUND"
    "slot_cursor_stuck|test_sched_replay|FAIL test_replay|${smlm_replay_check}: Sched_broken_slot_passed_over_16: line [0-9]+: follows the loop")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 test)
	list(GET seed_case 2 case)
	list(GET seed_case 3 failure)
	string(TOUPPER "${seed}" seed_macro)
	set(name test_sched_seed_${seed})
	# A seed that several cases expose is built and run once for each.
	if(TARGET ${name})
		string(REPLACE "FAIL " "_" suffix "${case}")
		string(APPEND name ${suffix})
	endif()
	add_executable(${name} ${test}.c ${PROJECT_SOURCE_DIR}/src/sched.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_vectors smlm_sched_vectors)
	target_compile_definitions(${name} PRIVATE
	    SMLM_SCHED_SEED_${seed_macro})
	if(test STREQUAL test_sched_replay)
		target_link_libraries(${name} PRIVATE smlm_sched_traces)
	endif()
	if(case MATCHES "^FAIL (.*)$")
		set(only ${CMAKE_MATCH_1})
	else()
		set(only test_spec_examples)
		target_compile_definitions(${name} PRIVATE
		    "SMLM_SCHED_SEED_EXAMPLE=\"${case}\"")
	endif()
	add_test(NAME ${name} COMMAND ${name} ${only})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "${case}: ${failure}")
	if(SMLM_SANITIZE)
		target_compile_definitions(${name} PRIVATE SMLM_SANITIZED)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The work of a turn that begins in place: test_next_turn over a scheduler that
# counts it.
add_executable(test_next_turn_counted test_next_turn.c
    ${PROJECT_SOURCE_DIR}/src/sched.c)
target_include_directories(test_next_turn_counted PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(test_next_turn_counted PRIVATE smlm_unit smlm_tables
    smlm_vectors)
target_compile_definitions(test_next_turn_counted PRIVATE SMLM_SCHED_COUNTED)
add_test(NAME test_next_turn_counted COMMAND test_next_turn_counted)
if(SMLM_SANITIZE)
	set_tests_properties(test_next_turn_counted PROPERTIES
	    ENVIRONMENT "${sanitizer_env}")
endif()

# The work of the scheduler's decisions: test_sched over a scheduler that
# counts it (SMLM_SCHED_COUNTED).  It passes as it is, and with a decision
# before each step the counts fail, over a worked example and at a turn's end.
foreach(seeded IN ITEMS "" _seed_decide_each_step)
	set(name test_sched_counted${seeded})
	add_executable(${name} test_sched.c ${PROJECT_SOURCE_DIR}/src/sched.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_vectors smlm_sched_vectors)
	target_compile_definitions(${name} PRIVATE SMLM_SCHED_COUNTED)
	set(tests ${name})
	if(seeded)
		target_compile_definitions(${name} PRIVATE
		    SMLM_SCHED_SEED_DECIDE_EACH_STEP
		    "SMLM_SCHED_SEED_EXAMPLE=\"share_128_256\"")
		list(APPEND tests ${name}_example)
		add_test(NAME ${name} COMMAND ${name} test_work_of_a_turns_end)
		add_test(NAME ${name}_example COMMAND ${name}
		    test_spec_examples)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "FAIL test_work_of_a_turns_end: ${smlm_sched_check}")
		set_tests_properties(${name}_example PROPERTIES
		    PASS_REGULAR_EXPRESSION
		    "share_128_256: more or fewer decisions")
	else()
		add_test(NAME ${name} COMMAND ${name})
	endif()
	if(SMLM_SANITIZE)
		target_compile_definitions(${name} PRIVATE SMLM_SANITIZED)
		set_tests_properties(${tests} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The seeded faults of the write of bits (src/bit_write.h): test_bit_write
# built over a write compiled with one fault, which passes only if the named
# case fails on a check of test_bit_write.c: a finished byte merged with what
# its storage held, no test against the end of the value, a source tested
# only where a chunk starts, and chunks cut short to end on a byte of the
# destination.
foreach(seed_case IN ITEMS
    "merge_storage|test_integers"
    "no_room_test|test_room"
    "start_only|test_extent"
    "aligned_chunks|test_zeros")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	string(TOUPPER "${seed}" seed_macro)
	set(name test_bit_write_seed_${seed})
	add_executable(${name} test_bit_write.c
	    ${PROJECT_SOURCE_DIR}/src/bit_write.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables)
	target_compile_definitions(${name} PRIVATE
	    SMLM_BIT_WRITE_SEED_${seed_macro})
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_bit_write\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		target_compile_definitions(${name} PRIVATE SMLM_SANITIZED)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The seeded faults of the engine's period (src/period.h): test_period built
# over a header compiled with one fault, which passes only if the named case
# fails on a check of test_period.c: the first value past a period taken as
# in it, and periods entered one at a time however many passed.
foreach(seed IN ITEMS end_late one_step)
	string(TOUPPER "${seed}" seed_macro)
	set(name test_period_seed_${seed})
	add_executable(${name} test_period.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/include)
	target_link_libraries(${name} PRIVATE smlm_unit)
	target_compile_definitions(${name} PRIVATE
	    SMLM_PERIOD_SEED_${seed_macro})
	add_test(NAME ${name} COMMAND ${name} test_every_pair)
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL test_every_pair: .*test_period\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The seeded faults of a queue ring (src/ring.h): test_ring built over a
# ring compiled with one fault, which passes only if the named case fails
# on a check of test_ring.c: a full ring that takes one more record, a slot
# masked by the capacity, a post that publishes nothing.
foreach(seed_case IN ITEMS
    "full_late|test_full_against_empty"
    "mask_capacity|test_laps"
    "lost_publish|test_full_against_empty")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	string(TOUPPER "${seed}" seed_macro)
	set(name test_ring_seed_${seed})
	add_executable(${name} test_ring.c ${PROJECT_SOURCE_DIR}/src/ring.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/include)
	target_link_libraries(${name} PRIVATE smlm_unit)
	target_compile_definitions(${name} PRIVATE SMLM_RING_SEED_${seed_macro})
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_ring\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		target_compile_definitions(${name} PRIVATE SMLM_SANITIZED)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The seeded faults of a mailbox's ring (src/mailbox.h): test_mailbox built over
# a ring compiled with one fault, which passes only if the named case fails on
# a check of test_mailbox.c: a message padded to the ring's start, a message
# that fits exactly refused, a marker that takes room from the messages, a
# record that is one of the ring without the last byte of its second piece.
foreach(seed_case IN ITEMS
    "pad|test_every_split"
    "exact_refused|test_exact_fit"
    "split_short|test_every_split"
    "markers_charged|test_largest_behind_markers")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	string(TOUPPER "${seed}" seed_macro)
	set(name test_mailbox_seed_${seed})
	add_executable(${name} test_mailbox.c
	    ${PROJECT_SOURCE_DIR}/src/mailbox.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/include)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables)
	target_compile_definitions(${name} PRIVATE
	    SMLM_MAILBOX_SEED_${seed_macro})
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_mailbox\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		target_compile_definitions(${name} PRIVATE SMLM_SANITIZED)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The steps that spec/mailbox takes on a ring, taken by mailbox_steps on the
# ring of the archive.
add_executable(mailbox_steps mailbox_steps.c)
target_include_directories(mailbox_steps PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(mailbox_steps PRIVATE smlmicro smlm_tables)
add_test(NAME mailbox_replay COMMAND ${SMLM_RUBY}
    -I ${smlm_root}/tools/strata/lib
    ${CMAKE_CURRENT_SOURCE_DIR}/mailbox_replay.rb
    $<TARGET_FILE:mailbox_steps>)

# The seeded faults of the registration slots (src/registrations.h):
# test_registrations built over slots compiled with one fault, which passes only
# if the named case fails on a check of test_registrations.c: a slot that issues
# one token for every registration, a firing of a pending registration that is
# not counted, a slot that fired once and stays taken, a dead marker that stays
# in the ring, an age that leaves the registrations out.  Then the same test over
# slots that count the matches they play.
foreach(row IN ITEMS
    "seed_token_kept|test_reused_slot"
    "seed_firing_lost|test_merged_firings"
    "seed_once_stays|test_fires_once"
    "seed_dead_stays|test_dead_marker"
    "seed_age_of_messages|test_oldest_item"
    "counted|")
	string(REPLACE "|" ";" row "${row}")
	list(GET row 0 variant)
	list(GET row 1 case)
	string(TOUPPER "${variant}" macro)
	set(name test_registrations_${variant})
	add_executable(${name} test_registrations.c
	    ${PROJECT_SOURCE_DIR}/src/registrations.c
	    ${PROJECT_SOURCE_DIR}/src/mailbox.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/include)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables)
	target_compile_definitions(${name} PRIVATE SMLM_REGISTRATIONS_${macro})
	add_test(NAME ${name} COMMAND ${name} ${case})
	if(case)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "FAIL ${case}: .*test_registrations\\.c:[0-9]+")
	endif()
	if(SMLM_SANITIZE)
		target_compile_definitions(${name} PRIVATE SMLM_SANITIZED)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The steps that spec/mailbox takes on registrations, and its tables of tokens
# and of counted firings, taken by registration_steps on the slots of the archive.
add_executable(registration_steps registration_steps.c)
target_include_directories(registration_steps PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(registration_steps PRIVATE smlmicro smlm_tables)
add_test(NAME registration_replay COMMAND ${SMLM_RUBY}
    -I ${smlm_root}/tools/strata/lib
    ${CMAKE_CURRENT_SOURCE_DIR}/registration_replay.rb
    $<TARGET_FILE:registration_steps>)

# The seeded faults of the shape operands and the field load:
# a test built over a runtime compiled with one rule dropped, which passes
# only if the named case fails on the program or check that the rule
# decides: admission that ignores a row's accepted kinds admits a field
# store into a constructor, admission without the field rule admits a load
# past its shape's payload, admission summing a field's extent in 8 bits
# admits index 255, admission that counts its map from the start of the code
# section marks a later function's starts past the memory it was lent, admission without the payload's span admits an
# allocation whose payload runs past the frame, admission that leaves the
# length slot out of an allocation of computed length's span admits one
# whose element ends one slot past the frame, admission without the
# element's span admits a load whose element ends one slot past the frame,
# a creation priced by its
# row's cost alone runs a step that the creation price would not fit, an
# allocation that continues any creation under way faults with no Bounds,
# a field load without its bound reads past a pair's payload, a tag load
# of any kind reads a closure's, a writing funnel that takes an object of
# the constant section writes into the block from a store, an element
# store and a freeze naming a constant, an element row without the index
# test reads past an
# array's count, a freeze that accepts any object of the table changes an
# array of another shape, a closure call that accepts any object of the
# table calls an array and a constructor, a region allocation whose room
# ends at the end of the scratch passes its region's ceiling, a collector
# that walks no scratch object loses a heap object that only a region
# object reaches, a collector that walks only the innermost region loses
# one that only an outer region's object reaches, a collector that does not
# assert Older lets a heap object name a scratch object, and a verifier that carries
# the balance past every edge target passes the allocation at a
# conditional branch's target, a verifier that takes any image word in the
# constant section for a start passes a reference into the middle of a
# constant, and admission whose extent test is one word too generous admits
# a constant whose payload runs one word past the section; a creation that
# is not refused while a build is open writes over the build's bytes, a write
# of a build that leaves its words' start bits publishes a word that a forged
# reference can name, and a seal without the test of the position publishes
# a value short of its size.
foreach(seed_case IN ITEMS
    "verifier|skip_target|test_verifier|test_vectors|reservation_branch"
    "verifier|any_image_word|test_verifier|test_constant_vectors|reference_inside"
    "admission|extent_one_past|test_admission|test_constant_vectors|incomplete"
    "admission|any_kind|test_admission|test_vectors|fields_store_constructor"
    "admission|no_queue_rule|test_admission|test_vectors|said_without_queue"
    "admission|no_field_rule|test_admission|test_vectors|fields_load_past_payload"
    "admission|narrow_sum|test_admission|test_vectors|fields_load_index_255"
    "admission|no_payload_rule|test_admission|test_vectors|allocation_payload_past_frame"
    "admission|no_length_slot|test_admission|test_vectors|computed_allocation_past_frame"
    "admission|no_element_rule|test_admission|test_vectors|elements_value_past_frame"
    "admission|no_index_rule|test_admission|test_vectors|elements_index_past_frame"
    "admission|any_stated_element|test_admission|test_vectors|word_elements_packed"
    "admission|section_map|test_admission|test_map_of_one_function|test_admission\.c:[0-9]+"
    "admission|row_price|test_object|test_step_alloc_price|test_object\.c:[0-9]+"
    "object|any_owner|test_object|test_step_alloc_other_owner|test_object\.c:[0-9]+"
    "object|no_load_bound|test_object|test_load_past_size|test_object\.c:[0-9]+"
    "object|no_start_bit|test_object|test_step_interior_words|test_object\.c:[0-9]+"
    "object|tag_any_kind|test_object|test_step_tag_faults|test_object\\.c:[0-9]+"
    "object|no_room_test|test_object|test_step_alloc_heap_limit|test_object\\.c:[0-9]+"
    "object|room_while_pending|test_object|test_step_alloc_other_owner|test_object\\.c:[0-9]+"
    "object|whole_any_size|test_object|test_step_alloc_stopped_after_every_step|test_object\\.c:[0-9]+"
    "object|whole_any_count|test_object|test_step_array_of_each_length|test_object\\.c:[0-9]+"
    "object|any_shape|test_object|test_step_field_load_other_shape|test_object\\.c:[0-9]+"
    "object|range_one_past|test_object|test_resolver_refusals|test_object\\.c:[0-9]+"
    "object|never_always|test_object|test_collect_always_regions|test_object\\.c:[0-9]+"
    "object|next_starts_kept|test_object|test_step_alloc_starts|test_object\\.c:[0-9]+"
    "object|starts_kept|test_object|test_step_reserve_and_alloc|test_object\\.c:[0-9]+"
    "object|write_image|test_object|test_step_constant_writes_fault|test_object\.c:[0-9]+"
    "object|no_element_bound|test_object|test_step_element_faults|test_object\\.c:[0-9]+"
    "object|freeze_any_object|test_object|test_step_freeze_faults|test_object\.c:[0-9]+"
    "object|call_any_object|test_object|test_step_closure_call_faults|test_object\.c:[0-9]+"
    "object|scratch_end|test_object|test_step_region_ceiling|test_object\.c:[0-9]+"
    "object|top_frame_only|test_object|test_collect_survivors|test_object\.c:[0-9]+"
    "object|any_record|test_object|test_collect_refuses_frames|test_object\.c:[0-9]+"
    "object|destination_past|test_object|test_collect_survivors|test_object\.c:[0-9]+"
    "object|no_walk|test_object|test_collect_walk|test_object\.c:[0-9]+"
    "object|no_scratch_walk|test_object|test_collect_region_reference|test_object\.c:[0-9]+"
    "object|innermost_only|test_object|test_collect_nested_regions|test_object\.c:[0-9]+"
    "object|no_older|test_object|test_collect_older|test_object\.c:[0-9]+"
    "object|fill_dropped|test_object|test_collect_in_steps|test_object\.c:[0-9]+"
    "object|move_dropped|test_object|test_collect_in_steps|test_object\.c:[0-9]+"
    "object|header_reread|test_object|test_collect_in_steps|test_object\.c:[0-9]+"
    "object|stretch_one|test_object|test_collect_units_bounded|test_object\.c:[0-9]+"
    "object|chunk_one|test_object|test_collect_units_bounded|test_object\.c:[0-9]+"
    "object|whole_payload|test_object|test_collect_units_bounded|test_object\.c:[0-9]+"
    "object|whole_bitmap|test_object|test_collect_sparse|test_object\\.c:[0-9]+"
    "object|run_skips|test_object|test_collect_sparse|test_object\\.c:[0-9]+"
    "object|cross_phase|test_object|test_collect_in_steps|test_object\.c:[0-9]+"
    "steps|phase_unpaid|test_object|test_step_collect_in_turns|test_object\.c:[0-9]+"
    "steps|pc_early|test_object|test_step_collect_in_turns|test_object\.c:[0-9]+"
    "object|change_mid_collection|test_object|test_collection_refuses_changes|test_object\.c:[0-9]+"
    "object|pack_mid_collection|test_object|test_packing_room|test_object\.c:[0-9]+"
    "object|pending_outlives|test_object|test_packing_room|test_object\.c:[0-9]+"
    "object|store_mid_collection|test_object|test_step_store_mid_collection|test_object\.c:[0-9]+"
    "object|create_under_build|test_build|test_build_refuses_moves|test_build\.c:[0-9]+"
    "object|build_starts_kept|test_build|test_build_every_length|test_build\.c:[0-9]+"
    "object|seal_short|test_build|test_build_steps_refused|test_build\.c:[0-9]+"
    "object|source_kept|test_build|test_step_copy_moved_source|test_build\.c:[0-9]+"
    "object|append_past|test_build|test_append_every_fill|test_build\.c:[0-9]+"
    "object|append_swapped|test_build|test_append_every_fill|test_build\.c:[0-9]+"
    "object|append_counted|test_build|test_step_append_counts|test_build\.c:[0-9]+"
    "object|append_left_open|test_build|test_step_append_refused|test_build\.c:[0-9]+"
    "bit_write|start_only|test_build|test_step_bulk_refused|test_build\.c:[0-9]+"
    "bit_write|last_short|test_build|test_step_bulk_any_pause|test_build\.c:[0-9]+"
    "steps|resolve_twice|test_build|test_step_bulk_any_pause|test_build\.c:[0-9]+"
    "steps|chunk_unpaid|test_build|test_step_copy_charge|test_build\.c:[0-9]+")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 module)
	list(GET seed_case 1 seed)
	list(GET seed_case 2 test)
	list(GET seed_case 3 case)
	list(GET seed_case 4 failure)
	string(TOUPPER "${module}_seed_${seed}" seed_macro)
	set(archive smlmicro_seed_${seed})
	set(dispatch ${SMLM_DISPATCH_DEFINITION})
	if(test STREQUAL test_build)
		# Its programs run under each strategy by name.
		list(APPEND dispatch SMLM_EVERY_DISPATCH)
	endif()
	smlm_runtime_archive(${archive} ${dispatch} SMLM_${seed_macro})
	set(name ${test}_seed_${seed})
	add_executable(${name} ${test}.c)
	target_compile_definitions(${name} PRIVATE ${dispatch})
	if(test STREQUAL test_object)
		target_sources(${name} PRIVATE shadow.c)
	endif()
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_vectors ${archive})
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*${failure}")
	if(SMLM_SANITIZE)
		target_compile_definitions(${name} PRIVATE SMLM_SANITIZED)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()
if(SMLM_SANITIZE)
	# The test lends exactly the need, so ASan reports the first mark past it.
	set_tests_properties(test_admission_seed_section_map PROPERTIES
	    PASS_REGULAR_EXPRESSION "heap-buffer-overflow")
endif()

# The 32-bit x86 build and the x87.  steps.h refuses a build whose arithmetic
# is the x87's, all of it
# (-mno-sse) or that of reals (-mno-sse2).  test_process runs the float
# vectors with the x87 precision control set (SMLM_TEST_X87_PRECISION), and
# each seeded build passes only if a float vector fails: one computing with
# the x87 under 64-bit precision rounds a real sum twice, and one converting
# a u64 with C's conversion under 53-bit precision rounds through a 53-bit
# intermediate.
if(SMLM_X86_32)
	separate_arguments(c_flags UNIX_COMMAND "${CMAKE_C_FLAGS}")
	set(x87_check ${CMAKE_C_COMPILER} ${c_flags} ${SMLM_C_STANDARD}
	    -fsyntax-only ${SMLM_FREESTANDING} -I${PROJECT_SOURCE_DIR}/src
	    -I${PROJECT_SOURCE_DIR}/include -I${smlm_tables_dir}
	    -D${SMLM_DISPATCH_DEFINITION})
	list(JOIN x87_check "|" x87_check)
	# The x87 for every float (-mno-sse leaves -mfpmath=sse no unit, so the
	# x87 is named), and SSE without SSE2, which keeps reals on the x87.
	set(x87_flags -mno-sse -mfpmath=387)
	list(JOIN x87_flags "|" x87_joined)
	add_test(NAME float_x87_refused COMMAND ${CMAKE_COMMAND}
	    "-DCOMMAND=${x87_check}|${x87_joined}"
	    -DSOURCE=${PROJECT_SOURCE_DIR}/src/interp.c
	    "-DEXPECT=evaluated in its declared type"
	    -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_compile_error.cmake)
	add_test(NAME float_sse_without_sse2_refused COMMAND ${CMAKE_COMMAND}
	    "-DCOMMAND=${x87_check}|-mno-sse2"
	    -DSOURCE=${PROJECT_SOURCE_DIR}/src/interp.c
	    "-DEXPECT=compute both formats with SSE2"
	    -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_compile_error.cmake)

	target_compile_definitions(test_process PRIVATE
	    SMLM_TEST_X87_PRECISION=53)
	foreach(seed_precision IN ITEMS "x87|64" "cast|53")
		string(REPLACE "|" ";" seed_precision "${seed_precision}")
		list(GET seed_precision 0 seed)
		list(GET seed_precision 1 precision)
		string(TOUPPER "${seed}" seed_macro)
		set(archive smlmicro_seed_${seed})
		smlm_runtime_archive(${archive} ${SMLM_DISPATCH_DEFINITION}
		    SMLM_EVERY_DISPATCH SMLM_STEPS_SEED_${seed_macro})
		if(seed STREQUAL "x87")
			target_compile_options(${archive} PRIVATE ${x87_flags})
		endif()
		set(name test_process_seed_${seed})
		add_executable(${name} test_process.c support.c strategies.c)
		target_include_directories(${name} PRIVATE
		    ${PROJECT_SOURCE_DIR}/src)
		target_link_libraries(${name} PRIVATE smlm_unit ${archive}
		    smlm_tables smlm_vectors)
		target_compile_definitions(${name} PRIVATE SMLM_EVERY_DISPATCH
		    SMLM_TEST_X87_PRECISION=${precision})
		add_test(NAME ${name} COMMAND ${name} test_runs)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "test_process: isa/[a-z_/]*float_vectors_[0-9]+ under")
	endforeach()
endif()

# The host's own square root, in a library of its own on Linux.
target_link_libraries(test_soft_sqrt PRIVATE m)

# The runtime as a core with no square root instruction builds it, the roots
# of both formats its own (SMLM_CORE_SQRT none), and with fuel paid as on a
# core without a borrow flag (SMLM_NO_BORROW_FLAG): the process vectors, the
# float vectors among them, run against it on this host under every strategy,
# as test_process runs them against the archive with the host's square root.
# Its computed-goto loop holds the common steps alone (SMLM_LOOP_IN_RAM), as a
# core that runs the loop from RAM builds it, in the loop's smaller form: the host shows that the steps
# outside it answer alike, and nothing of where the code lies.
# test_soft_sqrt compares the runtime's own square root with this host's
# correctly rounded one.
if(NOT SMLM_CORE_SQRT STREQUAL none)
	smlm_runtime_archive(smlmicro_own_sqrt ${SMLM_DISPATCH_DEFINITION}
	    SMLM_EVERY_DISPATCH SMLM_OWN_SQRT32 SMLM_OWN_SQRT64
	    SMLM_NO_BORROW_FLAG SMLM_LOOP_IN_RAM SMLM_SMALL_LOOP)
	add_executable(test_process_own_sqrt test_process.c support.c
	    strategies.c)
	target_include_directories(test_process_own_sqrt PRIVATE
	    ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(test_process_own_sqrt PRIVATE smlm_unit
	    smlmicro_own_sqrt smlm_tables smlm_vectors)
	target_compile_definitions(test_process_own_sqrt PRIVATE
	    SMLM_EVERY_DISPATCH)
	if(SMLM_X86_32)
		target_compile_definitions(test_process_own_sqrt PRIVATE
		    SMLM_TEST_X87_PRECISION=53)
	endif()
	add_test(NAME test_process_own_sqrt COMMAND test_process_own_sqrt)
	# The host's reference root of a real, rounded once with SSE2 and
	# never twice through the x87.
	if(SMLM_X86_32)
		target_compile_options(test_soft_sqrt PRIVATE -msse2 -mfpmath=sse)
	endif()
	if(SMLM_SANITIZE)
		set_tests_properties(test_process_own_sqrt PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endif()

# test_smlm_verify runs the smlm-verify tool (runtime/CMakeLists.txt) as a
# program, in directories of its own under this build directory.
add_dependencies(test_smlm_verify smlm-verify)
target_compile_definitions(test_smlm_verify PRIVATE
    "SMLM_VERIFY_TOOL=\"$<TARGET_FILE:smlm-verify>\""
    "SMLM_TEST_DIR=\"${CMAKE_CURRENT_BINARY_DIR}\"")

# The root-map check of the host tests, test code only: no
# runtime archive holds it.  test_object runs its cases; its seeded build
# has the shadow forget the reference a creation writes, so the check
# reports a listed slot as a scalar and cannot be one that never reports.
target_sources(test_object PRIVATE shadow.c)
add_executable(test_object_seed_shadow_forgets test_object.c shadow.c)
target_include_directories(test_object_seed_shadow_forgets PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(test_object_seed_shadow_forgets PRIVATE smlm_unit
    smlm_tables smlm_vectors smlm_trace_readers smlmicro)
target_compile_definitions(test_object_seed_shadow_forgets PRIVATE
    SMLM_SHADOW_SEED_FORGET_WRITE)
add_test(NAME test_object_seed_shadow_forgets
    COMMAND test_object_seed_shadow_forgets test_shadow_agrees)
set_tests_properties(test_object_seed_shadow_forgets PROPERTIES
    PASS_REGULAR_EXPRESSION "FAIL test_shadow_agrees: .*test_object\.c:[0-9]+")

# The debug profile's poisoning of released scratch, tested whatever profile
# the main archive is: test_object's region cases against an archive of the
# debug profile, and its seeded build, which leaves one released word
# unpoisoned, must fail test_step_region_poisoning.
foreach(variant IN ITEMS profile_debug profile_debug_seed_poison_short)
	set(definitions SMLM_PROFILE_DEBUG)
	if(variant STREQUAL profile_debug_seed_poison_short)
		list(APPEND definitions SMLM_OBJECT_SEED_POISON_SHORT)
	endif()
	smlm_runtime_archive(smlmicro_${variant} ${SMLM_DISPATCH_DEFINITION}
	    ${definitions})
	add_executable(test_object_${variant} test_object.c shadow.c)
	target_include_directories(test_object_${variant} PRIVATE
	    ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(test_object_${variant} PRIVATE smlm_unit
	    smlm_tables smlm_vectors smlm_trace_readers smlmicro_${variant})
	target_compile_definitions(test_object_${variant} PRIVATE
	    SMLM_PROFILE_DEBUG)
	if(SMLM_SANITIZE)
		target_compile_definitions(test_object_${variant} PRIVATE
		    SMLM_SANITIZED)
	endif()
endforeach()
add_test(NAME test_object_profile_debug COMMAND test_object_profile_debug)
add_test(NAME test_object_profile_debug_seed_poison_short
    COMMAND test_object_profile_debug_seed_poison_short
    test_step_region_poisoning)
set_tests_properties(test_object_profile_debug_seed_poison_short PROPERTIES
    PASS_REGULAR_EXPRESSION
    "FAIL test_step_region_poisoning: .*test_object\.c:[0-9]+")
if(SMLM_SANITIZE)
	set_tests_properties(test_object_profile_debug
	    test_object_profile_debug_seed_poison_short PROPERTIES
	    ENVIRONMENT "${sanitizer_env}")
endif()

# The differential test runner (differential_runner.c), which the compiler's
# differential harness runs (make check-differential): a program of the host
# test build, never installed or staged beside the tools.  Its seeded build
# makes one strategy spend one more fuel, so the harness sees the runner
# catch strategies that disagree.
#
# Its archive is one that stresses the collector, so the object memory has
# another layout than the test libraries' archive: it compiles the test
# support itself.
smlm_runtime_archive(smlmicro_differential ${SMLM_DISPATCH_DEFINITION}
    SMLM_EVERY_DISPATCH SMLM_STRESS_COLLECT)
target_compile_definitions(smlmicro_differential INTERFACE
    SMLM_STRESS_COLLECT)
foreach(runner IN ITEMS differential_runner differential_runner_seeded)
	add_executable(${runner} differential_runner.c runner_start.c shadow.c
	    support.c strategies.c unit.c instr.c memory.c assembly.c)
	target_include_directories(${runner} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${runner} PRIVATE smlm_section_file
	    smlmicro_differential smlm_tables)
	target_compile_definitions(${runner} PRIVATE SMLM_EVERY_DISPATCH)
endforeach()
target_compile_definitions(differential_runner_seeded PRIVATE
    SMLM_DIFFERENTIAL_SEED_DISAGREE)
# At the runner's cap on fuel, over sections that
# differential_runner_sections.c writes: a program whose last step spends the
# last of the cap ends under every strategy and schedule, one whose last step
# costs one more than is left gives no verdict, and a strategy that cannot
# pay the last step of the first program disagrees with one that can.
add_executable(differential_runner_sections differential_runner_sections.c)
target_link_libraries(differential_runner_sections PRIVATE smlm_test_base
    smlm_tables)
set(fuel_cap 1048576)
set(cap_sections ${CMAKE_CURRENT_BINARY_DIR}/cap_sections)
add_test(NAME differential_runner_sections_dir COMMAND ${CMAKE_COMMAND}
    -E make_directory ${cap_sections})
add_test(NAME differential_runner_sections COMMAND
    differential_runner_sections ${cap_sections} ${fuel_cap})
set_tests_properties(differential_runner_sections_dir PROPERTIES
    FIXTURES_SETUP cap_sections_dir)
set_tests_properties(differential_runner_sections PROPERTIES
    FIXTURES_REQUIRED cap_sections_dir FIXTURES_SETUP cap_sections)
foreach(case_expect IN ITEMS
    "differential_runner|at_cap|^returned 00000000 fuel ${fuel_cap} loads 0 "
    "differential_runner|past_cap|^no verdict: fuel cap\n$"
    "differential_runner_seeded|at_cap|^disagree: tail, schedule 0: capped ")
	string(REPLACE "|" ";" case_expect "${case_expect}")
	list(GET case_expect 0 runner)
	list(GET case_expect 1 case)
	list(GET case_expect 2 expect)
	set(empty ${cap_sections}/empty)
	add_test(NAME ${runner}_${case} COMMAND ${runner}
	    ${cap_sections}/functions ${cap_sections}/${case} ${empty} ${empty}
	    ${empty} 1)
	set_tests_properties(${runner}_${case} PROPERTIES
	    FIXTURES_REQUIRED cap_sections PASS_REGULAR_EXPRESSION "${expect}")
	if(SMLM_SANITIZE)
		set_tests_properties(${runner}_${case} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()
# Its NaN-test seeded build runs a runtime whose float steps keep the NaN
# a core gives (src/steps.h, SMLM_STEPS_SEED_NAN_TEST), so the harness sees
# its float programs catch a step that does not make a NaN canonical.  It
# compiles the test support itself, as the x87 seeds do, so the seeded
# archive is the only runtime it links.
smlm_runtime_archive(smlmicro_seed_nan_test ${SMLM_DISPATCH_DEFINITION}
    SMLM_EVERY_DISPATCH SMLM_STEPS_SEED_NAN_TEST)
add_executable(differential_runner_seeded_nan differential_runner.c
    runner_start.c shadow.c support.c strategies.c)
target_include_directories(differential_runner_seeded_nan PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(differential_runner_seeded_nan PRIVATE
    smlm_section_file smlm_test_base smlmicro_seed_nan_test smlm_tables)
target_compile_definitions(differential_runner_seeded_nan PRIVATE
    SMLM_EVERY_DISPATCH)
# Its window-seeded build runs the runtime whose window load tests only that
# a window starts inside its owner (the start_only archive of the window
# seeds below), so the harness sees its forged views catch a load that
# reads the byte behind a view's owner.
add_executable(differential_runner_seeded_start_only differential_runner.c
    runner_start.c shadow.c support.c strategies.c)
target_include_directories(differential_runner_seeded_start_only PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(differential_runner_seeded_start_only PRIVATE
    smlm_section_file smlm_test_base smlmicro_window_seed_start_only
    smlm_tables)
target_compile_definitions(differential_runner_seeded_start_only PRIVATE
    SMLM_EVERY_DISPATCH)

# The seeded faults of the window load (src/steps.h), the first four in its
# leg for every window (window_bits()), where the cases below catch them, and
# the others in its short way:
# test_window over a runtime that resolves the owner twice in each load,
# which the work its matrix counts exposes, and over one that tests only
# that a window starts inside its owner, whose overrun by one bit then
# gives a value where its owner-end case expects Bounds; over one whose
# range test lets a window end up to a byte past its owner, which the
# whole-byte case exposes; over one that gives the bytes of a 16-bit
# window in the other order; over two whose short way for whole bytes
# lets them end one past a byte string, or takes a bit string, whose count is
# of bits, for one; over one whose place wraps onto the first byte;
# and over one that takes a byte before the first for one of the string.  Each passes only if the case it names fails.
foreach(seed_case IN ITEMS "resolve_twice|test_window_every_start_and_width"
    "start_only|test_window_owner_end"
    "range_byte_short|test_window_whole_byte_widths"
    "bytes_exchanged|test_window_whole_byte_widths"
    "bytes_one_past|test_window_whole_byte_widths"
    "bytes_of_any|test_window_owner_end"
    "bytes_wrap|test_window_offset_wraps"
    "byte_index_wraps|test_window_byte_at")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	string(TOUPPER "${seed}" seed_macro)
	set(name test_window_seed_${seed})
	smlm_runtime_archive(smlmicro_window_seed_${seed}
	    ${SMLM_DISPATCH_DEFINITION} SMLM_EVERY_DISPATCH
	    SMLM_STEPS_SEED_${seed_macro})
	add_executable(${name} test_window.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlmicro_window_seed_${seed})
	target_compile_definitions(${name} PRIVATE SMLM_EVERY_DISPATCH)
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_window\.c:[0-9]+")
	if(SMLM_SANITIZE)
		target_compile_definitions(${name} PRIVATE SMLM_SANITIZED)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The bench runner (bench_runner.c), which times nothing itself: a harness
# times it running a benchmark's image.  A program of the host test build,
# never installed or staged beside the tools, built once for each dispatch
# strategy against an archive with the definitions of smlmicro, the archive
# that ships, but that strategy.  Its tests run, under each strategy, an
# image that returns 42 and a malformed image the container reader refuses,
# written by bench_runner_images.c.
add_executable(bench_runner_images bench_runner_images.c)
target_include_directories(bench_runner_images PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(bench_runner_images PRIVATE smlm_unit smlm_vectors
    smlm_container_samples smlmicro smlm_tables)
set(bench_images ${CMAKE_CURRENT_BINARY_DIR}/bench_images)
add_test(NAME bench_runner_images COMMAND ${CMAKE_COMMAND} -E make_directory
    ${bench_images})
add_test(NAME bench_runner_images_written COMMAND bench_runner_images
    ${bench_images})
set_tests_properties(bench_runner_images PROPERTIES
    FIXTURES_SETUP bench_images_dir)
set_tests_properties(bench_runner_images_written PROPERTIES
    FIXTURES_REQUIRED bench_images_dir FIXTURES_SETUP bench_images)
foreach(strategy IN LISTS SMLM_DISPATCH_STRATEGIES)
	string(TOUPPER ${strategy} strategy_upper)
	smlm_runtime_archive(smlmicro_bench_${strategy}
	    SMLM_DISPATCH_IS_${strategy_upper})
	set(name bench_runner_${strategy})
	add_executable(${name} bench_runner.c runner_start.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_section_file
	    smlmicro_bench_${strategy} smlm_tables)
	add_test(NAME ${name}_returns COMMAND ${name}
	    ${bench_images}/returns.img)
	set_tests_properties(${name}_returns PROPERTIES
	    FIXTURES_REQUIRED bench_images PASS_REGULAR_EXPRESSION
	    "^returned 0000002a fuel [1-9][0-9]* heap_bytes 4194304 collections 0 objects_allocated uncounted\n$")
	add_test(NAME ${name}_refuses_malformed COMMAND ${name}
	    ${bench_images}/malformed.img)
	set_tests_properties(${name}_refuses_malformed PROPERTIES
	    FIXTURES_REQUIRED bench_images PASS_REGULAR_EXPRESSION
	    "^refused at container: rule [1-9][0-9]*\n$")
	if(SMLM_SANITIZE)
		set_tests_properties(${name}_returns
		    ${name}_refuses_malformed PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The bench counter: the bench runner over the runtime that counts the
# instructions a run starts, for a board's measurement of cycles per step
# and for the listing of a benchmark's code with each instruction's starts.
# Its test lists starts.img, whose starts are known by hand.
# Each seed's test expects the listing its seeded fault gives: operand B listed
# as an instruction, and the starts of the last call alone.
set(starts_ended "faulted divide_by_zero fuel 27007 heap_bytes 4194304 collections 0 objects_allocated uncounted")
string(CONCAT starts_listed
    "^${starts_ended} steps 15006\n"
    "0 LI 0 0 3000 0 1\n4 LI 1 0 0 0 1\n8 LI 2 0 1 0 1\n"
    "12 CALL 4 0 1 0 3000\n16 SUB 0 2 0 0 3000\n19 MOV 16 0 0 0 3000\n"
    "22 JNZ 0 0 -10 0 3000\n26 JNZ 1 0 8 0 1\n30 YIELD 0 0 0 0 1\n"
    "31 DIVU 2 1 0 0 1\n34 RET 0 1 0 0 0\n37 RET 0 0 0 0 3000\n$")
set(starts_listed_seed_operand
    "\n16 SUB 0 2 0 0 3000\n18 MOV 2 16 0 0 0\n")
set(starts_listed_seed_last_call
    " steps 1\n0 LI 0 0 3000 0 0\n.*\n31 DIVU 2 1 0 0 1\n")
foreach(seed IN ITEMS "" _seed_operand _seed_last_call)
	set(name bench_counter${seed})
	add_executable(${name} bench_runner.c instr.c runner_start.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_compile_definitions(${name} PRIVATE SMLM_EVERY_DISPATCH)
	if(seed)
		string(TOUPPER "SMLM_RUNNER${seed}" seed_macro)
		target_compile_definitions(${name} PRIVATE ${seed_macro})
	endif()
	target_link_libraries(${name} PRIVATE smlm_section_file
	    smlmicro_counting smlm_tables)
	add_test(NAME ${name}_starts COMMAND ${name} --starts
	    ${bench_images}/starts.img)
	set_tests_properties(${name}_starts PROPERTIES
	    FIXTURES_REQUIRED bench_images
	    PASS_REGULAR_EXPRESSION "${starts_listed${seed}}")
	if(SMLM_SANITIZE)
		set_tests_properties(${name}_starts PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The fuzz target of the collector (fuzz_collector.h), for fuzz_collector_replay,
# which runs the seed corpus and the committed findings, for
# fuzz_collector_seeds, which writes the corpus out for a fuzzing engine, and
# for the engine itself.  Its archive is the differential runner's, whose object
# memory has another layout than the test libraries' archive, and its programs
# are longer than a test's: it compiles the test support itself.
set(fuzz_collector_sources
    ${CMAKE_CURRENT_SOURCE_DIR}/fuzz_collector.c
    ${CMAKE_CURRENT_SOURCE_DIR}/collector_program.c
    ${CMAKE_CURRENT_SOURCE_DIR}/assembly.c
    ${CMAKE_CURRENT_SOURCE_DIR}/support.c)
set(fuzz_collector_limits SMLM_ASM_BYTES=8192 SMLM_ASM_LABELS=512
    SMLM_ASM_BRANCHES=512)
function(smlm_fuzz_collector name archive)
	add_executable(${name} ${ARGN} ${fuzz_collector_sources})
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_compile_definitions(${name} PRIVATE SMLM_EVERY_DISPATCH
	    ${fuzz_collector_limits})
	if(SMLM_SANITIZE)
		target_compile_definitions(${name} PRIVATE SMLM_SANITIZED)
	endif()
	target_link_libraries(${name} PRIVATE ${archive} smlm_tables)
endfunction()

# The replay, and one of the runtime with each of three faults of the collector,
# which the seed corpus alone must find: the frames below the top one are no
# roots, a slot is given the destination of its object twice, and an object's
# size is read again after a move has written over its header.
foreach(seed IN ITEMS "" top_frame_only updated_twice header_reread)
	set(name fuzz_collector_replay)
	set(archive smlmicro_differential)
	if(seed)
		string(APPEND name "_seed_${seed}")
		set(archive smlmicro_collector_seed_${seed})
		string(TOUPPER ${seed} seed_macro)
		smlm_runtime_archive(${archive} ${SMLM_DISPATCH_DEFINITION}
		    SMLM_EVERY_DISPATCH SMLM_STRESS_COLLECT
		    SMLM_OBJECT_SEED_${seed_macro})
		target_compile_definitions(${archive} INTERFACE
		    SMLM_STRESS_COLLECT)
	endif()
	smlm_fuzz_collector(${name} ${archive} fuzz_collector_replay.c unit.c)
	target_compile_definitions(${name} PRIVATE
	    "SMLM_FUZZ_COLLECTOR_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/collector\"")
	add_test(NAME ${name} COMMAND ${name})
	if(seed)
		set_tests_properties(${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION
		    "fuzz_collector: a promise broke: ")
	endif()
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()
add_executable(fuzz_collector_seeds fuzz_collector_seeds.c)
target_include_directories(fuzz_collector_seeds PRIVATE
    ${PROJECT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/include)
target_compile_definitions(fuzz_collector_seeds PRIVATE SMLM_EVERY_DISPATCH)
target_link_libraries(fuzz_collector_seeds PRIVATE smlm_tables)

# The engine runner (engine_runner.c), which runs an image through the load
# and the engine and prints what its process returned, for the end-to-end
# test of compiled programs; engine_runner_collects does so with a
# collection at every collection point.
smlm_runtime_archive(smlmicro_collects SMLM_DISPATCH_IS_SWITCH
    SMLM_STRESS_COLLECT)
target_compile_definitions(smlmicro_collects INTERFACE SMLM_STRESS_COLLECT)
# The heap that moves at every collection (test_collect_moves), and a seed for
# each place in which a collection could leave a reference as it was: a slot
# of a frame, a field of a heap object, a field of a scratch object.
foreach(seed IN ITEMS "" slot_kept field_kept scratch_kept)
	set(name test_object_moves)
	set(archive smlmicro_collects)
	if(seed)
		set(name test_object_moves_${seed})
		set(archive smlmicro_collects_${seed})
		string(TOUPPER ${seed} seed_macro)
		smlm_runtime_archive(${archive} SMLM_DISPATCH_IS_SWITCH
		    SMLM_STRESS_COLLECT SMLM_OBJECT_SEED_${seed_macro})
		target_compile_definitions(${archive} INTERFACE
		    SMLM_STRESS_COLLECT)
	endif()
	add_executable(${name} test_object.c shadow.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables smlm_vectors
	    smlm_trace_readers ${archive})
	add_test(NAME ${name} COMMAND ${name} test_collect_moves)
	if(seed)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "FAIL test_collect_moves: .*test_object\\.c:[0-9]+")
	endif()
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()
# The devices of the runners (runner_devices.h).
add_library(smlm_runner_devices INTERFACE)
target_sources(smlm_runner_devices INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_bluetooth.c
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_color_screen.c
    ${CMAKE_CURRENT_SOURCE_DIR}/st7789_model.c
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_devices.c
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_pulse.c
    ${PROJECT_SOURCE_DIR}/ports/page/dht.c
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_screen.c
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_air.c
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_lcd.c
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_light.c
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_microphone.c
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_field.c
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_motion.c
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_radio.c
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_voice.c
    ${PROJECT_SOURCE_DIR}/ports/page/parrot.c
    ${PROJECT_SOURCE_DIR}/ports/bluetooth/messages_device.c
    ${PROJECT_SOURCE_DIR}/ports/bluetooth/messages.c
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_sensor.c
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_sound.c
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_store.c
    ${smlm_samples_output_sources}
    ${smlm_samples_input_sources}
    ${CMAKE_CURRENT_SOURCE_DIR}/runner_streams.c
    ${PROJECT_SOURCE_DIR}/ports/page/ssd1306.c)
target_include_directories(smlm_runner_devices INTERFACE
    ${PROJECT_SOURCE_DIR}/ports/bus ${PROJECT_SOURCE_DIR}/ports/page
    ${PROJECT_SOURCE_DIR}/ports/pins)
target_link_libraries(smlm_runner_devices INTERFACE smlm_bluetooth_check
    smlm_bluetooth_devices smlm_radio_message_vectors smlm_store_devices smlm_kinds)
add_executable(engine_runner engine_runner.c engine_start.c)
target_link_libraries(engine_runner PRIVATE smlmicro)
add_executable(engine_runner_collects engine_runner.c engine_start.c)
target_link_libraries(engine_runner_collects PRIVATE smlmicro_collects)
foreach(name engine_runner engine_runner_collects)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_section_file smlm_tables
	    smlm_runner_devices)
endforeach()

# The runners that bench/profile.rb makes a strategy's profile with: the engine
# runner and the runner of every step (profile_steps.c), over the archive a
# firmware links, compiled to count what runs (cmake/profile.cmake).  Built for
# that alone.  As for a core without an FPU, so that the profile names the
# runtime's own square roots, which such a core's build has.
if(NOT SMLM_SANITIZE)
	foreach(strategy IN LISTS SMLM_DISPATCH_STRATEGIES)
		string(TOUPPER "${strategy}" upper)
		set(archive smlmicro_profiling_${strategy})
		smlm_runtime_archive(${archive} SMLM_DISPATCH_IS_${upper}
		    SMLM_OWN_SQRT32 SMLM_OWN_SQRT64 SMLM_LOOP_IN_RAM)
		target_compile_options(${archive} PRIVATE
		    -fprofile-instr-generate)
		add_executable(profile_images_${strategy} engine_runner.c
		    engine_start.c)
		target_link_libraries(profile_images_${strategy} PRIVATE
		    smlm_section_file smlm_runner_devices)
		target_compile_definitions(profile_images_${strategy} PRIVATE
		    SMLM_RUNNER_PROFILED)
		add_executable(profile_steps_${strategy} profile_steps.c)
		target_link_libraries(profile_steps_${strategy} PRIVATE
		    smlm_unit smlm_vectors)
		foreach(runner IN ITEMS profile_images_${strategy}
		    profile_steps_${strategy})
			target_include_directories(${runner} PRIVATE
			    ${PROJECT_SOURCE_DIR}/src)
			target_link_libraries(${runner} PRIVATE ${archive}
			    smlm_tables)
			target_link_options(${runner} PRIVATE
			    -fprofile-instr-generate)
			set_target_properties(${runner} PROPERTIES
			    EXCLUDE_FROM_ALL ON)
		endforeach()
		set_target_properties(${archive} PROPERTIES EXCLUDE_FROM_ALL ON)
	endforeach()
endif()

# The bench tracer (step_trace.c): the bench counter that also puts each step
# into the classes of avoidable work of tools/avoidable-work, with object
# memory enough that no traced program collects.  Its images are small
# programs whose steps are counted by hand, and each seed's fault puts a step
# into the wrong class or takes a whole call for near.
foreach(fault IN ITEMS "" dead known settled tested constant
    near)
	string(REGEX REPLACE "(.+)" "_seed_\\1" seed "${fault}")
	set(name bench_tracer${seed})
	add_executable(${name} bench_runner.c instr.c runner_start.c
	    step_trace.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_compile_definitions(${name} PRIVATE SMLM_EVERY_DISPATCH
	    SMLM_TRACE_STEPS "RUNNER_HEAP_WORDS=(UINT32_C(1) << 25)")
	if(fault)
		string(TOUPPER "STEP_TRACE_FAULT=${fault}" seed_macro)
		target_compile_definitions(${name} PRIVATE ${seed_macro})
	endif()
	target_link_libraries(${name} PRIVATE smlm_section_file
	    smlmicro_counting smlm_tables)
	set_target_properties(${name} PROPERTIES EXCLUDE_FROM_ALL ON)
	list(APPEND bench_tracers ${name})
endforeach()
add_executable(traced_images traced_images.c)
target_include_directories(traced_images PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(traced_images PRIVATE smlm_unit smlm_vectors
    smlm_container_samples smlmicro smlm_tables)
set_target_properties(traced_images PROPERTIES EXCLUDE_FROM_ALL ON)
add_custom_target(bench_tracer_tests DEPENDS ${bench_tracers} traced_images)

# The app runner (app_runner.c), which prints what the processes of an image
# did that another process can tell, for the comparison of compiled apps with
# the evaluator (compiler/test/app_differential.ml): one for each dispatch
# strategy, and one that collects at every collection point.  The engine, the
# text queue and the interpreter are the test's builds of them, which take the
# places of the archive's.  The comparison must catch the fault that each seed
# plants.
add_custom_target(app_runners)
function(smlm_app_runner name archive)
	add_executable(${name} app_runner.c engine_start.c app_record.c
	    recorded_engine.c recorded_text_queue.c runner_start.c)
	if(NOT archive STREQUAL "smlmicro_counting")
		target_sources(${name} PRIVATE recorded_interp.c)
	endif()
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_compile_definitions(${name} PRIVATE ${ARGN}
	    ${SMLM_TAIL_DEFINITION})
	target_link_libraries(${name} PRIVATE smlm_section_file smlm_tables
	    smlm_runner_devices ${archive})
	add_dependencies(app_runners ${name})
endfunction()
set_property(SOURCE recorded_interp.c PROPERTY COMPILE_OPTIONS
    ${SMLM_TAIL_OPTIONS})
foreach(strategy IN LISTS SMLM_DISPATCH_STRATEGIES)
	string(TOUPPER ${strategy} strategy_upper)
	smlm_app_runner(app_runner_${strategy} smlmicro_bench_${strategy}
	    SMLM_DISPATCH_IS_${strategy_upper})
endforeach()
smlm_app_runner(app_runner_collects smlmicro_collects
    SMLM_DISPATCH_IS_SWITCH)
# One for each port that makes waves, whose arithmetic answers for the outputs of
# waves here: its runner_waves.h, which a port with a driver of them must have.  A port
# of several chips has the chip whose clock that asks, by the chip's directory.
set(smlm_runner_chip_of_rp2 rp2040)
file(GLOB smlm_port_waves CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/ports/*/pwm.c)
add_custom_target(app_runners_of_waves)
foreach(driver IN LISTS smlm_port_waves)
	cmake_path(GET driver PARENT_PATH directory)
	cmake_path(GET directory FILENAME port)
	smlm_app_runner(app_runner_waves_${port} smlmicro_bench_switch
	    SMLM_DISPATCH_IS_SWITCH
	    "SMLM_RUNNER_WAVES=\"${directory}/runner_waves.h\"")
	target_include_directories(app_runner_waves_${port} PRIVATE
	    ${directory}/${smlm_runner_chip_of_${port}})
	add_dependencies(app_runners_of_waves app_runner_waves_${port})
endforeach()
# One that also counts the instructions that the processes start.
smlm_app_runner(app_runner_counts smlmicro_counting SMLM_DISPATCH_IS_SWITCH
    SMLM_EVERY_DISPATCH SMLM_RUNNER_COUNTS)
target_sources(app_runner_counts PRIVATE counted_interp.c)
set_property(SOURCE counted_interp.c PROPERTY COMPILE_OPTIONS
    ${SMLM_TAIL_OPTIONS})
foreach(seed IN ITEMS PEERS_SEED_OUTCOMES_EXCHANGED PEERS_SEED_NO_WAKE
    PEERS_SEED_ORIGIN_OVER_MESSAGE PEERS_SEED_ORIGIN_PARTS_EXCHANGED
    CODEC_SEED_FIELDS_EXCHANGED
    MAILBOX_SEED_EXACT_REFUSED PEERS_SEED_OUTCOME_UNWRITTEN
    REGISTRATIONS_SEED_TOKEN_KEPT REGISTRATIONS_SEED_FIRING_LOST
    REGISTRATIONS_SEED_CANCELED_LIVE PEERS_SEED_TIMEOUT_LEAVES_TARGET
    REGISTRATIONS_SEED_ANY_SERIAL PEERS_SEED_WATCH_OWES_NOTHING
    PEERS_SEED_RING_STAYS PEERS_SEED_DISCARDS_UNCOUNTED PEERS_SEED_SERIAL_AFRESH
    RESTARTS_SEED_WAIT_CONSTANT RESTARTS_SEED_WALL_CLOCK
    RECORD_SEED_ALLOWANCE_SHORT RECORD_SEED_ALIVE_FROM_BEGINNING
    ENGINE_SEED_CHARGED_TO_ALL ENGINE_SEED_STOP_KEEPS_RESTART
    RECORD_SEED_APP_WAIT_FROM_FAULT
    PEERS_SEED_NO_SLOT_IN_CLEANUP PEERS_SEED_SLOT_BEFORE_SIZE
    PEERS_SEED_ARGUMENT_LEFT_OUT PEERS_SEED_LATE_MONITOR_WAITS
    PEERS_SEED_SLOT_KEPT
    TEXT_SEED_BYTE_SHORT TEXT_SEED_FIRST_SPEAKS TEXT_SEED_CUT_ANYWHERE
    RECORD_SEED_SAID_WHERE_KEPT)
	string(TOLOWER ${seed} seed_name)
	string(REGEX REPLACE "^.*_seed_" "" seed_name ${seed_name})
	smlm_runtime_archive(smlmicro_app_${seed_name} SMLM_DISPATCH_IS_SWITCH
	    SMLM_${seed})
	smlm_app_runner(app_runner_seed_${seed_name}
	    smlmicro_app_${seed_name} SMLM_DISPATCH_IS_SWITCH SMLM_${seed})
endforeach()

# The fuzz target of admission (fuzz_admission.h) and its seed corpus
# (fuzz_seeds.h), for test_fuzz_admission, which runs the corpus and the
# committed findings, and for fuzz_admission_seeds, which writes the corpus
# out for a fuzzing engine.
add_library(smlm_fuzz_admission STATIC fuzz_admission.c fuzz_seeds.c)
target_include_directories(smlm_fuzz_admission PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(smlm_fuzz_admission PRIVATE smlm_support smlm_unit
    smlmicro_counting smlm_tables smlm_vectors)
target_link_libraries(test_fuzz_admission PRIVATE smlm_fuzz_admission)
target_compile_definitions(test_fuzz_admission PRIVATE
    "SMLM_FUZZ_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/admission\"")
add_executable(fuzz_admission_seeds fuzz_admission_seeds.c)
target_include_directories(fuzz_admission_seeds PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(fuzz_admission_seeds PRIVATE smlm_fuzz_admission
    smlm_support smlm_unit smlmicro_counting smlm_tables smlm_vectors)

# The fuzz target of the shape and constant sections, for
# test_fuzz_shapes, which runs the shape, constant and root-map vectors and the
# committed findings, and for fuzz_shapes_seeds, which frames the corpus
# and writes it out.
add_library(smlm_fuzz_shapes STATIC fuzz_shapes.c)
target_include_directories(smlm_fuzz_shapes PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(smlm_fuzz_shapes PRIVATE smlm_test_base smlmicro
    smlm_tables)
target_link_libraries(test_fuzz_shapes PRIVATE smlm_fuzz_shapes)
target_compile_definitions(test_fuzz_shapes PRIVATE
    "SMLM_FUZZ_SHAPES_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/shapes\"")
add_executable(fuzz_shapes_seeds fuzz_shapes_seeds.c)
target_include_directories(fuzz_shapes_seeds PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(fuzz_shapes_seeds PRIVATE smlm_fuzz_shapes smlmicro
    smlm_tables smlm_vectors)

# The container reader's samples (container_samples.h), the apps that exchange
# messages (exchange_samples.h) and the reader's fuzz target
# (fuzz_container.h), for test_container, which runs every sample, the
# corpus and the committed findings, for fuzz_container_seeds, which
# writes the samples out as the corpus of a fuzzing engine, and for
# test_load, test_run, test_messages, test_long_sends and test_long_receives,
# which load images built by them.
add_library(smlm_container_samples STATIC container_samples.c
    exchange_samples.c fuzz_container.c)
target_include_directories(smlm_container_samples PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(smlm_container_samples PRIVATE smlm_test_base smlmicro
    smlm_tables)
target_link_libraries(test_container PRIVATE smlm_container_samples)

# The forbidden samples as whole images (forbidden_samples.h), for test_judge and for
# the tests of the board that a page draws.
add_library(smlm_forbidden_samples STATIC forbidden_samples.c)
target_include_directories(smlm_forbidden_samples PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(smlm_forbidden_samples PUBLIC smlm_container_samples
    smlm_vectors smlmicro smlm_tables)
target_link_libraries(test_judge PRIVATE smlm_forbidden_samples)

# The images of the ports' blink test, which the firmware builds take from the
# Makefile's app-images as they do the compiled programs; and that test and the
# one of every pin, over the table of each board with this host's pins and a clock
# in memory (port_test_host.c).  The seeds, of one board, are those that the
# boards' suites run too.
smlm_need_kinds("the tests of the boards' tables")
add_executable(blink_images blink_images.c)
target_include_directories(blink_images PRIVATE ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/ports/arm-m)
target_link_libraries(blink_images PRIVATE smlm_container_samples
    smlm_test_base smlmicro smlm_tables smlm_kinds)
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/blink_images_source.c
    COMMAND blink_images > ${CMAKE_CURRENT_BINARY_DIR}/blink_images_source.c
    VERBATIM)
add_library(smlm_blink_images OBJECT
    ${CMAKE_CURRENT_BINARY_DIR}/blink_images_source.c)
target_include_directories(smlm_blink_images PUBLIC
    ${PROJECT_SOURCE_DIR}/ports/arm-m)
# A board whose table has a color LED needs the driver and a port of it, here the
# scripted one, on which no frame ends; one with an I2C bus the driver of that, over
# its model; and of the port that has several chips, the numbers of the board's.
add_library(smlm_rp2_i2c_on_host STATIC
    ${PROJECT_SOURCE_DIR}/ports/rp2/i2c.c
    ${PROJECT_SOURCE_DIR}/ports/rp2/i2c_model.c
    ${PROJECT_SOURCE_DIR}/ports/rp2/held.c
    ${PROJECT_SOURCE_DIR}/ports/rp2/unit_turn.c
    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c)
target_compile_options(smlm_rp2_i2c_on_host PRIVATE
    -include ${PROJECT_SOURCE_DIR}/ports/rp2/i2c_model.h)
target_include_directories(smlm_rp2_i2c_on_host PRIVATE
    ${PROJECT_SOURCE_DIR}/ports/rp2/host)
target_include_directories(smlm_rp2_i2c_on_host PUBLIC
    ${PROJECT_SOURCE_DIR}/ports/rp2 ${PROJECT_SOURCE_DIR}/ports/rp2/rp2040
    ${PROJECT_SOURCE_DIR}/ports/pins)
# A test has its pads by this name.
target_compile_definitions(smlm_rp2_i2c_on_host PRIVATE
    smlm_pin_release=i2c_model_smlm_pin_release)
target_link_libraries(smlm_rp2_i2c_on_host PUBLIC smlm_bus smlm_kinds
    smlm_run_lines)
# And one with a serial line the driver of that, over its model.
add_library(smlm_rp2_uart_on_host STATIC
    ${PROJECT_SOURCE_DIR}/ports/rp2/uart.c
    ${PROJECT_SOURCE_DIR}/ports/rp2/uart_model.c
    ${PROJECT_SOURCE_DIR}/ports/rp2/shared_alarm.c
    ${PROJECT_SOURCE_DIR}/ports/serial/serial.c)
target_compile_options(smlm_rp2_uart_on_host PRIVATE
    -include ${PROJECT_SOURCE_DIR}/ports/rp2/uart_model.h)
# The model of the bus has these by the same names.
foreach(shared IN ITEMS smlm_rp2_now_us save_and_disable_interrupts
    restore_interrupts)
	target_compile_definitions(smlm_rp2_uart_on_host PRIVATE
	    ${shared}=uart_model_${shared})
endforeach()
target_include_directories(smlm_rp2_uart_on_host PUBLIC
    ${PROJECT_SOURCE_DIR}/ports/rp2 ${PROJECT_SOURCE_DIR}/ports/rp2/rp2040
    ${PROJECT_SOURCE_DIR}/ports/serial ${PROJECT_SOURCE_DIR}/ports/cortex-m0plus)
target_link_libraries(smlm_rp2_uart_on_host PUBLIC smlm_bus smlm_kinds
    smlm_run_lines)
# And one with an SPI bus the driver of that, over its model and the wire.
add_library(smlm_rp2_spi_on_host STATIC
    ${PROJECT_SOURCE_DIR}/ports/rp2/spi.c
    ${PROJECT_SOURCE_DIR}/ports/rp2/spi_model.c spi_wire.c
    ${PROJECT_SOURCE_DIR}/ports/rp2/unit_turn.c
    ${PROJECT_SOURCE_DIR}/ports/bus/spi_driver.c)
target_compile_options(smlm_rp2_spi_on_host PRIVATE
    -include ${PROJECT_SOURCE_DIR}/ports/rp2/spi_model.h)
# And every board the recorder of timed pulses, over its model.
add_library(smlm_rp2_recorder_on_host STATIC
    ${PROJECT_SOURCE_DIR}/ports/rp2/recorder.c
    ${PROJECT_SOURCE_DIR}/ports/rp2/recorder_model.c
    ${PROJECT_SOURCE_DIR}/ports/rp2/unit_turn.c
    ${PROJECT_SOURCE_DIR}/ports/bus/pulse_driver.c)
target_compile_options(smlm_rp2_recorder_on_host PRIVATE
    -include ${PROJECT_SOURCE_DIR}/ports/rp2/recorder_model.h)
# The recorder's model has a table of its own, where a board's is the test's.
target_compile_definitions(smlm_rp2_recorder_on_host PRIVATE RECORDER_MODEL_NO_BOARD)
# The other models have these by the same names, and a test its pins.
foreach(driver IN ITEMS spi recorder)
	foreach(shared IN ITEMS smlm_rp2_now_us save_and_disable_interrupts
	    restore_interrupts smlm_rp2_doorbell_ring smlm_pin_drive smlm_pin_release
	    smlm_rp2_unit_lock smlm_rp2_unit_unlock smlm_rp2_turns smlm_rp2_turn_stands)
		target_compile_definitions(smlm_rp2_${driver}_on_host PRIVATE
		    ${shared}=${driver}_model_${shared})
	endforeach()
	target_include_directories(smlm_rp2_${driver}_on_host PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/rp2/host)
	target_include_directories(smlm_rp2_${driver}_on_host PUBLIC
	    ${PROJECT_SOURCE_DIR}/ports/rp2 ${PROJECT_SOURCE_DIR}/ports/rp2/rp2040
	    ${PROJECT_SOURCE_DIR}/ports/pins ${CMAKE_CURRENT_SOURCE_DIR})
	target_link_libraries(smlm_rp2_${driver}_on_host PUBLIC smlm_bus smlm_kinds
	    smlm_run_lines)
endforeach()
function(smlm_rp2_on_host name table)
	if(table MATCHES "^rp2/")
		target_sources(${name} PRIVATE color_led_script.c
		    ${PROJECT_SOURCE_DIR}/ports/pins/color_led.c)
		set(chip rp2040)
		if(table MATCHES "^rp2/rp2350/")
			set(chip rp2350)
		endif()
		target_include_directories(${name} PRIVATE
		    ${PROJECT_SOURCE_DIR}/ports/rp2
		    ${PROJECT_SOURCE_DIR}/ports/rp2/${chip})
		target_link_libraries(${name} PRIVATE smlm_rp2_i2c_on_host
		    smlm_rp2_uart_on_host smlm_rp2_spi_on_host
		    smlm_rp2_recorder_on_host smlm_store_devices)
	endif()
endfunction()
# What the desk's table has for what is no pin: a fake, and a board's own code for
# what its radio keeps and for what it keeps without power.
function(smlm_desk_devices name table)
	if(table STREQUAL "posix/board_desk")
		target_sources(${name} PRIVATE ${SMLM_KINDS}/smlm_kinds_fake.c
		    ${smlm_root}/runtime/fake/smlm_fake.c)
		target_include_directories(${name} PRIVATE
		    ${smlm_root}/runtime/fake)
		target_link_libraries(${name} PRIVATE smlm_bluetooth_check
		    smlm_bluetooth_devices smlm_store_devices)
	endif()
endfunction()
function(smlm_board_program name table pin test images)
	add_executable(${name} port_test_host.c
	    ${PROJECT_SOURCE_DIR}/ports/arm-m/port_test.c
	    ${PROJECT_SOURCE_DIR}/ports/arm-m/${test}.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/temperature_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/posix/pin.c unused_pads.c
	    ${PROJECT_SOURCE_DIR}/ports/${table}.c
	    ${images})
	smlm_rp2_on_host(${name} ${table})
	smlm_desk_devices(${name} ${table})
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/ports/arm-m ${PROJECT_SOURCE_DIR}/ports/pins
	    ${PROJECT_SOURCE_DIR}/ports/posix ${PROJECT_SOURCE_DIR}/ports/zephyr)
	target_compile_definitions(${name} PRIVATE SMLM_TEST_PIN="${pin}"
	    ${ARGN})
	target_link_libraries(${name} PRIVATE smlmicro smlm_tables smlm_kinds)
endfunction()
function(smlm_board_test name table pin test)
	smlm_board_program(${name} ${table} ${pin} ${test}
	    $<TARGET_OBJECTS:smlm_blink_images> ${ARGN})
	add_test(NAME ${name} COMMAND ${name})
endfunction()
# The same with the images that the compiler built, from the project file to the
# pin: the Makefile's app-images writes them and then builds and runs this.
set(asked_images ${CMAKE_BINARY_DIR}/../../app-images/blink_images.c)
set_source_files_properties(${asked_images} PROPERTIES GENERATED TRUE)
smlm_board_program(test_blink_asked posix/board_desk D7 test_blink
    ${asked_images})
set_target_properties(test_blink_asked PROPERTIES EXCLUDE_FROM_ALL TRUE)
foreach(row IN ITEMS "kb2040|rp2/board_kb2040|D7"
    "pico|rp2/board_pico|LED"
    "feather_dvi|rp2/board_feather_dvi|LED"
    "pico2|rp2/rp2350/board_pico2|LED"
    "interstate75w|rp2/rp2350/board_interstate75w|SDA"
    "pdk|nrf54l15/board_pdk|LED0"
    "pdk_zephyr|zephyr/nrf54l15/board|LED0"
    "devkit|alif-hp/board_devkit|D11_R" "desk|posix/board_desk|D7")
	string(REPLACE "|" ";" row "${row}")
	list(GET row 0 board)
	list(GET row 1 table)
	list(GET row 2 pin)
	smlm_board_test(test_blink_${board} ${table} ${pin} test_blink)
	smlm_board_test(test_pins_${board} ${table} ${pin} test_pins)
endforeach()
smlm_board_test(test_blink_seed_held posix/board_desk D7 test_blink
    SMLM_BLINK_SEED_HELD)
set_tests_properties(test_blink_seed_held PROPERTIES PASS_REGULAR_EXPRESSION
    "board_led: changes, not 00000006")
smlm_board_test(test_pins_seed_wrong_pin posix/board_desk D7 test_pins
    SMLM_PINS_SEED_WRONG_PIN)
set_tests_properties(test_pins_seed_wrong_pin PROPERTIES
    PASS_REGULAR_EXPRESSION "board_pins: with one high")
# The fakes of the desk's table, each held to its kind.  The seed: every place is kept
# in the storage of the first.
foreach(seed IN ITEMS "" FIRST_PLACE)
	string(TOLOWER "test_desk_seed_${seed}" name)
	if(NOT seed)
		set(name test_desk)
	endif()
	add_executable(${name} desk.c
	    ${PROJECT_SOURCE_DIR}/ports/posix/board_desk.c
	    ${PROJECT_SOURCE_DIR}/ports/posix/pin.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c)
	smlm_desk_devices(${name} posix/board_desk)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/ports/posix)
	if(seed)
		target_compile_definitions(${name} PRIVATE SMLM_DESK_SEED_${seed})
	endif()
	target_link_libraries(${name} PRIVATE smlm_test_base smlmicro
	    smlm_tables smlm_kinds)
	add_test(NAME ${name} COMMAND ${name})
endforeach()
set_tests_properties(test_desk_seed_first_place PROPERTIES
    PASS_REGULAR_EXPRESSION "FAIL test_places_apart")
# The board's check of its radio (ports/bluetooth/check.c) over the desk's table,
# with its fuzz target (fuzz_bluetooth_check.h), whose corpus
# fuzz_bluetooth_check_seeds writes; and the seeded faults, each of which passes
# only if the named board is judged otherwise: a rule that is not asked, by its
# number in the specification; and a kept identifier looked for in its short form
# alone.
add_library(smlm_fuzz_bluetooth_check INTERFACE)
target_sources(smlm_fuzz_bluetooth_check INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/fuzz_bluetooth_check.c
    ${CMAKE_CURRENT_SOURCE_DIR}/bluetooth_bindings.c)
target_link_libraries(smlm_fuzz_bluetooth_check INTERFACE
    smlm_bluetooth_check smlm_kinds smlm_tables smlmicro)
add_executable(fuzz_bluetooth_check_seeds fuzz_bluetooth_check_seeds.c)
target_link_libraries(fuzz_bluetooth_check_seeds PRIVATE
    smlm_fuzz_bluetooth_check smlm_bluetooth_check_vectors)
foreach(row IN ITEMS "" "WITHOUT=1|characteristic_as_declaration"
    "WITHOUT=2|phone_may_nothing" "WITHOUT=3|first_too_long"
    "WITHOUT=4|description_not_text" "WITHOUT=5|name_not_text"
    "WITHOUT=6|name_with_zero" "WITHOUT=7|key_of_no_form"
    "WITHOUT=8|data_without_holder" "WITHOUT=9|holder_without_data"
    "WITHOUT=10|list_cut" "WITHOUT=11|listed_twice"
    "WITHOUT=12|listed_unstated" "WITHOUT=13|request_into_a_service"
    "WITHOUT=14|one_byte_too_long"
    "SHORT_ALONE|characteristic_as_declaration"
    "SPEAKS_AS_BOARD|data_as_message" "CONSOLE")
	set(name test_bluetooth_check)
	set(console OFF)
	if(row STREQUAL CONSOLE)
		# Over the tables of the board that has a console of its own there.
		set(console ON)
		set(row "")
		string(APPEND name _console)
	endif()
	if(row)
		string(REPLACE "|" ";" row "${row}")
		list(GET row 0 seed)
		list(GET row 1 board)
		string(TOLOWER "_seed_${seed}" suffix)
		string(REPLACE "=" "_" suffix "${suffix}")
		string(APPEND name "${suffix}")
	endif()
	add_executable(${name} bluetooth_check.c
	    ${PROJECT_SOURCE_DIR}/ports/posix/board_desk.c
	    ${PROJECT_SOURCE_DIR}/ports/posix/pin.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c)
	smlm_desk_devices(${name} posix/board_desk)
	target_include_directories(${name} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/ports/posix)
	target_link_libraries(${name} PRIVATE smlm_test_base
	    smlm_container_samples smlm_fuzz_bluetooth_check
	    smlm_bluetooth_check_vectors)
	set(case)
	if(row)
		set(case test_boards)
	endif()
	if(console)
		target_include_directories(${name} BEFORE PRIVATE
		    ${smlm_banglejs2_tables_dir})
		target_link_libraries(${name} PRIVATE smlm_banglejs2_slot)
	endif()
	target_compile_definitions(${name} PRIVATE
	    "SMLM_FUZZ_BLUETOOTH_CHECK_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/bluetooth_check\"")
	add_test(NAME ${name} COMMAND ${name} ${case})
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
	if(row)
		target_compile_definitions(${name} PRIVATE
		    SMLM_BLUETOOTH_CHECK_SEED_${seed})
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "FAIL test_boards: .*bluetooth_check\\.c:[0-9]+: ${board}")
	endif()
endforeach()
# The driver of input pins over a pin that changes at any point of its calls.  The
# seeds: a change behind the look that nothing is asked about, and an end that
# leaves its asking.
foreach(seed IN ITEMS "" CHANGE_UNTOLD RESET_KEEPS)
	string(TOLOWER "test_input_pin_seed_${seed}" name)
	if(NOT seed)
		set(name test_input_pin)
	endif()
	add_executable(${name} input_pin.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/src/watches.c)
	target_include_directories(${name} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_kinds smlm_tables)
	add_test(NAME ${name} COMMAND ${name})
	if(seed)
		target_compile_definitions(${name} PRIVATE
		    SMLM_INPUT_SEED_${seed})
	endif()
endforeach()
set_tests_properties(test_input_pin_seed_change_untold PROPERTIES
    PASS_REGULAR_EXPRESSION "FAIL test_last_level_arrives")
set_tests_properties(test_input_pin_seed_reset_keeps PROPERTIES
    PASS_REGULAR_EXPRESSION "FAIL test_reset_forgets")

# The cases of every stream's driver over the generated fake, and the watch's
# executions with the engine's scoped calls.  Each seed is a fault of the driver,
# which the case that it names catches.
function(smlm_stream_test name)
	add_executable(${name} streams.c stream_cases.c fake_stream.c
	    ${SMLM_KINDS}/smlm_kinds_fake.c ${smlm_root}/runtime/fake/smlm_fake.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${smlm_root}/runtime/fake)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_container_samples
	    smlm_test_base smlmicro smlm_tables smlm_kinds smlm_watch_traces)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
smlm_stream_test(test_stream)
foreach(seed IN ITEMS 1:frame_behind_another 2:loss_with_a_frame_behind
    3:frame_cut_by_a_loss 4:loss_with_a_frame_behind 5:loss_while_lent
    6:reader_stops_last 7:reader_reset 8:reader_reset 9:too_little_room
    10:too_little_room 11:drains 12:reader_reset
    13:reader_stops_while_lent 14:test_no_speed)
	string(REPLACE ":" ";" seed ${seed})
	list(GET seed 0 number)
	list(GET seed 1 caught)
	smlm_stream_test(test_stream_seed_${number} FAKE_STREAM_SEED=${number})
	set_tests_properties(test_stream_seed_${number} PROPERTIES
	    PASS_REGULAR_EXPRESSION ${caught})
endforeach()

# The driver of a serial line, on every port with a UART (ports/serial), over a UART
# that the test plays.  Each seed is a fault of the driver, which the case that it
# names catches.
add_library(smlm_serial INTERFACE)
target_sources(smlm_serial INTERFACE ${PROJECT_SOURCE_DIR}/ports/serial/serial.c)
target_include_directories(smlm_serial INTERFACE ${PROJECT_SOURCE_DIR}/ports/serial)
target_link_libraries(smlm_serial INTERFACE smlm_kinds)
function(smlm_serial_line_test name)
	add_executable(${name} serial_line.c stream_cases.c)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	# The driver's moves, counted by the test.
	target_compile_options(${name} PRIVATE
	    -include ${CMAKE_CURRENT_SOURCE_DIR}/counted_move.h)
	target_link_libraries(${name} PRIVATE smlm_serial smlm_test_base smlmicro)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
smlm_serial_line_test(test_serial_line)
foreach(seed IN ITEMS 1:reader_at_random 2:loss_with_a_frame_behind
    3:test_uart_loses 4:test_loss_at_most 5:test_sent_while_lent 6:drops
    7:test_writer_cases 8:test_uart_holds 9:test_speed
    10:no_frame_over_a_loss 11:lent_bytes_stay)
	string(REPLACE ":" ";" seed ${seed})
	list(GET seed 0 number)
	list(GET seed 1 caught)
	smlm_serial_line_test(test_serial_line_seed_${number}
	    SMLM_SERIAL_SEED=${number})
	set_tests_properties(test_serial_line_seed_${number} PROPERTIES
	    PASS_REGULAR_EXPRESSION "FAIL.*${caught}")
endforeach()

# The cases of every driver of parts on an I2C bus, over the driver of every port
# with a controller of the test, and over the generated fake.  Each seed is a fault
# of that driver, of the bus that its clients share or of the controller, which
# the case that it names catches.
function(smlm_i2c_test name)
	add_executable(${name} i2c_parts.c i2c_cases.c i2c_engine.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/i2c_driver.c
	    ${SMLM_KINDS}/smlm_kinds_fake.c ${smlm_root}/runtime/fake/smlm_fake.c)
	target_include_directories(${name} PRIVATE ${smlm_root}/runtime/fake
	    ${PROJECT_SOURCE_DIR}/src)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_container_samples
	    smlm_test_base smlmicro smlm_tables smlm_kinds smlm_bus)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
smlm_i2c_test(test_i2c)
foreach(seed IN ITEMS SMLM_I2C_SEED_ONE_ADDRESS:exchange_and_answer
    SMLM_I2C_SEED_ERRORS_EXCHANGED:failures_told
    SMLM_I2C_SEED_TOO_LARGE_WAITS:too_large
    TEST_I2C_SEED_SHORT_REPLY:failures_told
    "TEST_I2C_SEED_WRITES_BEHIND_REPORT:an arena written behind its engine"
    "TEST_I2C_SEED_BEHIND_THE_ROOM:a byte written behind a room"
    SMLM_BUS_SEED_QUIET_UNTESTED:timeout_until_quiet
    SMLM_BUS_SEED_TURN_UNBOUNDED:timeout_until_quiet
    SMLM_BUS_SEED_EXPIRY_TRUSTED:in_turn
    SMLM_BUS_SEED_SPAN_OVER_RESET:reset_whenever)
	string(REPLACE ":" ";" seed ${seed})
	list(GET seed 0 fault)
	list(GET seed 1 caught)
	string(REGEX REPLACE "^.*_SEED_" "test_i2c_seed_" name ${fault})
	string(TOLOWER ${name} name)
	smlm_i2c_test(${name} ${fault})
	set_tests_properties(${name} PROPERTIES
	    PASS_REGULAR_EXPRESSION ${caught})
endforeach()

# The cases of every driver of parts on an SPI bus, over the driver of every port
# with a controller of the test, and over the generated fake, and what that driver
# copies.  Each seed is a fault of that driver, of the bus that its clients share or
# of the controller, which the case or the breach on the wire that it names catches.
function(smlm_spi_test name)
	add_executable(${name} spi_parts.c spi_cases.c spi_wire.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/spi_driver.c
	    ${SMLM_KINDS}/smlm_kinds_fake.c ${smlm_root}/runtime/fake/smlm_fake.c)
	target_include_directories(${name} PRIVATE ${smlm_root}/runtime/fake)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_test_base smlmicro smlm_kinds
	    smlm_bus)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
smlm_spi_test(test_spi)
foreach(seed IN ITEMS SMLM_SPI_SEED_ANY_RATE:SPI_WRONG_RATE
    SMLM_SPI_SEED_FAILURE_UNTOLD:failure_told
    SMLM_SPI_SEED_MODE_LEFT:SPI_WRONG_MODE
    SMLM_SPI_SEED_ROOM_BEHIND:guards_stand
    SMLM_SPI_SEED_SECOND_BUFFER:sent_from
    SMLM_SPI_SEED_TOO_LARGE_WAITS:too_large
    TEST_SPI_SEED_ABORT_CUTS:finished_behind_its_holder
    TEST_SPI_SEED_CLOCK_KEPT:SPI_WRONG_MODE
    TEST_SPI_SEED_CLOCK_SET_LATE:SPI_CLOCK_UNDER_SELECT
    TEST_SPI_SEED_CLOCKED_AT_ONCE:SPI_CLOCKED_SOON
    TEST_SPI_SEED_COUNT_IN_A_BYTE:exchange_and_answer
    TEST_SPI_SEED_FALLS_AT_ONCE:SPI_FALLS_SOON
    TEST_SPI_SEED_NOTHING_CLOCKED:SPI_NONE_SELECTED
    TEST_SPI_SEED_NOTHING_SELECTED:nothing_either_way
    TEST_SPI_SEED_REPLY_FROM_THE_FIRST_CLOCK:exchange_and_answer
    TEST_SPI_SEED_REPORTED_BEFORE_THE_RISE:SPI_REPORTED_SOON
    TEST_SPI_SEED_RISES_AT_THE_LAST_BYTE:SPI_RISES_SOON
    TEST_SPI_SEED_SELECTS_EXCHANGED:exchange_and_answer
    TEST_SPI_SEED_SLOWEST_CLOCK:SPI_WRONG_RATE
    TEST_SPI_SEED_TWO_SELECTED:SPI_NOT_ALONE
    SMLM_BUS_SEED_QUIET_UNTESTED:finished_behind_its_holder
    SMLM_BUS_SEED_SPAN_OVER_RESET:reset_whenever)
	string(REPLACE ":" ";" seed ${seed})
	list(GET seed 0 fault)
	list(GET seed 1 caught)
	string(REGEX REPLACE "^.*_SEED_" "test_spi_seed_" name ${fault})
	string(TOLOWER ${name} name)
	smlm_spi_test(${name} ${fault})
	set_tests_properties(${name} PROPERTIES
	    PASS_REGULAR_EXPRESSION ${caught})
endforeach()

# What an SPI bus in a board's table takes of an arena, and a part of a loaded app
# as the driver is handed it.  The seed is an entry that reserves all its places with
# the first.
function(smlm_spi_load_test name)
	add_executable(${name} spi_load.c place_load.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/spi_driver.c
	    ${SMLM_KINDS}/smlm_kinds_fake.c ${smlm_root}/runtime/fake/smlm_fake.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${smlm_root}/runtime/fake)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_test_base smlmicro smlm_tables
	    smlm_kinds smlm_container_samples smlm_bus)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
smlm_spi_load_test(test_spi_load)
smlm_spi_load_test(test_spi_load_seed_places_together
    TEST_SPI_SEED_PLACES_TOGETHER)
set_tests_properties(test_spi_load_seed_places_together PROPERTIES
    PASS_REGULAR_EXPRESSION "FAIL.*test_part_takes_its_place")

# The cases of every driver of timed pulses, over the driver of every port with a
# recorder of the test, and over the generated fake; what that driver copies, and what it
# makes of a report that no recorder should give.  Each seed is a fault of that driver,
# of the unit that its lines share or of the recorder, which the case, the check or the
# breach on the wire that it names catches.
function(smlm_pulse_test name)
	add_executable(${name} pulse_lines.c pulse_cases.c pulse_wire.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/pulse_driver.c
	    ${SMLM_KINDS}/smlm_kinds_fake.c ${smlm_root}/runtime/fake/smlm_fake.c)
	target_include_directories(${name} PRIVATE ${smlm_root}/runtime/fake)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_test_base smlmicro smlm_kinds
	    smlm_bus)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
smlm_pulse_test(test_pulse)
foreach(seed IN ITEMS SMLM_PULSE_SEED_LOSS_UNTOLD:loss_told
    SMLM_PULSE_SEED_NONE_HANDED_ON:PULSE_WRONG_PAD
    SMLM_PULSE_SEED_ONE_TIME_MORE:out_of_range
    SMLM_PULSE_SEED_PADS_EXCHANGED:PULSE_WRONG_PAD
    SMLM_PULSE_SEED_PULSE_TO_THE_TURN:out_of_range
    SMLM_PULSE_SEED_REPLY_COPIED:lent.bytes
    SMLM_PULSE_SEED_REPORT_TRUSTED:test_report_beyond_asked
    SMLM_PULSE_SEED_ROOM_BEHIND:guards_stand
    TEST_PULSE_SEED_ABORT_CUTS:finished_behind_its_holder
    TEST_PULSE_SEED_ASKED_REPORTED:ends_at_its_time
    TEST_PULSE_SEED_BOTH_TRIGGERS:PULSE_NOT_ALONE
    TEST_PULSE_SEED_ENDS_WITH_THE_REPLY:reply_before_the_pulse_ends
    TEST_PULSE_SEED_HIGH_UNSEEN:high_at_the_start
    TEST_PULSE_SEED_OWN_PAD_DRIVEN_HIGH:PULSE_DRIVEN_HIGH
    TEST_PULSE_SEED_OWN_PULSE_UNHEARD:ends_at_its_time
    TEST_PULSE_SEED_PULL_LEFT_OUT:exchange_and_answer
    TEST_PULSE_SEED_REPORTED_IN_THE_PULSE:PULSE_REPORTED_SOON
    TEST_PULSE_SEED_TIMED_FROM_THE_PULSES_END:ends_at_its_time
    TEST_PULSE_SEED_TRIGGER_RECORDED:exchange_and_answer
    TEST_PULSE_SEED_UNDER_WAY_REPORTED:ends_at_its_time
    TEST_PULSE_SEED_WHOLE_REPLY_WAITS:exchange_and_answer
    TEST_PULSE_SEED_WRITES_BEHIND_THE_REPLY:guards_stand
    SMLM_BUS_SEED_SPAN_OVER_RESET:reset_whenever
    TEST_PULSE_SEED_WAITING_KEPT:finished_behind_its_holder)
	string(REPLACE ":" ";" seed ${seed})
	list(GET seed 0 fault)
	list(GET seed 1 caught)
	string(REGEX REPLACE "^.*_SEED_" "test_pulse_seed_" name ${fault})
	string(TOLOWER ${name} name)
	smlm_pulse_test(${name} ${fault})
	set_tests_properties(${name} PROPERTIES
	    PASS_REGULAR_EXPRESSION ${caught})
endforeach()

# What a recorder in a board's table takes of an arena, and a line of a loaded app as the
# driver is handed it.  The seed is an entry that reserves all its places with the first.
function(smlm_pulse_load_test name)
	add_executable(${name} pulse_load.c place_load.c
	    ${PROJECT_SOURCE_DIR}/ports/bus/pulse_driver.c
	    ${SMLM_KINDS}/smlm_kinds_fake.c ${smlm_root}/runtime/fake/smlm_fake.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${smlm_root}/runtime/fake)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_test_base smlmicro smlm_tables
	    smlm_kinds smlm_container_samples smlm_bus)
	add_test(NAME ${name} COMMAND ${name})
endfunction()
smlm_pulse_load_test(test_pulse_load)
smlm_pulse_load_test(test_pulse_load_seed_places_together
    TEST_PULSE_SEED_PLACES_TOGETHER)
set_tests_properties(test_pulse_load_seed_places_together PROPERTIES
    PASS_REGULAR_EXPRESSION "FAIL.*test_line_takes_its_place")

# The drivers of a pad's other kinds, over a port that the test scripts, and what
# the tables of the RP2040's boards and of the Pico 2 admit of them.  The seeds: the
# counter left out of a PWM output's unit, whose second pad is admitted then, and on
# the Pico 2 its LED beside GP8; the generator left out of a strip's, whose second
# strip is; the clock's pad left out of the I2C bus's, whose other uses are; the
# converter's own count handed out; the microvolts of another reference; and the chip's
# temperature in hundredths of a degree.
function(smlm_pad_kinds_test name table)
	cmake_parse_arguments(is ""
	    "BOARD;INPUTS;STRIPS;LED;BESIDE_LED;BUTTON;OWN;SENSORS"
	    "PADS;BUS;SEED"
	    ${ARGN})
	if(NOT is_BOARD)
		set(is_BOARD smlm_board)
	endif()
	if(NOT is_SENSORS)
		set(is_SENSORS 0)
	endif()
	list(GET is_PADS 0 first)
	list(GET is_PADS 1 second)
	list(GET is_PADS 2 other)
	list(GET is_BUS 0 data)
	list(GET is_BUS 1 clock)
	add_executable(${name} pad_kinds.c place_load.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/temperature_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/rp2/temperature.c
	    ${PROJECT_SOURCE_DIR}/ports/rp2/${table}.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/ports/rp2)
	target_compile_definitions(${name} PRIVATE BOARD=${is_BOARD}
	    FIRST="${first}" SECOND="${second}" OTHER="${other}"
	    INPUTS=${is_INPUTS} STRIPS=${is_STRIPS} LED_PIN=${is_LED}
	    BESIDE_LED="${is_BESIDE_LED}"
	    BUTTON_PIN=${is_BUTTON} OWN="${is_OWN}"
	    SENSORS=${is_SENSORS} BUS_DATA="${data}"
	    BUS_CLOCK="${clock}" ${is_SEED})
	target_link_libraries(${name} PRIVATE smlm_container_samples
	    smlm_test_base smlmicro smlm_tables smlm_kinds)
	smlm_rp2_on_host(${name} rp2/${table})
	add_test(NAME ${name} COMMAND ${name})
endfunction()
set(kb2040 board_kb2040 INPUTS 36 STRIPS 34 LED 30 BUTTON 11 OWN NEOPIXEL
    PADS D4 D5 D6 BUS SDA SCL)
smlm_pad_kinds_test(test_pad_kinds_kb2040 ${kb2040})
smlm_pad_kinds_test(test_pad_kinds_feather_dvi board_feather_dvi INPUTS 31
    STRIPS 31 LED 13 BUTTON 7 OWN NEOPIXEL PADS D10 D11 D12
    BUS SDA SCL)
set(contacts INPUTS 29 STRIPS 29 BUTTON 30 SENSORS 1 PADS GP4 GP5 GP6
    BUS GP4 GP5)
set(pico_led LED 25 BESIDE_LED GP8)
set(pico2 rp2350/board_pico2 ${contacts} ${pico_led})
smlm_pad_kinds_test(test_pad_kinds_pico board_pico ${contacts} ${pico_led})
smlm_pad_kinds_test(test_pad_kinds_pico2 ${pico2})
smlm_pad_kinds_test(test_pad_kinds_pico_w board_pico ${contacts} LED 30
    BOARD smlm_board_pico_w)
smlm_pad_kinds_test(test_pad_kinds_seed_slice_left_out ${kb2040}
    SEED SMLM_RP2_SEED_SLICE_LEFT_OUT)
smlm_pad_kinds_test(test_pad_kinds_seed_pico2_slice_left_out ${pico2}
    SEED SMLM_RP2_SEED_SLICE_LEFT_OUT)
smlm_pad_kinds_test(test_pad_kinds_seed_generator_left_out ${kb2040}
    SEED SMLM_RP2_SEED_GENERATOR_LEFT_OUT)
smlm_pad_kinds_test(test_pad_kinds_seed_clock_left_out ${kb2040}
    SEED SMLM_RP2_SEED_CLOCK_LEFT_OUT)
smlm_pad_kinds_test(test_pad_kinds_seed_count ${kb2040}
    SEED SMLM_ANALOG_SEED_COUNT)
smlm_pad_kinds_test(test_pad_kinds_seed_reference ${kb2040}
    SEED SMLM_ANALOG_SEED_REFERENCE)
smlm_pad_kinds_test(test_pad_kinds_seed_hundredths ${pico2}
    SEED SMLM_TEMPERATURE_SEED_HUNDREDTHS)
set_tests_properties(test_pad_kinds_seed_slice_left_out
    test_pad_kinds_seed_generator_left_out PROPERTIES
    PASS_REGULAR_EXPRESSION "test_two_at_once")
set_tests_properties(test_pad_kinds_seed_pico2_slice_left_out PROPERTIES
    PASS_REGULAR_EXPRESSION "FAIL test_led_beside_a_pad")
set_tests_properties(test_pad_kinds_seed_clock_left_out PROPERTIES
    PASS_REGULAR_EXPRESSION "test_i2c_bus")
set_tests_properties(
    test_pad_kinds_seed_count test_pad_kinds_seed_reference PROPERTIES
    PASS_REGULAR_EXPRESSION "test_analog_scales")
set_tests_properties(test_pad_kinds_seed_hundredths PROPERTIES
    PASS_REGULAR_EXPRESSION "FAIL test_temperature")

# Four programs with the Pico's lines of a project file, over its table and the
# Pico 2's.  The Makefile's app-images writes their images and then builds and runs these.
set(images ${CMAKE_BINARY_DIR}/../../app-images/pico)
set_source_files_properties(pico_programs.c PROPERTIES OBJECT_DEPENDS
    "${images}/fade.img;${images}/knob.img;${images}/rainbow.img;${images}/warm.img")
function(smlm_pico_program name table)
	add_executable(${name} EXCLUDE_FROM_ALL ${ARGN}
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/temperature_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/rp2/temperature.c
	    ${PROJECT_SOURCE_DIR}/ports/posix/pin.c
	    ${PROJECT_SOURCE_DIR}/ports/${table}.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/ports/posix)
	target_link_libraries(${name} PRIVATE smlm_test_base smlmicro smlm_tables
	    smlm_kinds)
	smlm_rp2_on_host(${name} ${table})
endfunction()
foreach(row IN ITEMS "pico|rp2/board_pico" "pico2|rp2/rp2350/board_pico2")
	string(REPLACE "|" ";" row "${row}")
	list(GET row 0 board)
	list(GET row 1 table)
	set(name test_pico_programs_${board})
	smlm_pico_program(${name} ${table} pico_programs.c)
	target_compile_options(${name} PRIVATE --embed-dir=${images})
endforeach()
# What the pages print for a Pico and for a Pico 2 is loaded over the board's table by
# these, for compiler/test/end_to_end/board_pages.rb and web/test/pins.mjs.
smlm_pico_program(board_takes_pico rp2/board_pico board_takes.c taken_pads.c)
target_link_libraries(board_takes_pico PRIVATE smlm_section_file)
smlm_pico_program(board_takes_pico2 rp2/rp2350/board_pico2 board_takes.c
    taken_pads.c)
target_link_libraries(board_takes_pico2 PRIVATE smlm_section_file)

# The table of a board as text, from which web/build/pinout.ts makes the board's page.
function(smlm_board_entries name table board)
	add_executable(${name} EXCLUDE_FROM_ALL board_entries.c unused_pads.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/pins/temperature_driver.c
	    ${PROJECT_SOURCE_DIR}/ports/posix/pin.c
	    ${PROJECT_SOURCE_DIR}/ports/${table}.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/ports/posix)
	target_compile_definitions(${name} PRIVATE BOARD=${board})
	target_link_libraries(${name} PRIVATE smlmicro smlm_tables smlm_kinds)
	smlm_rp2_on_host(${name} ${table})
endfunction()
smlm_board_entries(board_entries_pico rp2/board_pico smlm_board)
smlm_board_entries(board_entries_pico_w rp2/board_pico smlm_board_pico_w)
smlm_board_entries(board_entries_pico2 rp2/rp2350/board_pico2 smlm_board)

target_link_libraries(test_load PRIVATE smlm_container_samples)
target_link_libraries(test_run PRIVATE smlm_container_samples)
target_link_libraries(test_messages PRIVATE smlm_container_samples)
target_link_libraries(test_long_sends PRIVATE smlm_container_samples)
target_link_libraries(test_long_receives PRIVATE smlm_container_samples)
target_link_libraries(test_chance PRIVATE smlm_chance_vectors
    smlm_container_samples)
target_link_libraries(test_deadlines PRIVATE smlm_timer_vectors
    smlm_container_samples)
target_link_libraries(test_own_timers PRIVATE smlm_timer_vectors
    smlm_container_samples)
target_link_libraries(test_devices PRIVATE smlm_vectors smlm_timer_vectors
    smlm_container_samples)
target_link_libraries(test_lent PRIVATE smlm_container_samples)
target_link_libraries(test_fills PRIVATE smlm_container_samples)
target_link_libraries(test_replies PRIVATE smlm_container_samples)
target_link_libraries(test_ends PRIVATE smlm_container_samples)
target_link_libraries(test_spawns PRIVATE smlm_container_samples
    smlm_trace_readers)
target_link_libraries(test_monitors PRIVATE smlm_container_samples)
target_link_libraries(test_text_queue PRIVATE smlm_container_samples)
target_link_libraries(test_restarts PRIVATE smlm_container_samples)
target_link_libraries(test_given_heap PRIVATE smlm_container_samples)
target_link_libraries(test_turn PRIVATE smlm_container_samples)
target_compile_definitions(test_container PRIVATE
    "SMLM_FUZZ_CONTAINER_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/container\""
    "SMLM_EMPTY_IMAGE_HEX=\"${smlm_root}/spec/bytes/empty_image.hex\"")
# test_smlm_verify writes its images with the samples' encoder and asks the
# tool's file reader for the cap it reads an image under.
target_link_libraries(test_smlm_verify PRIVATE smlm_container_samples
    smlm_section_file)
# The trace reader's fuzz target (fuzz_trace.h), for test_trace_reader,
# which runs the vectors and the committed findings through it, and for
# fuzz_trace_seeds, which writes the vectors out as its seed corpus.
add_library(smlm_fuzz_trace STATIC fuzz_trace.c)
target_include_directories(smlm_fuzz_trace PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(smlm_fuzz_trace PRIVATE smlm_tables)
target_link_libraries(smlm_fuzz_trace PUBLIC smlm_trace_readers)
target_link_libraries(test_trace_reader PRIVATE smlm_fuzz_trace
    smlm_trace_vectors)
target_link_libraries(test_trace_text PRIVATE smlm_fuzz_trace
    smlm_trace_vectors)
target_compile_definitions(test_trace_reader PRIVATE
    "SMLM_FUZZ_TRACE_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/trace\""
    "SMLM_TRACE_BASE_HEX=\"${smlm_root}/spec/bytes/trace_base.hex\"")
# The fuzz target of the schema section's reader (fuzz_schemas.h), for
# test_schema_text, which runs the fixture, changed bit by bit, and the
# committed findings through it, and for fuzz_schemas_seeds, which writes its
# seed corpus.
add_library(smlm_fuzz_schemas STATIC fuzz_schemas.c)
target_include_directories(smlm_fuzz_schemas PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(smlm_fuzz_schemas PUBLIC smlm_schema_text)
target_link_libraries(test_schema_text PRIVATE smlm_fuzz_schemas)
target_compile_definitions(test_schema_text PRIVATE
    "SMLM_FUZZ_SCHEMAS_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/schemas\""
    "SMLM_SCHEMAS_EVERY_HEX=\"${smlm_root}/spec/bytes/schemas_every.hex\"")
# The fuzz target of the reader of the section on needs (fuzz_needs.h), for
# test_needs_text and for fuzz_needs_seeds, which writes its seed corpus.
add_library(smlm_fuzz_needs STATIC fuzz_needs.c)
target_include_directories(smlm_fuzz_needs PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(smlm_fuzz_needs PUBLIC smlm_needs_text smlm_tables)
target_link_libraries(test_needs_text PRIVATE smlm_fuzz_needs)
add_executable(fuzz_needs_seeds fuzz_needs_seeds.c)
target_link_libraries(fuzz_needs_seeds PRIVATE smlm_fuzz_needs)
# The fuzz target of the reader of a snapshot (fuzz_snapshot.h), for
# test_snapshot_text and for fuzz_snapshot_seeds, which writes its seed corpus;
# and the snapshots of an engine that it reads.
add_library(smlm_fuzz_snapshot STATIC fuzz_snapshot.c)
target_include_directories(smlm_fuzz_snapshot PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(smlm_fuzz_snapshot PUBLIC smlm_snapshot_text
    smlm_tables)
target_link_libraries(test_snapshot_text PRIVATE smlm_fuzz_snapshot)
add_executable(fuzz_snapshot_seeds fuzz_snapshot_seeds.c)
target_link_libraries(fuzz_snapshot_seeds PRIVATE smlm_fuzz_snapshot)
target_link_libraries(test_snapshot PRIVATE smlm_container_samples
    smlm_snapshot_text)
# The writer and the reader each with a fault: a cut snapshot that calls itself
# whole, callers left out without a word, a word of a
# frame that is copied, a checksum that is not of all the code, bytes counted that are no record, a
# process that waits called ready; a damaged record shown, a missing process
# passed over, lines of an image that the app does not run, and names of another
# instruction set.
foreach(row IN ITEMS
    "snapshot|SNAPSHOT_SEED_CUT_UNSAID|test_every_size"
    "snapshot|SNAPSHOT_SEED_FRAMES_UNSAID|test_waits"
    "snapshot|SNAPSHOT_SEED_SLOT_COPIED|test_holds_no_data"
    "snapshot|SNAPSHOT_SEED_SUM_SHORT|test_finds_image"
    "snapshot|SNAPSHOT_SEED_HALF_RECORD|test_every_size"
    "snapshot|SNAPSHOT_SEED_ALL_READY|test_waits"
    "snapshot_text|INSPECT_SEED_ANY_SUM|test_damage"
    "snapshot_text|INSPECT_SEED_MISSING_UNSAID|test_damage"
    "snapshot_text|INSPECT_SEED_ANY_IMAGE|test_text"
    "snapshot_text|INSPECT_SEED_ANY_INSTRUCTIONS|test_unknown")
	string(REPLACE "|" ";" row "${row}")
	list(GET row 0 part)
	list(GET row 1 seed_macro)
	list(GET row 2 case)
	string(TOLOWER "test_${part}_${seed_macro}" name)
	if(part STREQUAL "snapshot")
		add_executable(${name} test_snapshot.c
		    ${PROJECT_SOURCE_DIR}/src/snapshot.c)
		target_link_libraries(${name} PRIVATE smlm_container_samples)
	else()
		add_executable(${name} test_snapshot_text.c fuzz_snapshot.c
		    ${smlm_root}/tools/smlm-inspect/snapshot_text.c)
	endif()
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_compile_definitions(${name} PRIVATE SMLM_${seed_macro})
	target_link_libraries(${name} PRIVATE smlm_unit smlm_snapshot_text
	    smlm_section_file smlmicro smlm_tables)
	add_test(NAME ${name} COMMAND ${name})
	set_tests_properties(${name} PROPERTIES
	    PASS_REGULAR_EXPRESSION "FAIL ${case}:")
endforeach()
# smlm-inspect run as a program.
add_test(NAME smlm_inspect_tool COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/inspect_tool.rb $<TARGET_FILE:smlm-inspect>
    ${smlm_root}/spec/bytes/schemas_every.hex
    $<TARGET_FILE:fuzz_snapshot_seeds>)
add_executable(fuzz_schemas_seeds fuzz_schemas_seeds.c)
target_include_directories(fuzz_schemas_seeds PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(fuzz_schemas_seeds PRIVATE smlmicro smlm_tables)
target_compile_definitions(fuzz_schemas_seeds PRIVATE
    "SMLM_SCHEMAS_EVERY_HEX=\"${smlm_root}/spec/bytes/schemas_every.hex\"")
# The fuzz target of the admission of a schema section (fuzz_tables.h), for
# test_schemas, which replays its committed findings, and for schema_verdicts,
# by which schema_admission.rb holds admission to spec/codec: each case of the
# specification, a forbidden sample of each rule and tables made at random.
# fuzz_tables_seeds writes the first two out as the corpus of a fuzzing engine.
# The specification takes most of the time, so the tables made at random are
# few outside the sanitizers' build.
add_library(smlm_fuzz_tables STATIC fuzz_tables.c fuzz_tables_entry.c)
target_include_directories(smlm_fuzz_tables PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(smlm_fuzz_tables PRIVATE smlm_schema_text
    smlm_test_base smlmicro smlm_tables)
target_link_libraries(test_schemas PRIVATE smlm_fuzz_tables)
target_compile_definitions(test_schemas PRIVATE
    "SMLM_FUZZ_TABLES_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/tables\"")
add_executable(schema_verdicts schema_verdicts.c)
target_include_directories(schema_verdicts PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(schema_verdicts PRIVATE smlm_fuzz_tables smlmicro
    smlm_tables)
set(schema_admission ${SMLM_RUBY} -I ${smlm_root}/tools/strata/lib
    ${CMAKE_CURRENT_SOURCE_DIR}/schema_admission.rb)
if(SMLM_SANITIZE)
	set(schema_tables_at_random 1000)
else()
	set(schema_tables_at_random 100)
endif()
add_test(NAME schema_admission COMMAND ${schema_admission}
    $<TARGET_FILE:schema_verdicts> ${schema_tables_at_random})
string(JOIN " " schema_admission_line ${schema_admission})
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/fuzz_tables_seeds
    "#!/bin/sh\nexec ${schema_admission_line} --seeds \"$1\"\n")
file(CHMOD ${CMAKE_CURRENT_BINARY_DIR}/fuzz_tables_seeds
    PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
# The sending walk of the codec: message_verdicts packs the values
# of frames (fuzz_messages.h), by which message_encoding.rb holds them to
# spec/codec's samples and to an encoder of its own.  Each seeded fault of the
# walks and of the judge of texts fails that comparison or an abort of the
# frames' own checks.
set(message_encoding ${SMLM_RUBY} -I ${smlm_root}/tools/strata/lib
    ${CMAKE_CURRENT_SOURCE_DIR}/message_encoding.rb)
add_executable(message_verdicts message_verdicts.c fuzz_messages.c)
target_include_directories(message_verdicts PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(message_verdicts PRIVATE smlm_fuzz_tables smlmicro
    smlm_tables)
add_test(NAME message_encoding
    COMMAND ${message_encoding} $<TARGET_FILE:message_verdicts>)
foreach(seed_case IN ITEMS
    "codec_seed_columns_short|a cut walk packs otherwise"
    "codec_seed_columns_free|more loads than a step pays for"
    "codec_seed_text_cut_anywhere|a cut walk ends otherwise"
    "codec_seed_tags_unchecked|type 4 value 15 of seed 1: sized 23"
    "codec_seed_text_as_bytes|sample note_cut: sized"
    "codec_seed_check_past_limit|a text judged past the limit"
    "codec_seed_any_singleton|a foreign object for a singleton: sized"
    "codec_seed_unused_sent|sample pick_c: sized 5"
    "utf8_seed_surrogate|sample note_surrogate_first: sized"
    "utf8_seed_overlong|sample note_overlong_three: sized")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 failure)
	string(TOUPPER "${seed}" seed_macro)
	set(name message_verdicts_${seed})
	# The judge of texts is compiled in, ahead of the archive's.
	add_executable(${name} message_verdicts.c fuzz_messages.c
	    ${PROJECT_SOURCE_DIR}/src/utf8.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_fuzz_tables smlmicro
	    smlm_tables)
	target_compile_definitions(${name} PRIVATE SMLM_${seed_macro})
	add_test(NAME message_encoding_${seed}
	    COMMAND ${message_encoding} $<TARGET_FILE:${name}> 0)
	set_tests_properties(message_encoding_${seed} PROPERTIES
	    PASS_REGULAR_EXPRESSION "${failure}")
endforeach()
string(JOIN " " message_encoding_line ${message_encoding})
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/fuzz_messages_seeds
    "#!/bin/sh\nexec ${message_encoding_line} --seeds \"$1\"\n")
file(CHMOD ${CMAKE_CURRENT_BINARY_DIR}/fuzz_messages_seeds
    PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
# The receiving side: record_verdicts decodes the records of frames
# (fuzz_decode.h), by which message_decoding.rb holds the decoder to a decoder
# of its own.  Each seeded fault of the decoder and of the batch it builds in
# fails that comparison or an abort of the frames' own checks.
set(message_decoding ${SMLM_RUBY} -I ${smlm_root}/tools/strata/lib
    ${CMAKE_CURRENT_SOURCE_DIR}/message_decoding.rb)
set(record_verdicts_sources record_verdicts.c fuzz_decode.c textless_codec.c)
add_executable(record_verdicts ${record_verdicts_sources})
target_include_directories(record_verdicts PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(record_verdicts PRIVATE smlm_fuzz_tables smlmicro
    smlm_tables)
add_test(NAME message_decoding
    COMMAND ${message_decoding} $<TARGET_FILE:record_verdicts>)
foreach(seed_case IN ITEMS
    "decode_seed_one_piece|a decode that depends on where the ring ends"
    "decode_seed_sign_lost|signed numbers beside a tag .*slots"
    "decode_seed_across_by_piece|a value that is not the record's"
    "decode_seed_closes_free|does 24 units of work"
    "decode_seed_room_forgotten|a cut decode makes another value"
    "codec_seed_columns_free|more elements than a step pays for"
    "decode_seed_closed_early|a value that is not the record's"
    "decode_seed_view_of_ring|a value that is not the record's"
    "decode_seed_any_constructor|a value that is not the record's"
    "decode_seed_unused_kept|sample nested_b .*slots"
    "decode_seed_slot_past|a write past the message's slots"
    "decode_seed_published_early|an object of a refused record"
    "object_seed_batch_wraps|a write outside the room"
    "object_seed_batch_short|a write outside the room"
    "object_seed_batch_starts_kept|a start bit of no header")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 failure)
	string(TOUPPER "${seed}" seed_macro)
	set(name record_verdicts_${seed})
	# The object memory is compiled in, ahead of the archive's.
	add_executable(${name} ${record_verdicts_sources}
	    ${PROJECT_SOURCE_DIR}/src/object.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_fuzz_tables smlmicro
	    smlm_tables)
	target_compile_definitions(${name} PRIVATE SMLM_${seed_macro})
	add_test(NAME message_decoding_${seed}
	    COMMAND ${message_decoding} $<TARGET_FILE:${name}> 0)
	set_tests_properties(message_decoding_${seed} PROPERTIES
	    PASS_REGULAR_EXPRESSION "${failure}")
endforeach()
string(JOIN " " message_decoding_line ${message_decoding})
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/fuzz_decode_seeds
    "#!/bin/sh\nexec ${message_decoding_line} --seeds \"$1\"\n")
file(CHMOD ${CMAKE_CURRENT_BINARY_DIR}/fuzz_decode_seeds
    PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
# The fuzz target of the runner's line reader (fuzz_run_line.h), for
# test_run_line, which runs the fixtures and the committed findings through
# it, and for fuzz_run_line_seeds, which writes its seed corpus.
add_library(smlm_fuzz_run_line STATIC fuzz_run_line.c)
target_include_directories(smlm_fuzz_run_line PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(smlm_fuzz_run_line PUBLIC smlm_run_lines)
target_link_libraries(test_run_line PRIVATE smlm_fuzz_run_line)
target_compile_definitions(test_run_line PRIVATE
    "SMLM_FUZZ_RUN_LINE_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/run_line\"")
add_executable(fuzz_run_line_seeds fuzz_run_line_seeds.c)
target_link_libraries(fuzz_run_line_seeds PRIVATE smlm_fuzz_run_line)

# The app slot's readers (src/slot_header.h, src/slot_report.h): test_slot, the
# fuzz target of all three (fuzz_slot.h), whose committed findings test_slot
# reads, and fuzz_slot_seeds, which writes its seed corpus.
add_library(smlm_fuzz_slot STATIC fuzz_slot.c line_checks.c)
target_include_directories(smlm_fuzz_slot PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(smlm_fuzz_slot PUBLIC smlm_slot)
target_link_libraries(test_slot PRIVATE smlm_fuzz_slot)
target_compile_definitions(test_slot PRIVATE
    "SMLM_FUZZ_SLOT_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/slot\"")
add_executable(fuzz_slot_seeds fuzz_slot_seeds.c)
target_link_libraries(fuzz_slot_seeds PRIVATE smlm_fuzz_slot)

# The fuzz target of smlm's readers of text about a board (fuzz_board_text.h),
# for test_board_tools, which runs the committed findings through it, and for
# fuzz_board_text_seeds, which writes its seed corpus.
add_library(smlm_fuzz_board_text STATIC fuzz_board_text.c)
target_include_directories(smlm_fuzz_board_text PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(smlm_fuzz_board_text PUBLIC smlm_board)
add_executable(fuzz_board_text_seeds fuzz_board_text_seeds.c)
target_link_libraries(fuzz_board_text_seeds PRIVATE smlm_fuzz_board_text)

# The fuzz target of what smlm install judges (fuzz_firmware_file.h), for
# test_firmware_file, which runs the committed findings through it, and for
# fuzz_firmware_file_seeds, which writes its seed corpus.
add_library(smlm_fuzz_firmware_file STATIC fuzz_firmware_file.c)
target_include_directories(smlm_fuzz_firmware_file PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(smlm_fuzz_firmware_file PUBLIC smlm_board)
add_executable(fuzz_firmware_file_seeds fuzz_firmware_file_seeds.c)
target_link_libraries(fuzz_firmware_file_seeds PRIVATE
    smlm_fuzz_firmware_file)

# The checks of the lines that tests write by hand.
add_library(smlm_line_checks STATIC line_checks.c)
target_include_directories(smlm_line_checks PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(smlm_line_checks PRIVATE smlmicro smlm_tables)

# The fuzz target of what smlm hears from a board on a serial port
# (fuzz_serial_board.h), for test_serial_board, which runs the committed findings
# through it, and for fuzz_serial_board_seeds, which writes its seed corpus.
add_library(smlm_fuzz_serial_board STATIC fuzz_serial_board.c line_checks.c)
target_include_directories(smlm_fuzz_serial_board PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(smlm_fuzz_serial_board PUBLIC smlm_board)
add_library(smlm_fuzz_rom_board STATIC fuzz_rom_board.c)
target_include_directories(smlm_fuzz_rom_board PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(smlm_fuzz_rom_board PUBLIC smlm_board)
add_executable(fuzz_rom_board_seeds fuzz_rom_board_seeds.c)
add_executable(fuzz_serial_board_seeds fuzz_serial_board_seeds.c)
target_link_libraries(fuzz_serial_board_seeds PRIVATE smlm_fuzz_serial_board)

# The seeded faults of the app slot's readers: test_slot built over readers
# compiled with one fault, which passes only if the named case fails on a check
# of test_slot.c.  Of the header: a length past the capacity, another format,
# and bytes after the header taken.  Of the identity line in flash: a line of
# another kind, a control byte, and a line whose newline has not come taken.
# Of the report: a line out of order and a number in capitals taken, and a
# report that keeps what an unfinished one before it said.
foreach(seed_case IN ITEMS
    "capacity|test_header_length"
    "format|test_header_fields"
    "rest|test_header_rest"
    "any_kind|test_identity_refused"
    "control_byte|test_identity_refused"
    "no_newline|test_identity_bound"
    "order|test_report_order"
    "keep_report|test_report_order"
    "upper_hex|test_report_values")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	string(TOUPPER "${seed}" seed_macro)
	set(name test_slot_seed_${seed})
	add_executable(${name} test_slot.c fuzz_slot.c line_checks.c
	    ${PROJECT_SOURCE_DIR}/src/slot_header.c
	    ${PROJECT_SOURCE_DIR}/src/slot_report.c
	    ${PROJECT_SOURCE_DIR}/src/loader_line.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/include)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_run_lines smlm_tables)
	target_compile_definitions(${name} PRIVATE SMLM_SLOT_SEED_${seed_macro}
	    "SMLM_FUZZ_SLOT_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/slot\"")
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_slot\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The values kept without power (src/store.h, src/store_range.h): the vectors that the
# specification judged (smlm_store_vectors.h), test_store, test_store_times over the same
# board in logical time (store_board.h), the fuzz target of what the
# store reads (fuzz_store.h), whose committed findings test_store reads, and
# fuzz_store_seeds, which writes its seed corpus.
set(smlm_store_vectors_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/store)
add_custom_command(
    OUTPUT ${smlm_store_vectors_dir}/smlm_store_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/store_vectors.rb
        ${smlm_store_vectors_dir}
    DEPENDS ${smlm_tables_inputs} ${smlm_root}/tools/gen/store_vectors.rb
        ${smlm_root}/spec/store/cases/slots.dl
        ${smlm_root}/spec/store/cases/example.dl
    COMMENT "Generating the store's vectors of spec/store"
    VERBATIM)
add_library(smlm_store_vectors INTERFACE
    ${smlm_store_vectors_dir}/smlm_store_vectors.h)
target_include_directories(smlm_store_vectors INTERFACE
    ${smlm_store_vectors_dir})
add_library(smlm_fuzz_store STATIC fuzz_store.c store_board.c store_bytes.c
    kept_bytes.c range_memory.c)
target_include_directories(smlm_fuzz_store PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(smlm_fuzz_store PUBLIC smlm_store)
target_link_libraries(test_store PRIVATE smlm_fuzz_store smlm_store_vectors)
target_link_libraries(test_store_times PRIVATE smlm_fuzz_store)
target_link_libraries(test_store_devices PRIVATE smlm_store_devices
    smlm_container_samples)
target_compile_definitions(test_store PRIVATE
    "SMLM_FUZZ_STORE_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/store\"")
add_executable(fuzz_store_seeds fuzz_store_seeds.c)
target_link_libraries(fuzz_store_seeds PRIVATE smlm_fuzz_store)

# The check of the unit of kept values without one of its rules, by the rule's number
# (ports/store/store_check.h); bytes that are too long and are kept as far as they have room;
# a write into the value itself; and a save that leaves out what stands under the key of a line that does not admit it.
foreach(row IN ITEMS
    "without_1|test_second_app|SMLM_STORE_CHECK_SEED_WITHOUT=1"
    "without_2|test_past_the_room|SMLM_STORE_CHECK_SEED_WITHOUT=2"
    "without_3|test_key_twice|SMLM_STORE_CHECK_SEED_WITHOUT=3"
    "first_bytes|test_calls_of_bytes|SMLM_STORE_DEVICES_SEED_FIRST_BYTES"
    "in_place|test_calls_of_bytes|SMLM_STORE_DEVICES_SEED_IN_PLACE"
    "key_claimed|test_edits_of_a_line|SMLM_STORE_SEED_KEY_CLAIMED")
	string(REPLACE "|" ";" row "${row}")
	list(GET row 0 seed)
	list(GET row 1 case)
	list(GET row 2 definition)
	set(name test_store_devices_seed_${seed})
	add_executable(${name} test_store_devices.c ${SMLM_STORE_SOURCES})
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_compile_definitions(${name} PRIVATE ${definition})
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_trace_readers smlm_store_devices smlm_container_samples smlmicro)
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES
	    PASS_REGULAR_EXPRESSION "FAIL ${case}")
endforeach()

# The store through every order of events up to a bound, over a range of units units of two
# slots, as name; what follows are the sources' definitions.
function(smlm_add_store_cut name units)
	add_executable(${name} test_store_cut.c store_bytes.c kept_bytes.c range_memory.c
	    ${SMLM_STORE_SOURCES})
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/include)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_kept_page
	    smlm_tables)
	target_compile_definitions(${name} PRIVATE
	    SMLM_TEST_RANGE_UNITS=${units} SMLM_TEST_RANGE_SLOTS=2 ${ARGN})
	if(SMLM_SANITIZE)
		target_compile_definitions(${name} PRIVATE SMLM_SANITIZED)
	endif()
endfunction()
# The sanitizers slow it down by far, and find nothing more in the longer range.
if(SMLM_SANITIZE)
	set(store_cut_units 2)
else()
	set(store_cut_units 3)
endif()
smlm_add_store_cut(test_store_cut ${store_cut_units})
add_test(NAME test_store_cut COMMAND test_store_cut)
if(SMLM_SANITIZE)
	set_tests_properties(test_store_cut PROPERTIES
	    ENVIRONMENT "${sanitizer_env}")
endif()

# The seeded faults of the store, which are those of the writer and the reader in
# spec/tla/Store.tla under their names there, and one of a line's length: test_store_cut over a store compiled with
# one fault, which passes only if the named case breaks the named property.
foreach(seed_case IN ITEMS
    "first_found|test_foreign|OneAnswer"
    "place_ignored|test_foreign|OneAnswer"
    "place_before_turn|test_foreign|OneAnswer"
    "unread_is_empty|test_cuts|UnreadIsFirst"
    "key_unread|test_room|NoForeign"
    "length_exact|test_cuts|KeptIsHanded"
    "line_ignored|test_shorter_line|KeptIsHanded"
    "last_of_key|test_foreign|KeptIsHanded"
    "unread_handed|test_cuts|UnreadIsFirst"
    "turn_reused|test_cuts|TurnsRise"
    "turn_wraps|test_foreign|TurnsRise"
    "found_slot_written|test_foreign|WrittenOnce"
    "erase_by_reading|test_cuts|WrittenOnce"
    "head_erased|test_cuts|HeadStays"
    "switch_again|test_cuts|EraseEarned"
    "own_entries_alone|test_room|OthersStay"
    "key_claimed|test_room|OthersStay"
    "dropped_returns|test_room|StartChangesNothing"
    "dropped_returns|test_start_between_saves|equal"
    "gap_filled|test_room|OthersStay"
    "start_saves|test_cuts|OnlySetsWrite")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	list(GET seed_case 2 property)
	string(TOUPPER "${seed}" seed_macro)
	set(name test_store_cut_seed_${seed})
	if(NOT TARGET ${name})
		smlm_add_store_cut(${name} 2 SMLM_STORE_SEED_${seed_macro})
	endif()
	add_test(NAME ${name}_${case} COMMAND ${name} ${case})
	set_tests_properties(${name}_${case} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_store_cut\\.c:[0-9]+: ${property}")
	if(SMLM_SANITIZE)
		set_tests_properties(${name}_${case} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The seeded faults that test_store finds: a number of another length than its own handed
# out, a program that keeps nothing and has the range read, and, where the sanitizer
# reports it, a length used before it is bounded.  And those that test_store_times finds: a
# save without a rest before it, a start that saves what it read, a write that is not
# charged, and saving that goes on behind a refused write, a refused erase and a refused
# read.
foreach(seed_case IN ITEMS
    "number_of_any_length|test_store|test_number_of_three_bytes|FAIL"
    "read_without_values|test_store|test_counts_without_values|FAIL"
    "length_unbounded|test_store|test_slots_judged|AddressSanitizer: heap-buffer-overflow"
    "no_rest|test_store_times|test_fifty_changes|FAIL"
    "start_saves|test_store_times|test_start_alone|FAIL"
    "not_charged|test_store_times|test_allowance|FAIL"
    "not_charged|test_store_times|test_year|FAIL"
    "saving_goes_on|test_store_times|test_refused|FAIL"
    "switch_again|test_store_times|test_refused|FAIL"
    "unread_is_empty|test_store_times|test_refused|FAIL")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 test)
	list(GET seed_case 2 case)
	list(GET seed_case 3 failure)
	if(failure MATCHES "AddressSanitizer" AND NOT SMLM_SANITIZE)
		continue()
	endif()
	if(failure STREQUAL "FAIL")
		set(failure "FAIL ${case}: .*${test}\\.c:[0-9]+")
	endif()
	string(TOUPPER "${seed}" seed_macro)
	set(name ${test}_seed_${seed})
	if(NOT TARGET ${name})
		add_executable(${name} ${test}.c fuzz_store.c store_board.c
		    store_bytes.c kept_bytes.c range_memory.c ${SMLM_STORE_SOURCES})
		target_include_directories(${name} PRIVATE
		    ${PROJECT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/include)
		target_link_libraries(${name} PRIVATE smlm_unit smlm_kept_page
		    smlm_store_vectors smlm_tables)
		target_compile_definitions(${name} PRIVATE
		    SMLM_STORE_SEED_${seed_macro}
		    "SMLM_FUZZ_STORE_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/store\"")
		if(SMLM_SANITIZE)
			target_compile_definitions(${name} PRIVATE
			    SMLM_SANITIZED)
		endif()
	endif()
	add_test(NAME ${name}_${case} COMMAND ${name} ${case})
	set_tests_properties(${name}_${case} PROPERTIES PASS_REGULAR_EXPRESSION
	    "${failure}")
	if(SMLM_SANITIZE)
		set_tests_properties(${name}_${case} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The reader of the log of rows (src/rows.h): the vectors that the specification judged
# (smlm_rows_vectors.h), test_rows, the fuzz target of the reader (fuzz_rows.h), whose
# committed findings test_rows reads, and fuzz_rows_seeds, which writes its seed corpus.
set(smlm_rows_vectors_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/rows)
file(GLOB smlm_rows_cases CONFIGURE_DEPENDS ${smlm_root}/spec/rows/cases/*.dl)
add_custom_command(
    OUTPUT ${smlm_rows_vectors_dir}/smlm_rows_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/rows_vectors.rb
        ${smlm_rows_vectors_dir}
    DEPENDS ${smlm_tables_inputs} ${smlm_rows_cases}
    COMMENT "Generating the vectors of spec/rows"
    VERBATIM)
add_library(smlm_rows_vectors INTERFACE
    ${smlm_rows_vectors_dir}/smlm_rows_vectors.h)
target_include_directories(smlm_rows_vectors INTERFACE
    ${smlm_rows_vectors_dir})
add_library(smlm_fuzz_rows STATIC fuzz_rows.c rows_bytes.c kept_bytes.c)
target_include_directories(smlm_fuzz_rows PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(smlm_fuzz_rows PUBLIC smlm_rows)
target_link_libraries(test_rows PRIVATE smlm_fuzz_rows smlm_rows_vectors)
target_compile_definitions(test_rows PRIVATE
    "SMLM_FUZZ_ROWS_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/rows\"")
add_executable(fuzz_rows_seeds fuzz_rows_seeds.c)
target_link_libraries(fuzz_rows_seeds PRIVATE smlm_fuzz_rows)

# What a start's pass reads, by a log whose check test_rows_pass counts.
add_library(smlm_rows_counted STATIC ${SMLM_ROWS_SOURCES}
    ${PROJECT_SOURCE_DIR}/src/kept_page.c)
target_include_directories(smlm_rows_counted PUBLIC ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(smlm_rows_counted PUBLIC smlm_run_lines smlm_tables)
target_compile_definitions(smlm_rows_counted PRIVATE
    smlm_run_crc_add=count_check_add)
add_executable(test_rows_pass test_rows_pass.c rows_bytes.c kept_bytes.c)
target_link_libraries(test_rows_pass PRIVATE smlm_unit smlm_rows_counted)
add_test(NAME test_rows_pass COMMAND test_rows_pass)
if(SMLM_SANITIZE)
	set_tests_properties(test_rows_pass PROPERTIES
	    ENVIRONMENT "${sanitizer_env}")
endif()

# The seeded faults of the reader of rows: test_rows over a reader compiled with one
# fault, which passes only if the named case fails.  A length and a count used before they
# are bounded, which the sanitizer reports too; and those of spec/tla/Rows.tla's reader,
# under their names there: rows given the head of the unit before, rows of another width
# than their head's, and a start that goes on with foreign bytes which state its number.
# The last is a start carried across a unit without a head.
foreach(seed_case IN ITEMS
    "length_unbounded|test_pages|FAIL"
    "length_unbounded|test_length_past_the_page|AddressSanitizer: heap-buffer-overflow"
    "count_unbounded|test_pages|FAIL"
    "count_unbounded|test_count_past_the_range|AddressSanitizer: heap-buffer-overflow"
    "width_unread|test_units|FAIL"
    "width_unread|test_tables|FAIL"
    "head_carried|test_missing_head|FAIL"
    "joined_by_number_alone|test_number_stated_before|FAIL"
    "missing_head_crossed|test_missing_head|FAIL")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	list(GET seed_case 2 failure)
	if(failure MATCHES "AddressSanitizer" AND NOT SMLM_SANITIZE)
		continue()
	endif()
	if(failure STREQUAL "FAIL")
		set(failure "FAIL ${case}: .*test_rows\\.c:[0-9]+")
	endif()
	string(TOUPPER "${seed}" seed_macro)
	set(name test_rows_seed_${seed})
	if(NOT TARGET ${name})
		add_executable(${name} test_rows.c fuzz_rows.c rows_bytes.c
		    kept_bytes.c ${PROJECT_SOURCE_DIR}/src/rows.c)
		target_include_directories(${name} PRIVATE
		    ${PROJECT_SOURCE_DIR}/src)
		target_link_libraries(${name} PRIVATE smlm_unit smlm_kept_page
		    smlm_rows_vectors smlm_tables)
		target_compile_definitions(${name} PRIVATE
		    SMLM_ROWS_SEED_${seed_macro}
		    "SMLM_FUZZ_ROWS_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/rows\"")
	endif()
	add_test(NAME ${name}_${case} COMMAND ${name} ${case})
	set_tests_properties(${name}_${case} PROPERTIES PASS_REGULAR_EXPRESSION
	    "${failure}")
	if(SMLM_SANITIZE)
		set_tests_properties(${name}_${case} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The writer of the log of rows (src/rows_log.h) in logical time, over a Pico's range:
# test_rows_log, and the seeded faults of when a page is due.
target_link_libraries(test_rows_log PRIVATE smlm_fuzz_rows)
foreach(seed_case IN ITEMS
    "no_small_page|test_minutes"
    "deadline_anew|test_deadline")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	string(TOUPPER "${seed}" seed_macro)
	set(name test_rows_log_seed_${seed})
	add_executable(${name} test_rows_log.c rows_bytes.c kept_bytes.c
	    ${SMLM_ROWS_SOURCES})
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/include)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_kept_page smlm_tables)
	target_compile_definitions(${name} PRIVATE SMLM_ROWS_SEED_${seed_macro})
	add_test(NAME ${name}_${case} COMMAND ${name} ${case})
	set_tests_properties(${name}_${case} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_rows_log\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name}_${case} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The store and the log in turn (src/range_turn.h) in logical time: test_range_turn, and the
# seeded faults of whose turn it is and of when the loop wakes.
target_link_libraries(test_range_turn PRIVATE smlm_range_turn)
foreach(seed_case IN ITEMS
    "store_first|test_erase_at_a_deadline"
    "store_first|test_start_reads_in_turn"
    "deadline_slept|test_wakes_for_both"
    "two_out|test_one_is_out")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	string(TOUPPER "${seed}" seed_macro)
	set(name test_range_turn_seed_${seed})
	if(NOT TARGET ${name})
		add_executable(${name} test_range_turn.c
		    ${PROJECT_SOURCE_DIR}/src/range_turn.c)
		target_include_directories(${name} PRIVATE
		    ${PROJECT_SOURCE_DIR}/include)
		target_link_libraries(${name} PRIVATE smlm_unit smlm_store smlm_rows)
		target_compile_definitions(${name} PRIVATE
		    SMLM_RANGE_SEED_${seed_macro})
	endif()
	add_test(NAME ${name}_${case} COMMAND ${name} ${case})
	set_tests_properties(${name}_${case} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_range_turn\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name}_${case} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The log of rows through every order of events up to a bound, over a range of three units
# of pages pages, as name; what follows are the sources' definitions.
function(smlm_add_rows_cut name pages)
	add_executable(${name} test_rows_cut.c rows_bytes.c kept_bytes.c range_memory.c
	    ${SMLM_ROWS_SOURCES})
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/include)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_kept_page smlm_tables)
	target_compile_definitions(${name} PRIVATE SMLM_TEST_RANGE_UNITS=3
	    SMLM_TEST_RANGE_SLOTS=${pages} ${ARGN})
	if(SMLM_SANITIZE)
		target_compile_definitions(${name} PRIVATE SMLM_SANITIZED)
	endif()
endfunction()
smlm_add_rows_cut(test_rows_cut 3)
add_test(NAME test_rows_cut COMMAND test_rows_cut)
if(SMLM_SANITIZE)
	set_tests_properties(test_rows_cut PROPERTIES
	    ENVIRONMENT "${sanitizer_env}")
endif()

# The seeded faults of the log, which are those of spec/tla/Rows.tla under their names there,
# but for the memory's, and a start that looks at heads alone: test_rows_cut over a reader, a writer or a clear with one fault,
# which passes only if the named case breaks the named property.
foreach(seed_case IN ITEMS
    "head_carried|3|test_foreign|OwnHead"
    "width_unread|3|test_foreign|OwnHead"
    "joined_by_number_alone|3|test_foreign|StartsApart"
    "unread_is_empty|3|test_cuts|PagesStay"
    "heads_alone|3|test_foreign|an erase spares"
    "found_unit_continued|2|test_cuts|WrittenOnce"
    "page_rewritten|3|test_cuts|WrittenOnce"
    "full_unit_erased|3|test_cuts|PagesStay"
    "rows_carried|3|test_cuts|OnlyAdded"
    "refused_erase_taken|3|test_cuts|WrittenOnce"
    "number_of_the_unit_before|3|test_cuts|StartsApart"
    "number_of_each_unit|2|test_full|StartsApart"
    "number_alternates|2|test_starts|NumbersApart"
    "cleared_from_the_first|3|test_clears|InOrder"
    "clear_goes_on|3|test_clears|InOrder")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 pages)
	list(GET seed_case 2 case)
	list(GET seed_case 3 property)
	string(TOUPPER "${seed}" seed_macro)
	set(name test_rows_cut_seed_${seed})
	smlm_add_rows_cut(${name} ${pages} SMLM_ROWS_SEED_${seed_macro})
	add_test(NAME ${name}_${case} COMMAND ${name} ${case})
	set_tests_properties(${name}_${case} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_rows_cut\\.c:[0-9]+: ${property}")
	if(SMLM_SANITIZE)
		set_tests_properties(${name}_${case} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The loader over a serial port (ports/readymade: loader, restart) on a board of
# the host's (loader_board.h): the vectors that the specification judged
# (smlm_loader_vectors.h), test_loader, the fuzz target of what the board reads
# (fuzz_loader.h), whose committed findings test_loader reads, and
# fuzz_loader_seeds, which writes its seed corpus.
set(smlm_loader_vectors_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/loader)
add_custom_command(
    OUTPUT ${smlm_loader_vectors_dir}/smlm_loader_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/loader_vectors.rb
        ${smlm_loader_vectors_dir}
    DEPENDS ${smlm_tables_inputs}
    COMMENT "Generating the loader vectors of spec/slot"
    VERBATIM)
add_library(smlm_loader_vectors INTERFACE
    ${smlm_loader_vectors_dir}/smlm_loader_vectors.h)
target_include_directories(smlm_loader_vectors INTERFACE
    ${smlm_loader_vectors_dir})
set(smlm_loader_sources ${PROJECT_SOURCE_DIR}/ports/readymade/loader.c
    ${PROJECT_SOURCE_DIR}/ports/readymade/restart.c)
add_library(smlm_loader STATIC ${smlm_loader_sources})
target_compile_options(smlm_loader PRIVATE ${SMLM_FREESTANDING})
target_include_directories(smlm_loader
    PUBLIC ${PROJECT_SOURCE_DIR}/ports/readymade
    PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(smlm_loader PUBLIC smlm_slot)
add_library(smlm_fuzz_loader STATIC fuzz_loader.c line_checks.c loader_board.c)
target_include_directories(smlm_fuzz_loader PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(smlm_fuzz_loader PUBLIC smlm_loader)
target_link_libraries(test_loader PRIVATE smlm_fuzz_loader smlm_loader_vectors)
target_compile_definitions(test_loader PRIVATE
    "SMLM_FUZZ_LOADER_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/loader\"")
add_executable(fuzz_loader_seeds fuzz_loader_seeds.c)
target_link_libraries(fuzz_loader_seeds PRIVATE smlm_fuzz_loader)
# The same loader of the board that a button opens and whose console has links that end,
# with the fuzz target of what a computer writes to it over the air.
add_library(smlm_button_loader STATIC ${smlm_loader_sources})
target_compile_options(smlm_button_loader PRIVATE ${SMLM_FREESTANDING})
target_include_directories(smlm_button_loader
    PUBLIC ${PROJECT_SOURCE_DIR}/ports/readymade
    PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(smlm_button_loader PUBLIC smlm_banglejs2_slot)
add_library(smlm_fuzz_button_loader STATIC fuzz_loader.c line_checks.c loader_board.c)
target_include_directories(smlm_fuzz_button_loader
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(smlm_fuzz_button_loader PUBLIC smlm_button_loader)
target_include_directories(test_button_loader BEFORE
    PRIVATE ${smlm_banglejs2_tables_dir})
target_link_libraries(test_button_loader PRIVATE smlm_fuzz_button_loader)
target_compile_definitions(test_button_loader PRIVATE
    "SMLM_FUZZ_LOADER_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/button_loader\"")
add_executable(fuzz_button_loader_seeds fuzz_loader_seeds.c)
target_link_libraries(fuzz_button_loader_seeds PRIVATE smlm_fuzz_button_loader)

# The seeded faults of the loader: test_loader built over sources compiled with
# one fault, which passes only if the named case fails, for the reason named: the
# slot's rule that the board saw broken, or the check of test_loader.c.  Begin's
# bound, end's count, a line's check, the last block's fill, the reading back of
# an erase and the end of a transfer whose write failed left out; and a mark
# taken after any reset.
foreach(seed_case IN ITEMS
    "loader_seed_no_capacity|test_too_long|broken: a write past the slot"
    "loader_seed_end_uncounted|test_every_order|broken: a header over a part of an image"
    "loader_seed_check|test_request|choice.number is [0-9]+, expected 0"
    "loader_seed_no_fill|test_loads|broken: a write that is not of whole blocks"
    "loader_seed_no_read_back|test_every_order|answer.kind is [0-9]+, expected [0-9]+"
    "loader_seed_failure_kept|test_every_order|answer.rule is [0-9]+, expected [0-9]+"
    "restart_seed_any_reset|test_starts|choice.number is [0-9]+, expected 0")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	list(GET seed_case 2 reason)
	string(TOUPPER "${seed}" seed_macro)
	set(name test_${seed})
	add_executable(${name} test_loader.c fuzz_loader.c line_checks.c
	    loader_board.c
	    ${smlm_loader_sources} ${PROJECT_SOURCE_DIR}/src/loader_line.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/ports/readymade)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_slot
	    smlm_loader_vectors)
	target_compile_definitions(${name} PRIVATE SMLM_${seed_macro}
	    "SMLM_FUZZ_LOADER_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/loader\"")
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "${reason}.*FAIL ${case}: |FAIL ${case}: .*test_loader\\.c:[0-9]+: ${reason}")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# A Bluetooth characteristic (ports/bluetooth/characteristic.c) over a port that
# the test scripts, with its fuzz target (fuzz_characteristic.h), whose corpus
# fuzz_characteristic_seeds writes; the requests that spec/bluetooth answers; and
# its seeded faults, each written by characteristic_seeds.rb, which passes only if
# the named case fails.
set(smlm_phone_vectors_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/phone)
add_custom_command(
    OUTPUT ${smlm_phone_vectors_dir}/smlm_phone_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/phone_vectors.rb
        ${smlm_phone_vectors_dir}
    DEPENDS ${smlm_root}/tools/gen/phone_vectors.rb ${smlm_root}/tools/gen/gen.rb
        ${smlm_root}/spec/bluetooth/bluetooth.dl
        ${smlm_root}/spec/bluetooth/cases/requests.dl
    COMMENT "Generating the phone's requests of spec/bluetooth"
    VERBATIM)
add_library(smlm_phone_vectors INTERFACE
    ${smlm_phone_vectors_dir}/smlm_phone_vectors.h)
target_include_directories(smlm_phone_vectors INTERFACE ${smlm_phone_vectors_dir})
function(smlm_characteristic_test name source)
	if(NOT TARGET ${name})
		add_executable(${name} test_characteristic.c)
	endif()
	target_sources(${name} PRIVATE characteristic_script.c
	    fuzz_characteristic.c)
	target_include_directories(${name} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth)
	target_compile_definitions(${name} PRIVATE
	    SMLM_CHARACTERISTIC_SOURCE="${source}"
	    "SMLM_FUZZ_CHARACTERISTIC_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/characteristic\"")
	target_link_libraries(${name} PRIVATE smlm_unit smlmicro smlm_tables
	    smlm_phone_vectors)
endfunction()
set(driver ${PROJECT_SOURCE_DIR}/ports/bluetooth/characteristic.c)
smlm_characteristic_test(test_characteristic ${driver})
add_executable(fuzz_characteristic_seeds fuzz_characteristic_seeds.c
    fuzz_characteristic.c characteristic_script.c ${driver})
target_include_directories(fuzz_characteristic_seeds PRIVATE
    ${PROJECT_SOURCE_DIR}/ports/bluetooth)
target_link_libraries(fuzz_characteristic_seeds PRIVATE smlmicro smlm_tables)
foreach(seed_case IN ITEMS "long_write_cut|test_writes"
    "long_write_cut|test_fuzz_corpus" "value_lent|test_interrupted"
    "value_lent|test_fuzz_corpus" "count_in_two_steps|test_interrupted"
    "reset_in_two_steps|test_interrupted" "debt_in_two_steps|test_interrupted"
    "write_in_two_steps|test_interrupted" "count_unlocked|test_count"
    "listener_unlocked|test_telling" "signal_first|test_signal" "count_unbounded|test_count"
    "value_over_reset|test_reset" "always_told|test_telling"
    "debt_over_phone|test_telling" "debt_over_reset|test_reset"
    "debt_over_link|test_links" "copied_twice|test_copies")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	set(name test_characteristic_seed_${seed})
	if(NOT TARGET ${name})
		set(seeded ${CMAKE_CURRENT_BINARY_DIR}/characteristic_${seed}.c)
		add_custom_command(OUTPUT ${seeded}
		    COMMAND ${SMLM_RUBY}
		        ${CMAKE_CURRENT_SOURCE_DIR}/characteristic_seeds.rb
		        ${driver} ${seeded} ${seed}
		    DEPENDS ${driver} characteristic_seeds.rb seeded_source.rb VERBATIM)
		smlm_characteristic_test(${name} ${seeded})
		target_sources(${name} PRIVATE ${seeded})
		set_source_files_properties(${seeded} PROPERTIES HEADER_FILE_ONLY ON)
	endif()
	add_test(NAME ${name}_in_${case} COMMAND ${name} ${case})
	set_tests_properties(${name}_in_${case} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_characteristic\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name}_in_${case} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The driver of color LEDs (ports/pins/color_led.c) over a port that the test
# scripts, and its seeded faults, each written by color_led_seeds.rb, which passes
# only if the named case fails.
function(smlm_color_led_test name source)
	if(NOT TARGET ${name})
		add_executable(${name} test_color_led.c)
	endif()
	target_sources(${name} PRIVATE color_led_script.c
	    ${PROJECT_SOURCE_DIR}/ports/posix/pin.c)
	target_include_directories(${name} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/ports/posix)
	target_compile_definitions(${name} PRIVATE
	    SMLM_COLOR_LED_SOURCE="${source}")
	target_link_libraries(${name} PRIVATE smlm_unit smlmicro smlm_kinds)
endfunction()
set(driver ${PROJECT_SOURCE_DIR}/ports/pins/color_led.c)
smlm_color_led_test(test_color_led ${driver})
foreach(seed_case IN ITEMS "set_through|test_frame" "show_through|test_frame"
    "exchanged|test_orders" "usual_ignored|test_orders"
    "greatest_length|test_range" "frame_kept|test_end"
    "end_skipped|test_end" "looks_first|test_reset_during_frame"
    "set_untold|test_signal" "always_told|test_signal" "looks_once|test_signal_race"
    "none_out|test_places" "quiet_unrung|test_places")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	set(name test_color_led_seed_${seed})
	set(seeded ${CMAKE_CURRENT_BINARY_DIR}/color_led_${seed}.c)
	add_custom_command(OUTPUT ${seeded}
	    COMMAND ${SMLM_RUBY} ${CMAKE_CURRENT_SOURCE_DIR}/color_led_seeds.rb
	        ${driver} ${seeded} ${seed}
	    DEPENDS ${driver} color_led_seeds.rb seeded_source.rb VERBATIM)
	smlm_color_led_test(${name} ${seeded})
	target_sources(${name} PRIVATE ${seeded})
	set_source_files_properties(${seeded} PROPERTIES HEADER_FILE_ONLY ON)
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_color_led\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The driver of sound (ports/pins/samples.c) over hardware that the test plays, and its
# seeded faults, each written by samples_seeds.rb, which passes only if the named case
# fails.
function(smlm_samples_test name source)
	add_executable(${name} samples_output.c)
	target_include_directories(${name} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/pins)
	target_compile_definitions(${name} PRIVATE
	    SMLM_SAMPLES_SOURCE="${source}")
	target_link_libraries(${name} PRIVATE smlm_unit smlmicro smlm_kinds smlm_speech smlm_speech_gsm)
endfunction()
set(driver ${PROJECT_SOURCE_DIR}/ports/pins/samples.c)
smlm_samples_test(test_samples ${driver})
add_test(NAME test_samples COMMAND test_samples)
if(SMLM_SANITIZE)
	set_tests_properties(test_samples PROPERTIES
	    ENVIRONMENT "${sanitizer_env}")
endif()
foreach(seed_case IN ITEMS "run_repeated|test_lengths" "no_fade|test_lengths"
    "cut_to_rest|test_cut" "cut_goes_on|test_cut" "cut_frees_runs|test_cut_before_a_report"
    "cut_moves_the_loan|test_cut_in_a_fill" "cut_through|test_end"
    "stale_samples|test_lengths" "lent_twice|test_nothing_sent" "finish_cuts|test_end"
    "cut_finishes|test_end" "end_at_once|test_end"
    "end_unplayed_waits|test_end_unplayed" "over_early|test_over"
    "rest_in_the_middle|test_lengths" "no_zeros_behind|test_lengths" "no_zeros_before|test_lengths"
    "speech_hurried|test_recorded" "speech_in_steps|test_recorded"
    "speech_at_once|test_recorded" "speech_as_samples|test_recorded"
    "speech_goes_on|test_recorded" "never_softer|test_softer" "way_too_high|test_softer" "dense_over_a_cut|test_dense_late"
    "dense_over_samples|test_dense" "dense_over_nothing|test_dense" "dense_alone|test_dense"
    "dense_overwritten|test_dense" "gap_unseen|test_gaps" "gap_kept|test_gaps"
    "gap_passed_on|test_gaps_of_a_holder"
    "stop_unnoticed|test_late_reports"
    "close_on_a_stop|test_close_on_a_stop" "touched_last|test_end"
    "one_run|test_lengths" "untold|test_over" "always_told|test_room"
    "unlocked|test_lengths" "cut_unlocked|test_cut")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	set(name test_samples_seed_${seed})
	set(seeded ${CMAKE_CURRENT_BINARY_DIR}/samples_${seed}.c)
	add_custom_command(OUTPUT ${seeded}
	    COMMAND ${SMLM_RUBY} ${CMAKE_CURRENT_SOURCE_DIR}/samples_seeds.rb
	        ${driver} ${seeded} ${seed}
	    DEPENDS ${driver} samples_seeds.rb seeded_source.rb VERBATIM)
	smlm_samples_test(${name} ${seeded})
	target_sources(${name} PRIVATE ${seeded})
	set_source_files_properties(${seeded} PROPERTIES HEADER_FILE_ONLY ON)
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*samples_output\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# What a board hears of messages between boards against the data of spec/bluetooth, with
# its fuzz target (fuzz_radio_message.h) and that one's committed findings; and its
# seeded faults, each of which passes only if the named case fails.
set(radio_message fuzz_radio_message.c
    ${PROJECT_SOURCE_DIR}/ports/bluetooth/messages_device.c
    ${PROJECT_SOURCE_DIR}/ports/bluetooth/messages.c)
add_executable(fuzz_radio_message_seeds fuzz_radio_message_seeds.c)
target_link_libraries(fuzz_radio_message_seeds PRIVATE smlm_radio_message_vectors)
function(smlm_radio_message_test name)
	add_executable(${name} radio_messages.c ${radio_message})
	target_compile_definitions(${name} PRIVATE
	    "SMLM_FUZZ_RADIO_MESSAGE_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/radio_message\"")
	target_link_libraries(${name} PRIVATE smlm_unit smlmicro smlm_kinds
	    smlm_radio_message_vectors)
	add_test(NAME ${name} COMMAND ${name} ${ARGN})
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES ENVIRONMENT "${sanitizer_env}")
	endif()
endfunction()
smlm_radio_message_test(test_radio_message)
foreach(seed_case IN ITEMS "repeat_is_new|test_repeat" "noted_before_room|test_no_room")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(POP_FRONT seed_case seed case)
	set(name test_radio_message_seed_${seed})
	smlm_radio_message_test(${name} ${case})
	string(TOUPPER ${seed} seed)
	target_compile_definitions(${name} PRIVATE SMLM_MESSAGES_SEED_${seed})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*radio_messages\\.c:[0-9]+")
endforeach()

# The device of messages between boards, with its seeded faults, each of which passes only
# if the named case fails.
function(smlm_messages_device_test name)
	add_executable(${name} messages_device.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/messages_device.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/messages.c)
	target_include_directories(${name} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth)
	target_link_libraries(${name} PRIVATE smlm_unit smlmicro smlm_kinds
	    smlm_tables)
	add_test(NAME ${name} COMMAND ${name} ${ARGN})
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES ENVIRONMENT "${sanitizer_env}")
	endif()
endfunction()
smlm_messages_device_test(test_messages_device)
foreach(seed_case IN ITEMS "noted_before_room|test_burst" "reset_keeps|test_reset"
    "repeat_wakes|test_burst" "over_but_waits|test_voice_dropped"
    "voice_as_written|test_blocks_sent")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(POP_FRONT seed_case seed case)
	set(name test_messages_device_seed_${seed})
	smlm_messages_device_test(${name} ${case})
	string(TOUPPER ${seed} seed)
	target_compile_definitions(${name} PRIVATE SMLM_MESSAGES_SEED_${seed})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*messages_device\\.c:[0-9]+")
endforeach()

# The debt of time that is kept from the engine, with its seeded faults: a flood whose every
# packet is damaged, which no thread is told of; and a start of the receiver that ends it.
foreach(row IN ITEMS "test_time_kept"
    "test_time_kept_seed_threads_alone|test_floods|THREADS_ALONE"
    "test_time_kept_seed_start_spends|test_start_is_dear|START_SPENDS")
	string(REPLACE "|" ";" row "${row}")
	list(POP_FRONT row name case seed)
	add_executable(${name} time_kept.c ${PROJECT_SOURCE_DIR}/ports/bluetooth/time_kept.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/ports/bluetooth)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables)
	add_test(NAME ${name} COMMAND ${name} ${case})
	if(case)
		target_compile_definitions(${name} PRIVATE SMLM_TIME_KEPT_SEED_${seed})
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "FAIL ${case}: .*time_kept\\.c:[0-9]+")
	endif()
endforeach()

# The codec of recorded speech against the blocks of others, with the promises of its
# fuzz target (fuzz_speech.h) and its committed findings; and its seeded faults, each
# written by speech_seeds.rb, which passes only if the named case fails.
add_executable(fuzz_speech_seeds fuzz_speech_seeds.c)
target_link_libraries(fuzz_speech_seeds PRIVATE smlm_speech_vectors)
# The codec is source in place of the library's where a fault is planted.
function(smlm_speech_test name source)
	add_executable(${name} speech_blocks.c fuzz_speech.c ${source})
	target_include_directories(${name} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/pins)
	target_compile_definitions(${name} PRIVATE
	    "SMLM_FUZZ_SPEECH_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/speech\"")
	target_link_libraries(${name} PRIVATE smlm_unit smlm_speech_vectors)
	add_test(NAME ${name} COMMAND ${name} ${ARGN})
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endfunction()
set(codec ${PROJECT_SOURCE_DIR}/ports/pins/speech.c)
smlm_speech_test(test_speech ${codec})
foreach(seed_case IN ITEMS "rounded_once|test_played_as_others"
    "halves_swapped|test_made_as_others" "step_forgotten|test_each_block_alone"
    "head_step_unread|test_played_as_others" "step_beyond_begins|test_step_beyond"
    "longer_taken|test_no_block" "count_taken|test_no_count"
    "group_unfinished|test_lengths" "scale_left|test_played_as_others")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	set(seeded ${CMAKE_CURRENT_BINARY_DIR}/speech_${seed}.c)
	add_custom_command(OUTPUT ${seeded}
	    COMMAND ${SMLM_RUBY} ${CMAKE_CURRENT_SOURCE_DIR}/speech_seeds.rb
	        ${codec} ${seeded} ${seed}
	    DEPENDS ${codec} speech_seeds.rb seeded_source.rb VERBATIM)
	smlm_speech_test(test_speech_seed_${seed} ${seeded} ${case})
	set_tests_properties(test_speech_seed_${seed} PROPERTIES
	    PASS_REGULAR_EXPRESSION "FAIL ${case}: .*speech_blocks\\.c:[0-9]+")
endforeach()

# The denser codec of the same against what libgsm makes and plays (speech_gsm_made.h),
# with its fuzz target's promises and findings, and its seeded faults.
add_executable(fuzz_speech_gsm_seeds fuzz_speech_gsm_seeds.c)
target_link_libraries(fuzz_speech_gsm_seeds PRIVATE smlm_tables)
function(smlm_speech_gsm_test name source)
	add_executable(${name} speech_gsm_blocks.c fuzz_speech_gsm.c ${source})
	target_include_directories(${name} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/pins)
	target_compile_definitions(${name} PRIVATE
	    "SMLM_FUZZ_SPEECH_GSM_FINDINGS=\"${CMAKE_CURRENT_SOURCE_DIR}/fuzz/speech_gsm\"")
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables)
	add_test(NAME ${name} COMMAND ${name} ${ARGN})
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endfunction()
set(gsm_codec ${PROJECT_SOURCE_DIR}/ports/pins/speech_gsm.c)
smlm_speech_gsm_test(test_speech_gsm ${gsm_codec})
foreach(seed_case IN ITEMS "lag_left_out|test_made_as_others"
    "ratios_at_once|test_played_as_others" "scale_left|test_played_as_others"
    "lag_moved|test_strangers_block"
    "first_lag_longest|test_strangers_block" "residual_wraps|test_strangers_block" "half_byte_lost|test_made_as_others"
    "end_unfilled|test_lengths" "count_taken|test_no_frame"
    "length_taken|test_no_block")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	set(seeded ${CMAKE_CURRENT_BINARY_DIR}/speech_gsm_${seed}.c)
	add_custom_command(OUTPUT ${seeded}
	    COMMAND ${SMLM_RUBY} ${CMAKE_CURRENT_SOURCE_DIR}/speech_gsm_seeds.rb
	        ${gsm_codec} ${seeded} ${seed}
	    DEPENDS ${gsm_codec} speech_gsm_seeds.rb seeded_source.rb VERBATIM)
	smlm_speech_gsm_test(test_speech_gsm_seed_${seed} ${seeded} ${case})
	set_tests_properties(test_speech_gsm_seed_${seed} PROPERTIES
	    PASS_REGULAR_EXPRESSION "FAIL ${case}: .*speech_gsm_blocks\\.c:[0-9]+")
endforeach()

# What an output of sound takes of an arena, and its entry under an engine.
add_executable(test_samples_load samples_load.c place_load.c ${driver})
target_include_directories(test_samples_load PRIVATE ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/ports/pins)
target_link_libraries(test_samples_load PRIVATE smlm_test_base smlmicro
    smlm_tables smlm_kinds smlm_speech smlm_speech_gsm smlm_container_samples)
add_test(NAME test_samples_load COMMAND test_samples_load)

# The driver of a microphone (ports/pins/samples_input.c) over hardware that the test
# plays, and its seeded faults, each written by samples_input_seeds.rb, which passes only
# if the named case fails.
function(smlm_samples_input_test name source)
	add_executable(${name} samples_input.c ${PROJECT_SOURCE_DIR}/ports/pins/voice.c)
	target_include_directories(${name} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/pins)
	target_compile_definitions(${name} PRIVATE
	    SMLM_SAMPLES_SOURCE="${source}")
	target_link_libraries(${name} PRIVATE smlm_unit smlmicro smlm_kinds smlm_speech smlm_speech_gsm m)
endfunction()
set(driver ${PROJECT_SOURCE_DIR}/ports/pins/samples_input.c)
smlm_samples_input_test(test_samples_input ${driver})
add_test(NAME test_samples_input COMMAND test_samples_input)
if(SMLM_SANITIZE)
	set_tests_properties(test_samples_input PROPERTIES
	    ENVIRONMENT "${sanitizer_env}")
endif()
foreach(seed_case IN ITEMS "latest|test_loudest" "answered_again|test_loudest"
    "middle_heard|test_decibels" "unsettled|test_settling" "left_on|test_end"
    "kept|test_rest" "untold|test_told" "always_told|test_told"
    "told_for_another|test_end" "begun_again|test_rests_until_asked"
    "left_figure|test_end" "loudness_unlocked|test_loudest" "unlocked|test_rest")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	set(name test_samples_input_seed_${seed})
	set(seeded ${CMAKE_CURRENT_BINARY_DIR}/samples_input_${seed}.c)
	add_custom_command(OUTPUT ${seeded}
	    COMMAND ${SMLM_RUBY} ${CMAKE_CURRENT_SOURCE_DIR}/samples_input_seeds.rb
	        ${driver} ${seeded} ${seed}
	    DEPENDS ${driver} samples_input_seeds.rb seeded_source.rb VERBATIM)
	smlm_samples_input_test(${name} ${seeded})
	target_sources(${name} PRIVATE ${seeded})
	set_source_files_properties(${seeded} PROPERTIES HEADER_FILE_ONLY ON)
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*samples_input\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The driver of pads that feel a finger (ports/pins/touch_driver.c) over pads that the test
# plays, and its seeded faults, each written by touch_pads_seeds.rb, which passes only if the
# named case fails.
function(smlm_touch_pads_test name source)
	add_executable(${name} touch_pads.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/ports/pins)
	target_compile_definitions(${name} PRIVATE SMLM_TOUCH_SOURCE="${source}")
	target_link_libraries(${name} PRIVATE smlm_unit smlmicro smlm_kinds)
endfunction()
set(touch_driver ${PROJECT_SOURCE_DIR}/ports/pins/touch_driver.c)
smlm_touch_pads_test(test_touch_pads ${touch_driver})
add_test(NAME test_touch_pads COMMAND test_touch_pads)
if(SMLM_SANITIZE)
	set_tests_properties(test_touch_pads PROPERTIES ENVIRONMENT "${sanitizer_env}")
endif()
foreach(seed_case IN ITEMS "longest|test_hum" "gone_at_once|test_hum"
    "never_longer|test_drift" "told_each_look|test_touch" "untold|test_touch"
    "left_low|test_end" "remembered|test_end" "turns_go_on|test_end"
    "begun_at_configure|test_rests_until_asked" "two_at_once|test_touch"
    "stale|test_engine_gone" "unknown_touched|test_held"
    "one_limit|test_unsteady" "never_whole|test_held_for_hours"
    "crosses_slowly|test_unsteady" "cut_short|test_stall" "not_ready|test_any_finger"
    "held_down|test_clipped_on" "left_by_the_last|test_engine_gone")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	set(name test_touch_pads_seed_${seed})
	set(seeded ${CMAKE_CURRENT_BINARY_DIR}/touch_pads_${seed}.c)
	add_custom_command(OUTPUT ${seeded}
	    COMMAND ${SMLM_RUBY} ${CMAKE_CURRENT_SOURCE_DIR}/touch_pads_seeds.rb
	        ${touch_driver} ${seeded} ${seed}
	    DEPENDS ${touch_driver} touch_pads_seeds.rb seeded_source.rb VERBATIM)
	smlm_touch_pads_test(${name} ${seeded})
	target_sources(${name} PRIVATE ${seeded})
	set_source_files_properties(${seeded} PROPERTIES HEADER_FILE_ONLY ON)
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*touch_pads\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# What that driver records, and the voice's level (ports/pins/voice.c), with the seeded
# faults of both.
set(voice ${PROJECT_SOURCE_DIR}/ports/pins/voice.c)
function(smlm_samples_record_test name source voice)
	add_executable(${name} samples_record.c ${voice})
	target_include_directories(${name} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/pins)
	target_compile_definitions(${name} PRIVATE
	    SMLM_SAMPLES_SOURCE="${source}")
	target_link_libraries(${name} PRIVATE smlm_unit smlmicro smlm_kinds smlm_speech smlm_speech_gsm m)
endfunction()
smlm_samples_record_test(test_samples_record ${driver} ${voice})
add_test(NAME test_samples_record COMMAND test_samples_record)
if(SMLM_SANITIZE)
	set_tests_properties(test_samples_record PROPERTIES
	    ENVIRONMENT "${sanitizer_env}")
endif()
foreach(seed_case IN ITEMS "one_block|test_late" "loss_passed_over|test_lost"
    "loss_untold|test_lost_at_the_end" "end_untold|test_told_of_blocks"
    "drop_untold|test_told_of_a_drop"
    "gathered_uncounted|test_missed" "missed_untold|test_told_of_blocks"
    "end_dropped|test_lengths" "goes_on|test_lengths" "loan_lost|test_lent"
    "left_blocks|test_forgotten" "voice_middle|test_rest_is_silent"
    "voice_too_loud|test_factor" "voice_stays_low|test_factor_returns"
    "voice_hums|test_hum_is_taken_off" "voice_behind|test_factor_returns"
    "voice_hisses|test_hiss_is_taken_off"
    "voice_hiss_left|test_words_and_pauses" "voice_hiss_as_stated|test_hiss_is_learned"
    "voice_hiss_forgotten|test_hiss_stays_known" "voice_hiss_of_none|test_quiet_is_as_heard"
    "voice_askew|test_tone_stays" "voice_click_stays|test_click_is_forgotten"
    "voice_cut_off|test_any_samples"
    "voice_torn|test_strong_is_whole" "voice_jumps|test_closes_evenly"
    "voice_faded_in|test_word_begins" "voice_hiss_stuck|test_hiss_comes_back"
    "frame_dropped|test_cut_short" "work_at_once|test_work_is_shared_out"
    "encoder_goes_on|test_forgotten" "work_goes_on|test_forgotten")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	set(name test_samples_record_seed_${seed})
	set(seeded ${CMAKE_CURRENT_BINARY_DIR}/samples_record_${seed}.c)
	set(sources ${driver} ${voice})
	if(seed MATCHES "^voice_")
		set(faulty ${voice})
		list(TRANSFORM sources REPLACE "^.*/voice\\.c$" ${seeded})
	else()
		set(faulty ${driver})
		list(TRANSFORM sources REPLACE "^.*/samples_input\\.c$" ${seeded})
	endif()
	add_custom_command(OUTPUT ${seeded}
	    COMMAND ${SMLM_RUBY} ${CMAKE_CURRENT_SOURCE_DIR}/samples_record_seeds.rb
	        ${faulty} ${seeded} ${seed}
	    DEPENDS ${faulty} samples_record_seeds.rb seeded_source.rb VERBATIM)
	smlm_samples_record_test(${name} ${sources})
	if(NOT seed MATCHES "^voice_")
		target_sources(${name} PRIVATE ${seeded})
		set_source_files_properties(${seeded} PROPERTIES HEADER_FILE_ONLY ON)
	endif()
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*samples_record\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The driver of a HUB75 panel (ports/pins/hub75.c) under the driver of color LEDs
# and over a stand-in of the block and the panel, for each DMA that the stand-in has,
# with the list of its chip: one that follows links, and the RP2350's two channels.  Its
# seeded faults, and one of the driver of color LEDs, are each written by
# hub75_seeds.rb or color_led_seeds.rb, for a test that passes only if the named case
# fails.
function(smlm_hub75_test name dma library source)
	if(NOT TARGET ${name})
		add_executable(${name} test_hub75.c)
	endif()
	if(dma STREQUAL "linked")
		set(list ${CMAKE_CURRENT_SOURCE_DIR}/hub75_linked)
	else()
		set(list ${PROJECT_SOURCE_DIR}/ports/rp2/rp2350
		    ${PROJECT_SOURCE_DIR}/ports/rp2)
	endif()
	target_sources(${name} PRIVATE hub75_stand_in.c hub75_${dma}.c
	    ${PROJECT_SOURCE_DIR}/ports/posix/pin.c)
	target_include_directories(${name} PRIVATE ${list}
	    ${PROJECT_SOURCE_DIR}/ports/pins ${PROJECT_SOURCE_DIR}/ports/posix)
	target_compile_definitions(${name} PRIVATE SMLM_HUB75_SOURCE="${source}"
	    SMLM_COLOR_LED_SOURCE="${library}")
	target_link_libraries(${name} PRIVATE smlm_unit smlmicro smlm_kinds)
endfunction()
set(library ${PROJECT_SOURCE_DIR}/ports/pins/color_led.c)
set(driver ${PROJECT_SOURCE_DIR}/ports/pins/hub75.c)
smlm_hub75_test(test_hub75 linked ${library} ${driver})
smlm_hub75_test(test_hub75_channels channels ${library} ${driver})
add_test(NAME test_hub75_channels COMMAND test_hub75_channels)
if(SMLM_SANITIZE)
	set_tests_properties(test_hub75_channels PROPERTIES
	    ENVIRONMENT "${sanitizer_env}")
endif()
foreach(seed_case IN ITEMS "linked|left_open|test_shows"
    "linked|stores_exchanged|test_shows" "linked|first_end|test_shows"
    "linked|copied_twice|test_counts" "linked|stopped_lit|test_fatal"
    "linked|stopped_reporting|test_fatal"
    "linked|no_look|test_look" "linked|judged_at_once|test_look_at_new_list"
    "linked|lit_at_once|test_start" "linked|row_of_its_plane|test_start"
    "linked|left_out|test_given_up" "linked|mark_kept|test_handed_on"
    "linked|built_once|test_given_up"
    "linked|exchanged|test_orders" "channels|left_open|test_shows"
    "channels|first_end|test_shows" "channels|stopped_released|test_end")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 dma)
	list(GET seed_case 1 seed)
	list(GET seed_case 2 case)
	set(name test_hub75_${dma}_seed_${seed})
	set(seeded ${CMAKE_CURRENT_BINARY_DIR}/hub75_${dma}_${seed}.c)
	if(seed STREQUAL "stopped_released")
		set(seeds color_led_seeds.rb)
		set(source ${library})
		set(sources ${seeded} ${driver})
	else()
		set(seeds hub75_seeds.rb)
		set(source ${driver})
		set(sources ${library} ${seeded})
	endif()
	add_custom_command(OUTPUT ${seeded}
	    COMMAND ${SMLM_RUBY} ${CMAKE_CURRENT_SOURCE_DIR}/${seeds}
	        ${source} ${seeded} ${seed}
	    DEPENDS ${source} ${seeds} seeded_source.rb VERBATIM)
	smlm_hub75_test(${name} ${dma} ${sources})
	target_sources(${name} PRIVATE ${seeded})
	set_source_files_properties(${seeded} PROPERTIES HEADER_FILE_ONLY ON)
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_hub75\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The ready-made firmware's decisions and words (ports/readymade): test_ready_start
# over the engine, and test_ready_report over an engine of its own, with the table
# of each board that has the firmware.  Their seeds: an image taken whatever its
# digest; the name that an image asked for among the lines; a new opening of the
# console unseen while a report goes on; a report of every change; and a process
# read again between two of its lines.
function(smlm_ready_test name test)
	if(NOT TARGET ${name})
		add_executable(${name} ${test}.c)
	endif()
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/ports/readymade)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	target_link_libraries(${name} PRIVATE smlm_unit smlm_slot smlm_tables
	    smlm_kinds)
	if(test STREQUAL "test_ready_start")
		target_sources(${name} PRIVATE
		    ${PROJECT_SOURCE_DIR}/ports/readymade/start.c)
		target_link_libraries(${name} PRIVATE smlm_container_samples
		    smlmicro)
	else()
		target_sources(${name} PRIVATE
		    ${PROJECT_SOURCE_DIR}/ports/readymade/report.c
		    ${PROJECT_SOURCE_DIR}/src/watches.c
		    ${PROJECT_SOURCE_DIR}/ports/pins/pin_driver.c
		    ${PROJECT_SOURCE_DIR}/ports/pins/input_driver.c
		    ${PROJECT_SOURCE_DIR}/ports/pins/pwm_driver.c
		    ${PROJECT_SOURCE_DIR}/ports/pins/analog_driver.c
		    ${PROJECT_SOURCE_DIR}/ports/pins/temperature_driver.c
		    unused_pads.c
		    ${PROJECT_SOURCE_DIR}/ports/posix/pin.c)
		target_include_directories(${name} PRIVATE
		    ${PROJECT_SOURCE_DIR}/ports/pins
		    ${PROJECT_SOURCE_DIR}/ports/posix)
	endif()
endfunction()
smlm_ready_test(test_ready_start test_ready_start)
smlm_ready_test(test_ready_report test_ready_report)
target_sources(test_ready_report PRIVATE
    ${PROJECT_SOURCE_DIR}/ports/rp2/board_kb2040.c)
smlm_rp2_on_host(test_ready_report rp2/board_kb2040)
foreach(board IN ITEMS pico feather_dvi)
	set(name test_ready_report_${board})
	smlm_ready_test(${name} test_ready_report)
	target_sources(${name} PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/rp2/board_${board}.c)
	smlm_rp2_on_host(${name} rp2/board_${board})
	add_test(NAME ${name} COMMAND ${name})
endforeach()
foreach(seed_case IN ITEMS "digest|test_ready_start|test_damaged"
    "asked_name|test_ready_report|test_names"
    "opening|test_ready_report|test_opening"
    "no_pause|test_ready_report|test_change"
    "late_look|test_ready_report|test_change_within")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 test)
	list(GET seed_case 2 case)
	string(TOUPPER "${seed}" seed_macro)
	set(name ${test}_seed_${seed})
	smlm_ready_test(${name} ${test} SMLM_READYMADE_SEED_${seed_macro})
	if(test STREQUAL "test_ready_report")
		target_sources(${name} PRIVATE
		    ${PROJECT_SOURCE_DIR}/ports/rp2/board_kb2040.c)
		smlm_rp2_on_host(${name} rp2/board_kb2040)
	endif()
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*${test}\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# What a program says, as the ready-made firmware puts it on its console:
# test_text_lines, which has the writer in it, against the texts of the specification
# (smlm_text_vectors.h) and with the reader of a request that a line must not be; and
# test_ready_text, over the engine and programs that speak.
set(smlm_text_vectors_dir ${CMAKE_CURRENT_BINARY_DIR}/gen/text)
add_custom_command(
    OUTPUT ${smlm_text_vectors_dir}/smlm_text_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/text_vectors.rb
        ${smlm_text_vectors_dir}
    DEPENDS ${smlm_tables_inputs} ${smlm_root}/spec/slot/said_texts.rb
    COMMENT "Generating the text vectors of spec/slot"
    VERBATIM)
add_library(smlm_text_vectors INTERFACE
    ${smlm_text_vectors_dir}/smlm_text_vectors.h)
target_include_directories(smlm_text_vectors INTERFACE ${smlm_text_vectors_dir})
function(smlm_text_test name test)
	if(NOT TARGET ${name})
		add_executable(${name} ${test}.c)
	endif()
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/ports/readymade)
	target_compile_definitions(${name} PRIVATE ${ARGN})
	target_sources(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src/slot_report.c
	    ${PROJECT_SOURCE_DIR}/src/loader_line.c)
	if(test STREQUAL "test_text_lines")
		target_sources(${name} PRIVATE
		    ${PROJECT_SOURCE_DIR}/ports/readymade/restart.c)
		target_link_libraries(${name} PRIVATE smlm_loader_vectors
		    smlm_text_vectors)
	else()
		target_sources(${name} PRIVATE
		    ${PROJECT_SOURCE_DIR}/ports/readymade/report.c)
		target_link_libraries(${name} PRIVATE smlm_container_samples)
	endif()
	target_link_libraries(${name} PRIVATE smlm_unit smlm_run_lines smlm_tables
	    smlmicro)
endfunction()
smlm_text_test(test_text_lines test_text_lines)
smlm_text_test(test_ready_text test_ready_text)
# Their seeds.  Of the writer: a newline, and the byte of a request, that go out as they
# are; a text gone over twice; a record let go before its line has gone out; a loss at
# the end that is not said; a report without its text; one that goes on while the program
# speaks; and one that starts over because its time has come.  Of the readers: a check
# not compared, a byte that has two spellings, the rest of a line taken for one, and a
# request without its byte.
foreach(seed_case IN ITEMS
    "readymade_seed_newline|test_text_lines|test_spellings"
    "readymade_seed_request_byte|test_text_lines|test_echo"
    "readymade_seed_measured_first|test_text_lines|test_costs"
    "readymade_seed_early_release|test_ready_text|test_opened_within_a_line"
    "readymade_seed_no_count|test_ready_text|test_losses"
    "readymade_seed_text_last|test_ready_text|test_text_above_the_fault"
    "readymade_seed_endless|test_ready_text|test_without_end"
    "readymade_seed_repeat_cuts|test_ready_text|test_without_end"
    "slot_seed_check|test_text_lines|test_changed"
    "slot_seed_check|test_ready_text|test_lost_bytes"
    "slot_seed_any_spelling|test_text_lines|test_misspelled"
    "slot_seed_first_line|test_text_lines|test_begins_in_a_text"
    "loader_seed_any_echo|test_text_lines|test_echo")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 test)
	list(GET seed_case 2 case)
	string(TOUPPER "${seed}" seed_macro)
	set(name ${test}_${seed})
	smlm_text_test(${name} ${test} SMLM_${seed_macro})
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*${test}\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The seeded faults of the trace writer (src/trace_writer.c): test_trace_writer
# built over a writer compiled with one fault, which passes only if the named
# case fails on a check of test_trace_writer.c: a field stored at a narrower
# width (turn_end's credit), one stored at another offset (run's deadline),
# records written after the overflow record, an overflow record written
# as the first, and an init without the port's start of chance.
foreach(seed_case IN ITEMS "width|test_round_trip" "offset|test_round_trip"
    "chance|test_round_trip"
    "go_on|test_overflow" "first|test_overflow_first")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	string(TOUPPER "${seed}" seed_macro)
	set(name test_trace_writer_seed_${seed})
	add_executable(${name} test_trace_writer.c
	    ${PROJECT_SOURCE_DIR}/src/trace_writer.c
	    ${PROJECT_SOURCE_DIR}/src/trace_reader.c
	    ${PROJECT_SOURCE_DIR}/src/trace_text.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src
	    ${PROJECT_SOURCE_DIR}/include)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables)
	target_compile_definitions(${name} PRIVATE
	    SMLM_TRACE_WRITER_SEED_${seed_macro})
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_trace_writer\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The seeded faults of the window that a call spends its fuel through
# (src/fuel_window.h) and of its use (src/steps.h): a test over a runtime
# archive with every dispatch strategy, compiled with one fault, which passes
# only if the named case fails.  A window filled without a poll lets more than
# POLL be spent between two; a poll made for a step that the call cannot pay
# falls where its caller's next one does; a draw that drops what the window had
# left loses fuel, and one that pays the step pays it twice, a step of a
# collection or a construction too; a stop answered after the payment has fuel
# paid ahead; a draw handed the window after the payment that failed loses the
# price; a cold leg that pays again costs its step twice; a jump whose delta
# counts from its end skips an instruction; and a price checked
# twice is fuel work done twice.  The rest are
# faults of a step that pays before it reads its operands, so only the tail-call
# strategy has them: one that is not paid moves the PC, one is priced by another
# row, and one pays first though its price includes a count.  The faults of an
# element access give another element: one treats a two-byte element as one
# byte, one extends a byte's sign, and two, which only the inline access of the
# tail-call strategy has, read a vector's own entry for its array's and take an
# object of any shape.  In a sanitizer build one more reads past the
# instruction word before it is paid and one the bytes around a window, which
# AddressSanitizer reports.
set(sanitizer_seeds)
if(SMLM_SANITIZE)
	set(sanitizer_seeds "steps|reads_ahead|test_schedules|test_below_cost"
	    "steps|reads_around|test_window|test_window_section_end")
endif()
foreach(seed_case IN ITEMS
    "fuel_window|no_poll|test_schedules|test_polls_of_a_loop"
    "fuel_window|poll_too_dear|test_schedules|test_no_poll_for_a_step_too_dear"
    "fuel_window|drop_rest|test_schedules|test_no_poll_for_a_step_too_dear"
    "fuel_window|draw_pays|test_schedules|test_steps_past_a_window"
    "fuel_window|draw_pays|test_object|test_step_windows_in_operations"
    "fuel_window|stop_paid|test_schedules|test_stop_at_every_fuel"
    "fuel_window|failed_paid|test_schedules|test_boundaries_of_a_charge"
    "steps|cold_pays|test_schedules|test_boundaries_of_a_charge"
    "steps|delta_from_end|test_schedules|test_jump_of_its_own_length"
    "steps|checked_twice|test_schedules|test_fuel_work"
    "steps|pc_unpaid|test_schedules|test_below_cost"
    "steps|other_row|test_schedules|test_below_cost"
    "steps|phase_unpaid|test_schedules|test_collection_steps"
    "admission|count_ignored|test_schedules|test_below_cost"
    "object|narrow_element|test_object|test_step_element_forms"
    "object|signed_element|test_object|test_step_element_forms"
    "object|element_any_shape|test_object|test_step_element_faults"
    "steps|vector_own_form|test_object|test_step_element_forms"
    "steps|half_unsigned|test_object|test_step_moved_index"
    "steps|addend_unsigned|test_object|test_step_moved_index"
    ${sanitizer_seeds})
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 module)
	list(GET seed_case 1 seed)
	list(GET seed_case 2 test)
	list(GET seed_case 3 case)
	string(TOUPPER "${module}_seed_${seed}" seed_macro)
	set(archive smlmicro_${module}_seed_${seed})
	set(name ${test}_seed_${seed})
	if(NOT TARGET ${archive})
		smlm_runtime_archive(${archive} ${SMLM_DISPATCH_DEFINITION}
		    SMLM_EVERY_DISPATCH SMLM_${seed_macro})
	endif()
	add_executable(${name} ${test}.c support.c strategies.c)
	if(test STREQUAL test_object)
		target_sources(${name} PRIVATE shadow.c)
	endif()
	target_compile_definitions(${name} PRIVATE SMLM_EVERY_DISPATCH)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_vectors ${archive})
	add_test(NAME ${name} COMMAND ${name} ${case})
	set(failure "FAIL ${case}: .*${test}\\.c:[0-9]+")
	set(seed_env ${sanitizer_env})
	if(seed MATCHES "^reads_")
		# The report is the failure, so the process exits after it: CTest
		# takes an abort for a failed test whatever was printed.
		if(seed STREQUAL "reads_ahead")
			set(failure "AddressSanitizer: use-after-poison")
		else()
			set(failure "AddressSanitizer: heap-buffer-overflow")
		endif()
		list(TRANSFORM seed_env APPEND ":abort_on_error=0" REGEX "^ASAN_OPTIONS=")
	endif()
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "${failure}")
	if(SMLM_SANITIZE)
		target_compile_definitions(${name} PRIVATE SMLM_SANITIZED)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${seed_env}")
	endif()
endforeach()

# The engine over a double of its worker: test_run's cases again, and one
# that needs a worker which its own poll stops, with the engine's source
# compiled to call the double that test_run.c defines in place of the
# interpreter.  The engine here comes from the object, so the archive's is
# not linked.
add_library(engine_over_double OBJECT ${PROJECT_SOURCE_DIR}/src/engine.c)
target_include_directories(engine_over_double PRIVATE
    ${PROJECT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/include)
target_compile_definitions(engine_over_double PRIVATE
    smlm_interpret=smlm_worker_double)
target_link_libraries(engine_over_double PRIVATE smlm_tables)
target_compile_options(engine_over_double PRIVATE ${SMLM_FREESTANDING})
add_executable(test_run_worker_double test_run.c
    $<TARGET_OBJECTS:engine_over_double>)
target_compile_definitions(test_run_worker_double PRIVATE SMLM_WORKER_DOUBLE)
target_include_directories(test_run_worker_double PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(test_run_worker_double PRIVATE smlm_unit smlm_tables
    smlm_vectors smlm_container_samples smlm_trace_readers smlmicro)
add_test(NAME test_run_worker_double COMMAND test_run_worker_double)
if(SMLM_SANITIZE)
	set_tests_properties(test_run_worker_double PROPERTIES
	    ENVIRONMENT "${sanitizer_env}")
endif()

# The seeded faults of a turn as one call: test_turn over a runtime archive
# compiled with one fault, which passes only if the named case fails on a check
# of test_turn.c: a window wider than POLL, and an alarm armed only once the
# first call has returned.
foreach(seed_case IN ITEMS
    "FUEL_WINDOW_SEED_WIDE|test_polls_of_a_turn"
    "ENGINE_SEED_ARM_LATE|test_alarm_in_a_call")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed_macro)
	list(GET seed_case 1 case)
	string(TOLOWER "${seed_macro}" seed)
	set(name test_turn_${seed})
	smlm_runtime_archive(smlmicro_${seed} ${SMLM_DISPATCH_DEFINITION}
	    SMLM_${seed_macro})
	add_executable(${name} test_turn.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_container_samples smlm_trace_readers smlmicro_${seed})
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_turn\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The loads of the stop flag: test_turn over the engine's source and the
# interpreter's, with step functions, compiled with a count in the place of
# the flag's atomic load (stop_loads.h), which can also give it as set.  It
# passes as it is; it fails with a call's stop read again, by the engine or by
# a draw that a step function hands on after its own poll found the stop.
foreach(seed_case IN ITEMS "|"
    "SMLM_ENGINE_SEED_LOAD_AGAIN|test_one_load_a_poll"
    "SMLM_STEPS_SEED_POLL_AGAIN|test_stop_with_no_port_poll")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	set(name test_turn_loads)
	set(cases test_one_load_a_poll test_stop_with_no_port_poll)
	if(seed)
		string(TOLOWER "${seed}" suffix)
		string(REPLACE "smlm_" "_" suffix "${suffix}")
		string(APPEND name ${suffix})
		set(cases ${case})
	endif()
	add_library(${name}_sources OBJECT ${PROJECT_SOURCE_DIR}/src/engine.c
	    ${PROJECT_SOURCE_DIR}/src/interp.c)
	target_include_directories(${name}_sources PRIVATE
	    ${PROJECT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/include)
	target_link_libraries(${name}_sources PRIVATE smlm_tables)
	target_compile_definitions(${name}_sources PRIVATE
	    SMLM_DISPATCH_IS_TAIL ${SMLM_TAIL_DEFINITION} ${seed})
	target_compile_options(${name}_sources PRIVATE ${SMLM_FREESTANDING}
	    -include ${CMAKE_CURRENT_SOURCE_DIR}/stop_loads.h)
	add_executable(${name} test_turn.c $<TARGET_OBJECTS:${name}_sources>)
	target_compile_definitions(${name} PRIVATE SMLM_COUNTED_LOADS)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_container_samples smlm_trace_readers smlmicro)
	add_test(NAME ${name} COMMAND ${name} ${cases})
	if(seed)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "FAIL ${case}: .*test_turn\\.c:[0-9]+")
	endif()
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The seeded faults of the engine's trace (src/engine.c): test_run's
# test_trace_records over a runtime archive compiled with one fault, which
# passes only if that case fails on a check of test_run.c: a kind of
# decision that never reaches the trace (verdict), and a record written at
# the wrong moment (the period after the observation's admissions).
foreach(seed IN ITEMS no_verdict period_late)
	string(TOUPPER "${seed}" seed_macro)
	set(name test_run_seed_${seed})
	smlm_runtime_archive(smlmicro_seed_${seed} ${SMLM_DISPATCH_DEFINITION}
	    SMLM_ENGINE_SEED_${seed_macro})
	add_executable(${name} test_run.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_vectors smlm_container_samples smlm_trace_readers
	    smlmicro_seed_${seed})
	add_test(NAME ${name} COMMAND ${name} test_trace_records)
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL test_trace_records: .*test_run\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The counting test of an unread trace (unread_records.c): the engine with
# its call of the scheduler renamed to the test's, linked with the test's
# writer, which counts.  It passes as it is, and each seeded fault must fail
# it: a writer that is not asked for a reader (unasked), and decisions
# reported to an unread trace (report_unread).
foreach(seed_case IN ITEMS "" "unasked|SMLM_TRACE_WRITER_SEED_UNASKED"
    "report_unread|SMLM_ENGINE_SEED_REPORT_UNREAD")
	set(name test_unread_records)
	set(definitions smlm_sched_run=counted_sched_run)
	if(seed_case)
		string(REPLACE "|" ";" seed_case "${seed_case}")
		list(GET seed_case 0 seed)
		list(GET seed_case 1 seed_macro)
		string(APPEND name _seed_${seed})
		list(APPEND definitions ${seed_macro})
	endif()
	add_library(${name}_engine OBJECT ${PROJECT_SOURCE_DIR}/src/engine.c)
	target_include_directories(${name}_engine PRIVATE
	    ${PROJECT_SOURCE_DIR}/include)
	target_link_libraries(${name}_engine PRIVATE smlm_tables)
	target_compile_options(${name}_engine PRIVATE ${SMLM_FREESTANDING})
	target_compile_definitions(${name}_engine PRIVATE ${definitions}
	    ${SMLM_DISPATCH_DEFINITION} ${SMLM_TAIL_DEFINITION})
	add_executable(${name} unread_records.c
	    $<TARGET_OBJECTS:${name}_engine>)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_vectors smlm_container_samples smlmicro)
	add_test(NAME ${name} COMMAND ${name})
	if(seed_case)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "FAIL test_unread: .*unread_records\\.c:[0-9]+")
	endif()
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# Several processes of an app (test_processes.c), over an engine whose turn is
# that of the cases of spec/sched whose states its replay reads, and whose units
# of a cleanup cost what the steps of those cases do.
smlm_runtime_archive(smlmicro_short_turns ${SMLM_DISPATCH_DEFINITION}
    SMLM_ENGINE_TURN=32 SMLM_ENGINE_CLEANUP_STEP=1)
add_executable(test_processes_short_turns test_processes.c)
target_compile_definitions(test_processes_short_turns PRIVATE
    SMLM_SHORT_TURNS)
target_include_directories(test_processes_short_turns PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(test_processes_short_turns PRIVATE smlm_unit
    smlm_tables smlm_vectors smlm_sched_vectors smlm_trace_readers
    smlmicro_short_turns)
add_test(NAME test_processes_short_turns
    COMMAND test_processes_short_turns test_replay)
if(SMLM_SANITIZE)
	set_tests_properties(test_processes_short_turns PROPERTIES
	    ENVIRONMENT "${sanitizer_env}")
endif()

# The same tests over the archive whose processes collect at every collection
# point: a stop and the end of a turn at every step of those collections.
add_executable(test_processes_collects test_processes.c)
target_include_directories(test_processes_collects PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(test_processes_collects PRIVATE smlm_unit smlm_tables
    smlm_vectors smlm_trace_readers smlmicro_collects)
add_test(NAME test_processes_collects COMMAND test_processes_collects)
if(SMLM_SANITIZE)
	target_compile_definitions(test_processes_collects PRIVATE
	    SMLM_SANITIZED)
	set_tests_properties(test_processes_collects PROPERTIES
	    ENVIRONMENT "${sanitizer_env}")
endif()

# The seeded faults of several processes, each a runtime archive compiled with
# one: a block that overlaps its neighbor by a word, an end charged to another
# process, a process that goes on with another's state, a fault told without
# its place, and a refused load that keeps its blocks.  Each passes only if its case fails on a
# check of test_processes.c.
foreach(seed_case IN ITEMS
    "PROCESS_BLOCK_SEED_OVERLAP|test_layout"
    "ENGINE_SEED_OTHER_END|test_each_as_alone"
    "ENGINE_SEED_OTHER_STATE|test_each_as_alone"
    "ENGINE_SEED_FAULT_PLACE|test_each_as_alone"
    "ENGINE_SEED_KEEP_MARKS|test_refused_load")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed_macro)
	list(GET seed_case 1 case)
	string(TOLOWER "${seed_macro}" seed)
	set(name test_processes_${seed})
	smlm_runtime_archive(smlmicro_processes_${seed}
	    ${SMLM_DISPATCH_DEFINITION} SMLM_${seed_macro})
	add_executable(${name} test_processes.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_vectors smlm_trace_readers smlmicro_processes_${seed})
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_processes\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The seeded faults of a load of classes, each a runtime archive compiled with
# one: every process put in the first slot, a class's memory class not looked
# at, the empty slots of a spawned class given to the scheduler, one block fewer
# than a class has slots, and the bytes of a class kept in 32 bits.  Each passes
# only if its case fails on a check of its test program.
foreach(seed_case IN ITEMS
    "LOADER_SEED_ONE_SLOT|test_run|test_several_classes"
    "LOADER_SEED_MEMORY_IGNORED|test_run|test_classes_of_slots"
    "LOADER_SEED_EMPTY_READY|test_run|test_classes_of_slots"
    "PROCESS_BLOCK_SEED_SLOT_SHORT|test_run|test_classes_of_slots"
    "PROCESS_BLOCK_SEED_WRAP|test_load|test_slots_times_block")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed_macro)
	list(GET seed_case 1 program)
	list(GET seed_case 2 case)
	string(TOLOWER "${seed_macro}" seed)
	set(name ${program}_${seed})
	list(APPEND class_seed_tests ${name})
	smlm_runtime_archive(smlmicro_classes_${seed}
	    ${SMLM_DISPATCH_DEFINITION} SMLM_${seed_macro})
	add_executable(${name} ${program}.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_vectors smlm_container_samples smlm_trace_readers
	    smlmicro_classes_${seed})
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*${program}\\.c:[0-9]+")
endforeach()

# An image whose bytes change inside a load (changed_classes.c): the loader
# with its calls of admission and of the judgment of the quotas renamed to the
# test's, which change the class table and the needs, and of the layout of an app
# to one that counts them.  It passes as it is, and a
# case of it fails without each of the loader's bounds on the second walk.
foreach(seed_case IN ITEMS "|"
    "SMLM_LOADER_SEED_UNBOUNDED_NORMAL|test_grown_class"
    "SMLM_LOADER_SEED_UNBOUNDED_FAST|test_grown_fast_class"
    "SMLM_LOADER_SEED_UNBOUNDED_SLOTS|test_split_class"
    "SMLM_LOADER_SEED_UNBOUNDED_REGISTRATIONS|test_grown_registrations"
    "SMLM_LOADER_SEED_LIMIT_CHANGES|test_grown_limit"
    "SMLM_LOADER_SEED_UNBOUNDED_TIMERS|test_grown_timers"
    "SMLM_LOADER_SEED_UNBOUNDED_RESTARTS|test_grown_history"
    "SMLM_LOADER_SEED_MARKS_ABSENT|test_changed_policy"
    "SMLM_LOADER_SEED_DEVICE_OF_TWO_SLOTS|test_changed_holders"
    "SMLM_LOADER_SEED_SETTING_TRUSTED|test_changed_settings"
    "SMLM_BOUND_SEED_BINDING_SERVES_TWO|test_needs_alike")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed)
	list(GET seed_case 1 case)
	set(name test_changed_classes)
	if(seed)
		string(REPLACE "SMLM_LOADER_" "_" suffix "${seed}")
		string(TOLOWER "${suffix}" suffix)
		string(APPEND name ${suffix})
	endif()
	list(APPEND class_seed_tests ${name})
	add_library(${name}_loader OBJECT ${PROJECT_SOURCE_DIR}/src/loader.c
	    ${PROJECT_SOURCE_DIR}/src/bound.c)
	target_include_directories(${name}_loader PRIVATE
	    ${PROJECT_SOURCE_DIR}/include)
	target_link_libraries(${name}_loader PRIVATE smlm_tables)
	target_compile_options(${name}_loader PRIVATE ${SMLM_FREESTANDING})
	target_compile_definitions(${name}_loader PRIVATE
	    smlm_admit=meddling_admit
	    smlm_quotas_stated=meddling_quotas_stated
	    smlm_kind_identified=meddling_kind_identified
	    smlm_app_layout=counted_app_layout ${seed})
	add_executable(${name} changed_classes.c
	    $<TARGET_OBJECTS:${name}_loader>)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_container_samples smlmicro)
	add_test(NAME ${name} COMMAND ${name} ${case})
	if(seed)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "FAIL ${case}: .*changed_classes\\.c:[0-9]+")
	endif()
endforeach()
if(SMLM_SANITIZE)
	set_tests_properties(${class_seed_tests} PROPERTIES
	    ENVIRONMENT "${sanitizer_env}")
endif()

# The processes of an app as they reach each other (test_messages.c): over each
# dispatch strategy, and over an archive whose processes collect at every
# collection point; then the seeded faults, each a runtime archive compiled with
# one, which passes only if its case fails on a check of the test: a service
# found at its class's place; a generation that an end keeps, registrations that
# it leaves, and a generation that no lookup compares; a value walked by the
# table of another mailbox; a receiver that no send wakes; a record published
# without its last byte; a send priced by its message; and a receive whose
# origin may lie past the frame.
set(message_variants "switch|SMLM_DISPATCH_IS_SWITCH"
    "goto|SMLM_DISPATCH_IS_GOTO"
    "goto_in_ram|SMLM_DISPATCH_IS_GOTO|SMLM_LOOP_IN_RAM"
    "tail|SMLM_DISPATCH_IS_TAIL"
    "collects|SMLM_STRESS_COLLECT")
set(message_seeds "LOADER_SEED_SERVICE_BY_CLASS|test_addresses"
    "PEERS_SEED_GENERATION_KEPT|test_end_of_a_slot"
    "PEERS_SEED_ANY_GENERATION|test_closed"
    "PEERS_SEED_ANY_DESCRIPTOR|test_faults"
    "PEERS_SEED_NO_WAKE|test_ping_pong"
    "PEERS_SEED_PUBLISHED_EARLY|test_ping_pong"
    "STEPS_SEED_SEND_BY_CONTENT|test_faults"
    "ADMISSION_SEED_NO_ORIGIN|test_origin_in_frame")
foreach(row IN LISTS message_variants message_seeds)
	string(REPLACE "|" ";" row "${row}")
	list(GET row 0 seed_macro)
	list(GET row 1 case)
	string(TOLOWER "${seed_macro}" suffix)
	set(name test_messages_${suffix})
	if(seed_macro MATCHES "_SEED_")
		set(definitions ${SMLM_DISPATCH_DEFINITION} SMLM_${seed_macro})
	else()
		list(SUBLIST row 1 -1 definitions)
		set(case)
	endif()
	set(archive smlmicro_collects)
	if(NOT suffix STREQUAL collects)
		set(archive smlmicro_messages_${suffix})
		smlm_runtime_archive(${archive} ${definitions})
	endif()
	add_executable(${name} test_messages.c)
	target_compile_definitions(${name} PRIVATE ${definitions})
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_container_samples ${archive})
	add_test(NAME ${name} COMMAND ${name} ${case})
	if(case)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "FAIL ${case}: .*test_messages\\.c:[0-9]+")
	endif()
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# Sends and receives of several steps (test_long_sends.c, test_long_receives.c):
# over the archives of test_messages, one for each dispatch strategy and one
# whose processes collect at every collection point; and the seeded faults, each
# a runtime archive compiled with one, which passes only if its case fails on a
# check of the test.  Of a send: a receiver found in the first step for all;
# room of the ring taken before the commit; a full ring that decides in the
# first step; and a record published before its walk has ended.  Of a receive: a
# record that leaves the ring with the first step; a delivery that hands over
# the first firing alone; a deadline that outlives the wait; and objects made
# over those of the steps before.
set(long_archives
    "switch|smlmicro_messages_switch|SMLM_DISPATCH_IS_SWITCH"
    "goto|smlmicro_messages_goto|SMLM_DISPATCH_IS_GOTO"
    "tail|smlmicro_messages_tail|SMLM_DISPATCH_IS_TAIL"
    "collects|smlmicro_collects|SMLM_STRESS_COLLECT")
set(long_sends_variants ${long_archives}
    "PEERS_SEED_FOUND_ONCE|test_receiver_ends"
    "PEERS_SEED_ROOM_RESERVED|test_second_sender"
    "PEERS_SEED_FULL_FIRST|test_ring_changes"
    "PEERS_SEED_PUBLISHED_FIRST|test_nothing_before_the_end")
set(long_receives_variants ${long_archives}
    "PEERS_SEED_REMOVED_FIRST|test_nothing_before_the_end"
    "PEERS_SEED_TAKES_ONE_FIRING|test_fires_again"
    "PEERS_SEED_TAKEN_STAYS_ARMED|test_deadline_passes"
    "DECODE_SEED_ROOM_FORGOTTEN|test_nothing_before_the_end")
foreach(program IN ITEMS long_sends long_receives)
foreach(row IN LISTS ${program}_variants)
	string(REPLACE "|" ";" row "${row}")
	list(GET row 0 suffix)
	set(case)
	if(suffix MATCHES "_SEED_")
		set(definitions ${SMLM_DISPATCH_DEFINITION} SMLM_${suffix})
		list(GET row 1 case)
		string(TOLOWER "${suffix}" suffix)
		set(archive smlmicro_${program}_${suffix})
		smlm_runtime_archive(${archive} ${definitions})
	else()
		list(GET row 1 archive)
		list(GET row 2 definitions)
	endif()
	set(name test_${program}_${suffix})
	add_executable(${name} test_${program}.c)
	target_compile_definitions(${name} PRIVATE ${definitions})
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_container_samples ${archive})
	add_test(NAME ${name} COMMAND ${name} ${case})
	if(case)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "FAIL ${case}: .*test_${program}\\.c:[0-9]+")
	endif()
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()
endforeach()

# A receive with a deadline (test_deadlines.c): over the archives of
# test_messages, one for each dispatch strategy and one whose processes collect at
# every collection point; over a runtime that counts the work on the due times;
# and the seeded faults, each a runtime archive compiled with one, which passes
# only if each of its cases fails on a check of the test: an entry that stays
# armed after a message was taken, which leaves a wake time and wakes the next
# wait; a wait at an instant that has come; a duration rounded down; a timeout
# that leaves the outcome's slot; a receive whose last word may lie past the
# frame; and a sleep that a message ends, that ends at its instant, or during
# which a message is lost.
#
# The timers of a process (test_own_timers.c) run over the same archives, with
# faults of their own: a canceled timer whose entry stays; a period that starts
# where the last one was served; a firing that wakes nobody; the entry of an
# ended process that comes due again; and a receive that waits at a canceled
# marker, or that leaves it in the ring.
#
# So do reply targets (test_replies.c), with these: a serial that comes round,
# or that a restart begins again; a target that a timeout leaves open, and a
# timer that it ends; an answer whose owner sleeps on; an owner's end that
# decides before the walk; and an address that answers a later target, a timer in
# its target's place, or a target again.
set(deadline_variants "switch|smlmicro_messages_switch|SMLM_DISPATCH_IS_SWITCH"
    "goto|smlmicro_messages_goto|SMLM_DISPATCH_IS_GOTO"
    "tail|smlmicro_messages_tail|SMLM_DISPATCH_IS_TAIL"
    "collects|smlmicro_collects|SMLM_STRESS_COLLECT"
    "counted|smlmicro_timers_counted|SMLM_TIMERS_COUNTED")
set(deadline_seeds
    "PEERS_SEED_TAKEN_STAYS_ARMED|test_taken_disarms|test_next_wait"
    "PEERS_SEED_ARMED_WHEN_PAST|test_receive_table"
    "PEERS_SEED_MESSAGE_ENDS_SLEEP|test_messages_during_sleep"
    "PEERS_SEED_SLEEP_ENDS_AT_INSTANT|test_sleep_table|test_pause_not_early"
    "PEERS_SEED_SLEEP_LOSES_MESSAGE|test_messages_during_sleep"
    "TICKS_SEED_ROUNDED_DOWN|test_instants"
    "PEERS_SEED_OUTCOME_UNWRITTEN|test_receive_table"
    "ADMISSION_SEED_NO_OUTCOME|test_outcome_in_frame")
set(own_timer_seeds
    "PEERS_SEED_CANCELED_STAYS_ARMED|test_random"
    "TICKS_SEED_FROM_SERVICE|test_late|test_random"
    "PEERS_SEED_FIRING_WAKES_NOBODY|test_once|test_accounts"
    "PEERS_SEED_NO_SENDER|test_sender"
    "PEERS_SEED_DEAD_WAITS|test_canceled_marker|test_random"
    "REGISTRATIONS_SEED_CANCELED_LIVE|test_canceled_marker|test_random"
    "REGISTRATIONS_SEED_DEAD_STAYS|test_random")
set(reply_seeds
    "PEERS_SEED_SERIAL_WRAPS|test_quota"
    "PEERS_SEED_SERIAL_AFRESH|test_restart"
    "PEERS_SEED_TIMEOUT_LEAVES_TARGET|test_late|test_request"
    "PEERS_SEED_REPLY_WAKES_NOBODY|test_wakes"
    "PEERS_SEED_CLOSED_FIRST|test_owner_ended"
    "REGISTRATIONS_SEED_CLOSES_ANY|test_timeout_names"
    "REGISTRATIONS_SEED_ANY_SERIAL|test_late|test_forged"
    "REGISTRATIONS_SEED_ANY_KIND|test_late"
    "REGISTRATIONS_SEED_ANSWERED_WAITS|test_once")
# And so does the end of a process (test_ends.c), with a fault for each thing that
# its cleanup clears, counts or pays for: a registration, a due time, the ring
# or the heap that stays for the next process; discards that nobody counts, and a
# canceled firing that counts; a cleanup that no poll divides; a
# reply that reaches the ended process; an entry of it that comes due again; a
# unit that empties a ring of any length; a cleanup that is one unit whatever it
# does; and one that another app pays for.  Of the halt of an app: a process
# that is still reached; a halt that waits until its app has fuel; one that
# another app pays for; a second stop that visits every slot again; visits
# without a poll between; the deadline of a receive that outlives its process;
# and the instant of a sleep that does so where the process has no mailbox.
set(end_seeds
    "PEERS_SEED_REGISTRATIONS_STAY|test_next_begins_clean"
    "PEERS_SEED_TIMERS_STAY|test_next_begins_clean"
    "PEERS_SEED_RING_STAYS|test_next_begins_clean|test_units"
    "PEERS_SEED_HEAP_STAYS|test_next_begins_clean"
    "PEERS_SEED_DISCARDS_UNCOUNTED|test_next_begins_clean|test_units"
    "PEERS_SEED_GENERATION_KEPT|test_next_begins_clean"
    "PEERS_SEED_ENDED_ANSWERED|test_nothing_reaches"
    "PEERS_SEED_ENDED_REPEATS|test_nothing_reaches"
    "PEERS_SEED_RING_AT_ONCE|test_units"
    "REGISTRATIONS_SEED_DEAD_COUNTED|test_counts"
    "ENGINE_SEED_CLEANUP_UNPOLLED|test_stop_between_units"
    "ENGINE_SEED_CLEANUP_UNPAID|test_units"
    "ENGINE_SEED_CLEANUP_OTHER_APP|test_units"
    "PEERS_SEED_HALTED_REACHED|test_halt"
    "ENGINE_SEED_HALT_WAITS_FOR_FUEL|test_halt_without_fuel"
    "ENGINE_SEED_HALT_ACCOUNT|test_halt"
    "ENGINE_SEED_HALT_AGAIN|test_halt|test_stop_before_start"
    "ENGINE_SEED_RESETS_UNPOLLED|test_stop_between_visits"
    "ENGINE_SEED_DEADLINE_LEFT|test_halt|test_sleepers_ended"
    "ENGINE_SEED_SLEEP_LEFT|test_sleepers_ended")
# And what processes draw (test_chance.c), with these: a constant of the method
# that is another; a start that the engine does not hear; a count that the
# processes of an app share; a name without its generation; a count that the
# next process of a slot goes on with; and a trace whose init leaves the start out.
set(chance_seeds
    "CHANCE_SEED_ANOTHER_TURN|test_vectors"
    "ENGINE_SEED_CHANCE_UNHEARD|test_start"
    "PEERS_SEED_DRAWS_SHARED|test_apart"
    "PEERS_SEED_DRAWS_BY_SLOT|test_next_process"
    "PEERS_SEED_DRAWS_GO_ON|test_next_process"
    "TRACE_WRITER_SEED_CHANCE|test_replay")
function(smlm_deadline_test name source archive definition)
	add_executable(${name} ${source}.c)
	target_compile_definitions(${name} PRIVATE ${definition})
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_vectors smlm_timer_vectors smlm_chance_vectors
	    smlm_container_samples smlm_trace_readers ${archive})
	if(source STREQUAL test_scoped_ends)
		target_link_libraries(${name} PRIVATE smlm_device_traces
		    smlm_bus)
	endif()
endfunction()
function(smlm_deadline_case name source program case)
	add_test(NAME ${name} COMMAND ${program} ${case})
	if(case)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "FAIL ${case}: .*(${source}\\.c|timed_programs\\.h):[0-9]+")
	endif()
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endfunction()
foreach(row IN LISTS deadline_variants)
	string(REPLACE "|" ";" row "${row}")
	list(POP_FRONT row suffix archive definition)
	foreach(source IN ITEMS test_deadlines test_own_timers test_replies
	    test_ends test_restarts test_spawns test_monitors test_text_queue
	    test_chance)
		smlm_deadline_test(${source}_${suffix} ${source} ${archive}
		    ${definition})
		smlm_deadline_case(${source}_${suffix} ${source}
		    ${source}_${suffix} "")
	endforeach()
endforeach()
function(smlm_deadline_seeds source)
	foreach(row IN LISTS ARGN)
		string(REPLACE "|" ";" row "${row}")
		list(POP_FRONT row seed_macro)
		string(TOLOWER "${seed_macro}" seed)
		smlm_runtime_archive(smlmicro_${source}_${seed}
		    ${SMLM_DISPATCH_DEFINITION} SMLM_${seed_macro})
		smlm_deadline_test(${source}_${seed} ${source}
		    smlmicro_${source}_${seed} SMLM_${seed_macro})
		foreach(case IN LISTS row)
			smlm_deadline_case(${source}_${seed}_${case} ${source}
			    ${source}_${seed} ${case})
		endforeach()
	endforeach()
endfunction()
smlm_deadline_seeds(test_deadlines ${deadline_seeds})
smlm_deadline_seeds(test_chance ${chance_seeds})

# The watches of devices (test_watches.c) run over an archive that calls the
# test between the steps of an observation, with these faults: a flag that is
# cleared without having been seen; a count in the flag's place; the first
# device always first; a watch that owes nothing when it is set, that stays when
# it is canceled, that needs a slot beside the first's, or whose word is looked
# up in the engine's record; a source that stays ready with nothing owed; a host
# that sleeps on a delivery the cap left over; and a period with room for its
# work that is counted as an overrun.
set(watch_seeds
    "PEERS_SEED_WATCHES_STAY_READY|test_ended_while_owed"
    "ENGINE_SEED_OWED_WAKES_NOBODY|test_overruns"
    "ENGINE_SEED_OVERRUN_OF_ANY_PERIOD|test_overrun_of_no_cap"
    "WATCHES_SEED_CLEARED_UNSEEN|test_acts_at_every_point|test_handler_at_every_step"
    "WATCHES_SEED_FLAG_COUNTS|test_two_handlers|test_costs"
    "WATCHES_SEED_FIRST_ALWAYS|test_order"
    "PEERS_SEED_WATCH_OWES_NOTHING|test_acts_at_every_point|test_model_traces"
    "PEERS_SEED_WATCH_STAYS|test_canceled"
    "PEERS_SEED_WATCH_IN_TABLE|test_word_of_no_device"
    "REGISTRATIONS_SEED_WATCH_BESIDE|test_second_watch")
function(smlm_watch_test name)
	smlm_runtime_archive(smlmicro_${name} ${SMLM_DISPATCH_DEFINITION}
	    SMLM_WATCHES_INTERRUPTED ${ARGN})
	add_executable(${name} test_watches.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_container_samples smlm_watch_traces smlmicro_${name})
endfunction()
smlm_watch_test(test_watches)
smlm_deadline_case(test_watches test_watches test_watches "")
foreach(row IN LISTS watch_seeds)
	string(REPLACE "|" ";" row "${row}")
	list(POP_FRONT row seed_macro)
	string(TOLOWER "test_watches_${seed_macro}" name)
	smlm_watch_test(${name} SMLM_${seed_macro})
	foreach(case IN LISTS row)
		smlm_deadline_case(${name}_${case} test_watches ${name} ${case})
	endforeach()
endforeach()
smlm_deadline_seeds(test_own_timers ${own_timer_seeds})
smlm_deadline_seeds(test_replies ${reply_seeds})
smlm_deadline_seeds(test_ends ${end_seeds})
# And so do the spawns of processes (test_spawns.c): a slot in its cleanup that is
# none; one that two spawns take; one that a spawn keeps after its process has
# ended; one whose generations are spent; a lower one that a spawn changes to; a
# slot looked for before the size of the argument; a descriptor that is not the
# class's; an argument left out of the ring, or left behind in the spawner; a wait
# that keeps the turn, or that pays for a walk; an argument that a load does
# not hold to the entry's frame; a fault that a later end in its slot hides; the
# argument of a refused spawn in a ring; and a process that runs though its heap has
# no room for its argument.
set(spawn_seeds
    "PEERS_SEED_NO_SLOT_IN_CLEANUP|test_lowest_slot"
    "SPAWNS_SEED_TAKEN_TWICE|test_spawn"
    "PEERS_SEED_SLOT_KEPT|test_halted|test_app_restarts_in_wait"
    "PEERS_SEED_GENERATION_KEPT|test_lowest_slot"
    "PEERS_SEED_RETIRED_TAKEN|test_retired"
    "PEERS_SEED_LOOKS_ANEW|test_slot_kept"
    "PEERS_SEED_SLOT_BEFORE_SIZE|test_too_large"
    "PEERS_SEED_ANY_ARGUMENT|test_refused"
    "PEERS_SEED_ARGUMENT_LEFT_OUT|test_spawn"
    "PEERS_SEED_PACKED_STAYS|test_argument_after_wait"
    "STEPS_SEED_WAIT_KEEPS_TURN|test_lowest_slot"
    "STEPS_SEED_WAIT_AT_FULL_PRICE|test_lowest_slot"
    "ADMISSION_SEED_ARGUMENT_UNCOUNTED|test_argument_past_frame"
    "PEERS_SEED_FAULT_UNCOUNTED|test_faults_counted"
    "PEERS_SEED_REFUSED_IN_RING|test_refused_leaves_rings"
    "PEERS_SEED_BEGINS_WITHOUT_ROOM|test_no_room")
smlm_deadline_seeds(test_spawns ${spawn_seeds})
# The heap that a load gives the classes that share one (test_given_heap.c), over
# the archive whose blocks are larger, and with these faults: one that ends a word
# short of the most that fits; one that fits only without the load's working
# memory, which the reservation then refuses; one below the least heap; a share
# too large for any block that refuses the app; a stated heap that gets the given
# one; processes started at the share; and a refused load that keeps its blocks.
smlm_deadline_test(test_given_heap_collects test_given_heap smlmicro_collects
    SMLM_STRESS_COLLECT)
smlm_deadline_case(test_given_heap_collects test_given_heap
    test_given_heap_collects "")
smlm_deadline_seeds(test_given_heap
    "LOADER_SEED_HEAP_WORD_SHORT|test_every_room"
    "LOADER_SEED_WORKING_MEMORY_LEFT_OUT|test_every_room"
    "LOADER_SEED_NO_LEAST_HEAP|test_every_room"
    "LOADER_SEED_HUGE_SHARE_REFUSED|test_huge_share"
    "LOADER_SEED_STATED_HEAP_CHANGED|test_every_room"
    "LOADER_SEED_SHARE_READ_AGAIN|test_every_room"
    "ENGINE_SEED_KEEP_MARKS|test_same_after_refusals")
# And so do monitors (test_monitors.c): one that waits for an end that is past, or
# for a process that has yet to begin; one that the cleanup tells again; any end
# that tells every monitor; a watcher that sleeps through the end; one that has
# ended and is told; a search that stops short; a unit of it that visits one
# process, or wakes another than the watcher; and one that a cancellation leaves.
set(monitor_seeds
    "PEERS_SEED_LATE_MONITOR_WAITS|test_after_end|test_no_later_process"
    "REGISTRATIONS_SEED_TOLD_AGAIN|test_after_end"
    "REGISTRATIONS_SEED_ANY_END|test_each_its_own"
    "PEERS_SEED_TOLD_WAKES_NOBODY|test_told"
    "PEERS_SEED_ENDED_WATCHER_TOLD|test_watcher_ends_first"
    "PEERS_SEED_FIRST_WATCHES_ONLY|test_told|test_units"
    "PEERS_SEED_FIRST_WATCHER_ONLY|test_later_watchers"
    "PEERS_SEED_FIRST_SLOT_WOKEN|test_later_watchers"
    "PEERS_SEED_REGISTRATIONS_STAY|test_app_restarts"
    "REGISTRATIONS_SEED_CANCELED_LIVE|test_canceled")
smlm_deadline_seeds(test_monitors ${monitor_seeds})
# What processes say (test_text_queue.c), with these faults: a record a byte short,
# or under the first slot whoever spoke; a text copied twice; a refused one that is
# not counted; a view judged only where the queue is empty; a price that depends on
# what the queue holds; a cut inside a character; a loss at the end that nobody is
# told of; a release of what was not shown; a queue for a program that says
# nothing; and one for more speakers than a record can name.
smlm_deadline_seeds(test_text_queue
    "TEXT_SEED_BYTE_SHORT|test_records"
    "TEXT_SEED_FIRST_SPEAKS|test_records"
    "TEXT_SEED_COPIED_TWICE|test_costs"
    "TEXT_SEED_REFUSED_UNCOUNTED|test_same_run"
    "TEXT_SEED_VIEW_BEHIND_ROOM|test_views"
    "STEPS_SEED_SAID_FREE_WHEN_FULL|test_same_run"
    "TEXT_SEED_CUT_ANYWHERE|test_cut"
    "TEXT_SEED_COUNT_UNSAID|test_same_run|test_release"
    "TEXT_SEED_RELEASED_UNSHOWN|test_release"
    "LOADER_SEED_QUEUE_FOR_ALL|test_silent"
    "LOADER_SEED_ANY_SPEAKER|test_speakers")
# And so do restarts (test_restarts.c): a wait that does not grow; a history that a
# restart clears, or that runs by the clock; a slot without identities that waits;
# a stack that keeps what the last process computed; callers of a fault that a
# later one is told with, that the clearing loses, or that one unit of it writes
# over; and a wait that a halt
# passes, or whose due time it leaves; a process's wait in its place, and it in
# that of a process's wait; and a clearing that no poll divides.  Of the restart
# of an app: one that a spent app or a slot that its halt retires does not prevent;
# one that a stop leaves pending; a wait that starts before the last cleanup; and
# one that is charged to every slot.
set(restart_seeds
    "RESTARTS_SEED_WAIT_CONSTANT|test_comes_back"
    "RESTARTS_SEED_HISTORY_CLEARED|test_comes_back|test_window"
    "RESTARTS_SEED_WALL_CLOCK|test_comes_back"
    "RESTARTS_SEED_RETIRED_BEGINS|test_retired"
    "PEERS_SEED_STACK_STAYS|test_begins_clean"
    "CALLERS_SEED_COUNTED_ANEW|test_callers_stay"
    "PEERS_SEED_CALLERS_STAY|test_callers_stay"
    "PEERS_SEED_CALLERS_CLEARED|test_callers_stay"
    "PEERS_SEED_TIMERS_STAY|test_begins_clean"
    "PEERS_SEED_GENERATION_KEPT|test_begins_clean"
    "PEERS_SEED_WAIT_STAYS|test_halt_cancels"
    "PEERS_SEED_DEADLINE_LAST|test_deadline|test_sleeps_and_restarts"
    "PEERS_SEED_RESTART_IN_WAIT|test_sleeps_and_restarts|test_due_together"
    "ENGINE_SEED_CLEARING_UNPOLLED|test_stop_while_clearing"
    "ENGINE_SEED_HALT_PASSES_WAITING|test_halt_cancels|test_app_restart_cancels_waits"
    "RESTARTS_SEED_SPENT_APP_BEGINS|test_app_retired"
    "ENGINE_SEED_LOST_BEGINS|test_app_retired"
    "ENGINE_SEED_STOP_KEEPS_RESTART|test_stop_cancels_app_restart"
    "ENGINE_SEED_WAIT_FROM_FIRST_EMPTY|test_app_comes_back"
    "ENGINE_SEED_CHARGED_TO_ALL|test_app_restart_cancels_waits")
smlm_deadline_seeds(test_restarts ${restart_seeds})

# Calls on devices (test_devices.c): over the archives of test_messages, one for
# each dispatch strategy; and the seeded faults, each a runtime archive compiled
# with one, which passes only if each of its cases fails on a check of the test:
# a word trusted to be of its need's kind or to be one of the devices; an entry
# bound that the firmware uses, and one with an end policy that is its kind's
# alone; every entry reset when an engine is given up; a printed name taken for a
# longer one that it begins; the
# driver's part unpaid; the device words left unwritten; a span of an operation
# or of the device words that may pass the frame; one device in two apps or in
# two classes; and of the resets that a holder's end owes, one for all of its
# devices, those of the app's first holder alone, those left owed at a return
# forgotten, all in one call without a poll, the fuel taken from the app's turn,
# and the fuel in the account of other work; and where several holders have
# ended, an end that forgets what the others owe, one that goes ahead of them,
# and a reset started twice; and of the scoped calls, the three instructions let
# stand apart, a branch let in among them, a count below zero, a driver asked for
# a scope that has no room, and a LEAVE that closes a scope.
set(device_seeds
    "STEPS_SEED_DEVICE_OF_ANY_KIND|test_bad_words|test_scoped_words"
    "PEERS_SEED_ANY_DEVICE|test_bad_words"
    "STEPS_SEED_DRIVER_UNPAID|test_calls|test_bad_words|test_price_and_copies"
    "STEPS_SEED_DEVICE_WRITES_ALL|test_calls"
    "INTERP_SEED_DEVICES_UNWRITTEN|test_first_frame|test_calls"
    "ADMISSION_SEED_NO_OPERATION_SPAN|test_specified"
    "ADMISSION_SEED_ANY_FORM|test_specified"
    "ADMISSION_SEED_SCOPE_APART|test_specified"
    "ADMISSION_SEED_SCOPE_ENTERED|test_specified"
    "STEPS_SEED_COUNT_SIGNED|test_scoped_counts"
    "STEPS_SEED_ASKED_WITHOUT_ROOM|test_scoped_marks"
    "OBJECT_SEED_LEAVE_OF_SCOPE|test_scoped_marks"
    "ADMISSION_SEED_ANY_ARGUMENTS|test_needs_refused"
    "BOUND_SEED_PLACE_OF_TWO|test_bindings"
    "BOUND_SEED_FIRMWARE_UNIT|test_bindings"
    "ENGINE_SEED_RESET_OF_EVERY_ENTRY|test_held_alone"
    "DEVICES_SEED_NAME_BEGINS|test_tables_whole"
    "DEVICES_SEED_END_OF_KIND|test_bindings"
    "DEVICES_SEED_BETWEEN_RANGES|test_ranges"
    "ENGINE_SEED_ONE_RESET|test_end_without_fuel|test_restarts|test_many_devices"
    "ENGINE_SEED_RESET_OF_FIRST_HOLDER|test_restarts|test_busy_after_reset"
    "ENGINE_SEED_RESETS_DROPPED|test_end_without_fuel|test_books_unmoved"
    "ENGINE_SEED_END_FORGOTTEN|test_resets_of_a_halt"
    "ENGINE_SEED_END_IN_FRONT|test_resets_of_a_halt"
    "ENGINE_SEED_RESET_TWICE|test_resets_of_a_halt"
    "ENGINE_SEED_RESETS_UNPOLLED|test_stop_between_resets"
    "SCHED_SEED_MAND_CREDIT|test_books_unmoved"
    "ENGINE_SEED_RESET_ACCOUNT|test_end_without_fuel|test_restarts")
foreach(strategy IN ITEMS switch goto tail)
	string(TOUPPER "${strategy}" definition)
	smlm_deadline_test(test_devices_${strategy} test_devices
	    smlmicro_messages_${strategy} SMLM_DISPATCH_IS_${definition})
	smlm_deadline_case(test_devices_${strategy} test_devices
	    test_devices_${strategy} "")
endforeach()
smlm_deadline_seeds(test_devices ${device_seeds})

# What a process reads of lent bytes (test_lent.c) and writes into lent room
# (test_fills.c): over the archives of
# test_deadlines but the one that counts the work on timers.  The seeded faults:
# a descriptor that outlives its scope; every loan read as the first device's; a
# copy that the engine makes; and more bytes let through than the interface
# allows.  Of a fill: an append past the room; a seal of a value that is not
# complete; a writer that outlives its scope; one number for every writer; every
# writer writing the first device's room; the driver told of all the room, or of a
# fill whose callback failed; a second loan that moves the first; and a driver
# asked where no scope can be opened.
set(lent_seeds
    "OBJECT_SEED_LOAN_OUTLIVES|test_kept"
    "OBJECT_SEED_LENT_BY_FIRST|test_nested|test_kept"
    "PEERS_SEED_LENT_COPIED|test_copies_nothing"
    "STEPS_SEED_LENT_UNBOUNDED|test_lent_bounds")
set(fill_seeds
    "OBJECT_SEED_APPEND_PAST|test_fill_counts"
    "OBJECT_SEED_SEAL_SHORT|test_fill_abandoned"
    "OBJECT_SEED_WRITER_OUTLIVES|test_fill_names"
    "OBJECT_SEED_WRITER_RENAMED|test_fill_names|test_fill_nested"
    "OBJECT_SEED_ROOM_OF_FIRST|test_fill_names|test_fill_nested"
    "PEERS_SEED_LENT_COPIED|test_fill_copies_nothing"
    "STEPS_SEED_FILL_WHOLE|test_fill_counts"
    "STEPS_SEED_DISPOSITION_UNREAD|test_fill_discards"
    "STEPS_SEED_SECOND_LOAN|test_second_loan"
    "STEPS_SEED_ASKED_WITHOUT_ROOM|test_fill_unopened")
set(lent_variants ${deadline_variants})
list(FILTER lent_variants EXCLUDE REGEX "^counted")
foreach(row IN LISTS lent_variants)
	string(REPLACE "|" ";" row "${row}")
	list(POP_FRONT row suffix archive definition)
	foreach(test IN ITEMS test_lent test_fills)
		smlm_deadline_test(${test}_${suffix} ${test} ${archive}
		    ${definition})
		smlm_deadline_case(${test}_${suffix} ${test} ${test}_${suffix}
		    "")
	endforeach()
endforeach()
smlm_deadline_seeds(test_lent ${lent_seeds})
smlm_deadline_seeds(test_fills ${fill_seeds})

# The ends of a holder inside its scoped calls (test_scoped_ends.c), and the
# seeded faults: a driver called for each mark of an ended process beside the
# resets; its marks left to the process that begins in its place; a device that
# has never lent not reset, by the engine or in its place; a mark that a region
# takes and that is still a closed scope's; and a collection that visits nothing
# in the scratch, or only what lies in the innermost scope; and the storage of a
# place that is given to another use at its holder's end.
set(scoped_end_seeds
    "ENGINE_SEED_CALL_FOR_EACH_MARK|test_faults_at_each_question|test_model_traces"
    "INTERP_SEED_MARKS_KEPT|test_faults_at_each_question"
    "ENGINE_SEED_RESET_OF_LENDERS|test_faults_at_each_question|test_stopped_at_each_unit|test_given_up_at_each_unit"
    "OBJECT_SEED_SCOPE_REMEMBERED|test_faults_at_each_question"
    "OBJECT_SEED_NO_SCRATCH_WALK|test_faults_at_each_question"
    "OBJECT_SEED_INNERMOST_ONLY|test_faults_at_each_question"
    "ENGINE_SEED_PLACE_GIVEN_BACK|test_ends_at_each_byte")
smlm_deadline_seeds(test_scoped_ends ${scoped_end_seeds})

# The seeded faults of the bus that clients share (ports/bus/bus.c), each of which
# passes only if the named case fails: room lent while the hardware is not quiet; a
# reset that leaves a lent span lent; an expiry that answers whatever it finds; the
# client of the lowest part first; a waiting client that its reset leaves in the
# queue; one at the hardware that leaves it at its timeout, before the report; one
# that the bus still knows behind its report; and a turn that ends with the answer's
# bound alone.  Those that fail the model's executions too are planted there as
# well.  Two more are planted in test_bus_finish.c itself: a controller whose abort
# cuts a transfer that would end by itself, and a holder's end that leaves its
# waiting exchange in line.
foreach(row IN ITEMS "QUIET_UNTESTED|test_scoped_ends|test_model_traces"
    "SPAN_OVER_RESET|test_scoped_ends|test_model_traces"
    "EXPIRY_TRUSTED|test_scoped_ends|test_model_traces"
    "LOWEST_FIRST|test_scoped_ends|test_model_traces"
    "KEPT_BEHIND_REPORT|test_scoped_ends|test_given_up_on_the_wire"
    "QUIET_UNTESTED|test_bus|test_openings"
    "SPAN_OVER_RESET|test_bus|test_reset"
    "EXPIRY_TRUSTED|test_bus|test_steps" "LOWEST_FIRST|test_bus|test_turns"
    "WAITING_STAYS|test_bus|test_queue" "GONE_AT_TIMEOUT|test_bus|test_queue"
    "TURN_UNBOUNDED|test_bus|test_silent_part"
    "QUIET_UNTESTED|test_bus_finish|test_end_on_the_wire"
    "ABORT_CUTS|test_bus_finish|test_end_on_the_wire"
    "WAITING_KEPT|test_bus_finish|test_end_while_one_waits")
	string(REPLACE "|" ";" row "${row}")
	list(POP_FRONT row seed source case)
	string(TOLOWER "${source}_seed_bus_${seed}" name)
	add_executable(${name} ${source}.c)
	target_compile_definitions(${name} PRIVATE SMLM_BUS_SEED_${seed})
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_container_samples smlm_device_traces smlm_bus_vectors smlm_bus
	    smlmicro)
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*${source}\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The seeded faults of the looks (ports/pins/looks.c), each of which passes only if the
# named case fails: a report with no change behind it that changes nothing; the pads'
# interrupts left on while looks run; a time that is a number of looks; looks that a
# late handler makes up for; a change told in place of the rest that it ends; and
# a timer's handler that begins the looks again behind their end.  One more is the port's
# (looks_model.c): an edge asked for with no look at the pad behind it.
foreach(row IN ITEMS "NOTHING_FOUND|test_pulse_that_is_gone"
    "ASKING_KEPT|test_wires_that_always_change"
    "LOOKS_COUNTED|test_times_are_the_clocks"
    "CATCH_UP|test_wires_that_always_change"
    "CHANGE_FIRST|test_rest_is_told_before_the_change"
    "STALE_TRUSTED|test_stop_with_handlers_due"
    "EDGE|test_change_at_every_point")
	string(REPLACE "|" ";" row "${row}")
	list(POP_FRONT row seed case)
	string(TOLOWER "test_looks_seed_${seed}" name)
	add_executable(${name} test_looks.c)
	target_compile_definitions(${name} PRIVATE SMLM_LOOKS_SEED_${seed})
	target_link_libraries(${name} PRIVATE smlm_unit smlm_looks smlmicro)
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_looks\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The seeded faults of a board that is a USB keyboard (ports/usb), each of which passes
# only if the named case fails.  Of the gestures: a sleep that ends the debt of a
# release; a release handed over before its press was fetched; one that goes only in
# front of the next gesture; a next gamepad state in the place of the empty one of an
# end; a gesture that waits through a sleep; a computer that sets the board up and is not
# told that nothing is down; and a kind with more to send that keeps the others waiting.  Of the descriptors: the key for power among the
# keys; a part that takes a value from the part in front of it; and an interface that the
# configuration does not count.
foreach(row IN ITEMS "RELEASE_DROPPED|test_usb_gestures|test_every_state"
    "RELEASE_BEFORE_THE_FETCH|test_usb_gestures|test_every_state"
    "RELEASE_LEFT|test_usb_gestures|test_every_state"
    "STATE_BEFORE_THE_END|test_usb_gestures|test_every_state"
    "KEPT_OVER_SLEEP|test_usb_gestures|test_every_state"
    "NOTHING_OWED_AT_FIRST|test_usb_gestures|test_every_state"
    "NO_TURN|test_usb_gestures|test_every_state"
    "KEY_FOR_POWER|test_usb_descriptors|test_every_set"
    "PART_RESTS_ON_ANOTHER|test_usb_descriptors|test_every_set"
    "INTERFACE_NOT_COUNTED|test_usb_descriptors|test_configurations")
	string(REPLACE "|" ";" row "${row}")
	list(POP_FRONT row seed source case)
	string(TOLOWER "${source}_seed_${seed}" name)
	add_executable(${name} ${source}.c)
	target_compile_definitions(${name} PRIVATE SMLM_USB_SEED_${seed})
	target_link_libraries(${name} PRIVATE smlm_unit smlm_usb)
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*${source}\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The seeded faults of the advertisement (ports/bluetooth/packets.c and
# advertisement.c), each of which passes only if the named case fails: a list
# always marked complete; a name cut short; an update for each call; one whose
# packets are not those of the thread's copy; an update's end that settles what a
# reset made outstanding; a refused update tried again without the pause; and one
# that counts as taken.
foreach(row IN ITEMS "ALWAYS_COMPLETE|test_packets" "NAME_CUT|test_packets"
    "EVERY_CALL|test_burst" "NO_COPY|test_changes_at_each_step"
    "END_SETTLES|test_changes_at_each_step"
    "NO_PAUSE|test_refused" "NO_PAUSE|test_refused_for_good"
    "REFUSED_SETTLES|test_refused")
	string(REPLACE "|" ";" row "${row}")
	list(GET row 0 seed)
	list(GET row 1 case)
	string(TOLOWER "test_advertisement_seed_${seed}_${case}" name)
	add_executable(${name} test_advertisement.c)
	target_compile_definitions(${name} PRIVATE
	    SMLM_ADVERTISEMENT_SEED_${seed})
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_advertisement_vectors smlm_advertisement smlmicro)
	add_test(NAME ${name} COMMAND ${name} ${case})
	set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
	    "FAIL ${case}: .*test_advertisement\\.c:[0-9]+")
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# What the needs of an app are bound to at a load (test_requests.c), and the
# seeded faults: two units on one pin; two needs with one device; two devices with
# one address; the firmware's unit handed out; a request looked up in the whole
# table; the image's count of values for the kind's; the policy's bindings held
# against no request; an end policy of the kind for one of the entry's; an
# image's name put on a terminal as it is; and of the rows, one for each entry of
# the board among the engine's tables, one past the room of its class, the room of
# a refused load's kept, and others taken than were lent.
set(request_seeds
    "BOUND_SEED_PIN_OF_TWO_UNITS|test_requests_refused|test_requests_of_apps|test_policy_first"
    "BOUND_SEED_PLACE_OF_TWO|test_requests_refused|test_requests_of_apps"
    "BOUND_SEED_IDENTITY_OF_TWO|test_requests_refused|test_requests_of_apps"
    "BOUND_SEED_FIRMWARE_UNIT|test_requests_refused"
    "BOUND_SEED_NAMES_ANY_ENTRY|test_requests_refused|test_policy_first"
    "BOUND_SEED_COUNT_OF_IMAGE|test_requests_refused"
    "ENGINE_SEED_ROOM_OF_TABLE|test_tables_of_any_board"
    "ENGINE_SEED_LENT_UNCHECKED|test_row_finds_no_room"
    "ENGINE_SEED_LENT_KEPT|test_row_finds_no_room"
    "ENGINE_SEED_ROWS_UNASSERTED|test_rows_taken_are_those_lent"
    "BOUND_SEED_POLICY_COMES_LATER|test_policy_first"
    "DEVICES_SEED_END_OF_KIND|test_requests_refused"
    "REFUSAL_SEED_UNESCAPED|test_names_escaped")
smlm_deadline_seeds(test_requests ${request_seeds})
# The storage of the devices' places (test_places.c), and the seeded faults: all the
# places of an entry in the place of one; the counted parameter left out of a size; a
# size, and a sum of sizes, that wraps; the count read in the image again; one storage
# for all; a state apart for each place without storage; the blocks of an app not
# cleared; the blocks of a refused load kept; a heap chosen without a look at the
# places; and the kind of the first need alone said of an image.
smlm_deadline_seeds(test_places
    "BOUND_SEED_EVERY_PLACE|test_each_need_adds_its_place"
    "BOUND_SEED_COUNT_LEFT_OUT|test_each_need_adds_its_place"
    "DEVICES_SEED_SIZE_WRAPS|test_storage_stated"
    "BOUND_SEED_SUM_WRAPS|test_sum_refused"
    "BOUND_SEED_SIZE_OF_IMAGE|test_count_of_the_engine"
    "BOUND_SEED_STORAGE_SHARED|test_storage_of_each"
    "BOUND_SEED_STATE_APART|test_places_share_state"
    "ENGINE_SEED_GRANT_UNCLEARED|test_storage_of_each"
    "ENGINE_SEED_KEEP_MARKS|test_refused_leaves_nothing"
    "LOADER_SEED_PLACES_LEFT_OUT|test_heap_beside_places"
    "LOADER_SEED_FIRST_KIND_ALONE|test_kinds_before_a_load")
if(SMLM_SANITIZE)
	# The storage that the wrapped sum lends ends past the address space, which the
	# sanitizer reports before the test sees that the load was not refused.
	set_tests_properties(test_places_bound_seed_sum_wraps_test_sum_refused
	    PROPERTIES PASS_REGULAR_EXPRESSION
	    "bound\\.c:[0-9]+:[0-9]+: runtime error: pointer index expression")
endif()
# A parameter that names a pad (test_pads.c), and the seeded faults: the record
# holds no pad; pads are compared by their names; the end that a pad is left at is
# not asked of its entry; a name of any bytes is looked up; policy makes a pad
# of whatever its binding names; a pad is read that the board lists as an output
# alone; its entry as an input is found among all of the board's; a pull is
# taken that this entry does not admit; a request leaves out a pad that its kind lets
# no line leave out; and a pad left out is the first entry of the table.
smlm_deadline_seeds(test_pads
    "BOUND_SEED_PAD_NOT_HELD|test_pads_refused|test_pads_of_apps|test_pads_of_policy_refused|test_pads_of_policy"
    "BOUND_SEED_PAD_BY_NAME|test_pads_refused|test_pads_of_apps|test_pads_of_policy_refused|test_pads_of_policy"
    "BOUND_SEED_PAD_AT_ANY_END|test_pads_refused|test_pads_of_policy_refused"
    "BOUND_SEED_ANY_PAD_NAME|test_pads_refused"
    "BOUND_SEED_PAD_OF_ANY_KIND|test_pads_of_policy_refused"
    "BOUND_SEED_PAD_BY_ITS_OUTPUT|test_pads_refused|test_pads_of_policy_refused"
    "BOUND_SEED_INPUT_OF_ANY_ENTRY|test_input_outside_the_list"
    "BOUND_SEED_PAD_WITH_ANY_PULL|test_pads_refused|test_pads_of_policy_refused"
    "BOUND_SEED_ANY_PAD_LEFT_OUT|test_pads_refused"
    "BOUND_SEED_NO_PAD_IS_THE_FIRST|test_pad_left_out")
# The parts of one whole (test_wholes.c), the passes of a load among them, which an
# archive that tells the test of each counts; and the seeded faults: a whole with two
# configurations; the parts that two apps hold not compared; policy's bindings held
# against no request; the firmware's mark held to its own unit; a string's length
# taken for a number; and a pass over the record for the whole alone.
smlm_runtime_archive(smlmicro_test_wholes_passes ${SMLM_DISPATCH_DEFINITION}
    SMLM_BOUND_COUNTS_PASSES)
smlm_deadline_test(test_wholes_passes test_wholes smlmicro_test_wholes_passes
    SMLM_BOUND_COUNTS_PASSES)
smlm_deadline_case(test_wholes_passes test_wholes test_wholes_passes "")
smlm_deadline_seeds(test_wholes
    "BOUND_SEED_WHOLE_OF_TWO_VALUES|test_one_app_refused|test_two_apps|test_policy_refused|test_policy_first"
    "BOUND_SEED_WHOLE_WITHIN_ONE_APP|test_two_apps|test_policy_refused"
    "BOUND_SEED_POLICY_COMES_LATER|test_policy_first"
    "BOUND_SEED_WHOLE_OF_MARKED_UNIT|test_one_app_refused|test_policy_refused"
    "BOUND_SEED_WHOLE_OF_ANY_FORM|test_one_app_refused"
    "BOUND_SEED_WHOLE_BY_ITSELF|test_passes")
# Strings of bytes, settings and the check of a unit (test_settings.c), and the
# seeded faults: a string of any length; an identity compared by its length; a
# binding of every need of its name; a setting of any kind; the settings of an app
# reset when a process of it ends; and a row lent as it lay in the arena.
smlm_deadline_seeds(test_settings
    "DEVICES_SEED_ANY_LENGTH|test_strings_refused"
    "BOUND_SEED_IDENTITY_OF_LENGTH|test_identity_of_strings"
    "BOUND_SEED_ANY_OWNER|test_settings_by_owner"
    "LOADER_SEED_ANY_SETTING|test_settings_refused"
    "ENGINE_SEED_RESET_OF_SETTINGS|test_settings_bound"
    "ENGINE_SEED_LENT_UNCLEARED|test_row_is_cleared")
# A request whose name may hold any byte, and one the lengths of whose strings
# are summed in 32 bits; and a ring that need not hold the argument of a spawned
# process.
smlm_deadline_seeds(test_admission
    "ADMISSION_SEED_ARGUMENT_UNHELD|test_mailboxes"
    "ADMISSION_SEED_NARROW_STRINGS|test_needs"
    "ADMISSION_SEED_REQUEST_NAME_ANY_BYTE|test_needs")

# The source of timers: test_timers over a runtime that counts the matches of the
# due times; and the seeded faults, each a runtime archive compiled with one,
# which passes only if its case fails on a check of the test: a wake time one
# tick late, two entries of one instant in the wrong order, a removed entry that
# stays, one left behind by an ended process, a tranche charged to another app,
# and a source that stays ready without an entry.
foreach(seed_case IN ITEMS
    "TIMERS_COUNTED|"
    "ENGINE_SEED_WAKE_LATE|test_wake_time"
    "TIMERS_SEED_TIE_LAST|test_order_and_accounts"
    "TIMERS_SEED_REMOVED_STAYS|test_random"
    "ENGINE_SEED_DEADLINE_LEFT|test_ended_process"
    "ENGINE_SEED_OTHER_ACCOUNT|test_order_and_accounts"
    "PEERS_SEED_SOURCE_STAYS|test_removed_when_due")
	string(REPLACE "|" ";" seed_case "${seed_case}")
	list(GET seed_case 0 seed_macro)
	list(GET seed_case 1 case)
	string(TOLOWER "${seed_macro}" seed)
	set(name test_timers_${seed})
	smlm_runtime_archive(smlmicro_${seed} ${SMLM_DISPATCH_DEFINITION}
	    SMLM_${seed_macro})
	add_executable(${name} test_timers.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE smlm_unit smlm_tables
	    smlm_timer_vectors smlm_container_samples smlm_trace_readers
	    smlmicro_${seed})
	add_test(NAME ${name} COMMAND ${name} ${case})
	if(case)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "FAIL ${case}: .*test_timers\\.c:[0-9]+")
	else()
		target_compile_definitions(${name} PRIVATE SMLM_${seed_macro})
	endif()
	if(SMLM_SANITIZE)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()

# The seeded fault of a load (src/engine.c): a refused load that keeps its
# blocks, which test_rollback of test_engine finds; and with it, the load
# after is refused and writes nothing past an arena's end.
smlm_runtime_archive(smlmicro_seed_keep_marks ${SMLM_DISPATCH_DEFINITION}
    SMLM_ENGINE_SEED_KEEP_MARKS)
add_executable(test_engine_seed_keep_marks test_engine.c)
target_include_directories(test_engine_seed_keep_marks PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(test_engine_seed_keep_marks PRIVATE smlm_unit
    smlm_tables smlmicro_seed_keep_marks)
add_test(NAME test_engine_seed_keep_marks
    COMMAND test_engine_seed_keep_marks test_rollback)
set_tests_properties(test_engine_seed_keep_marks PROPERTIES
    PASS_REGULAR_EXPRESSION "FAIL test_rollback: .*test_engine\\.c:[0-9]+")
add_test(NAME test_engine_seed_keep_marks_stays_inside
    COMMAND test_engine_seed_keep_marks test_blocks_stay_inside)
if(SMLM_SANITIZE)
	set_tests_properties(test_engine_seed_keep_marks
	    test_engine_seed_keep_marks_stays_inside PROPERTIES
	    ENVIRONMENT "${sanitizer_env}")
endif()

add_executable(fuzz_trace_seeds fuzz_trace_seeds.c)
target_link_libraries(fuzz_trace_seeds PRIVATE smlm_trace_vectors smlm_tables)

add_executable(fuzz_container_seeds fuzz_container_seeds.c)
target_compile_definitions(fuzz_container_seeds PRIVATE
    "SMLM_DEVICES_EVERY_HEX=\"${smlm_root}/spec/bytes/devices_every.hex\"")
target_include_directories(fuzz_container_seeds PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(fuzz_container_seeds PRIVATE smlm_container_samples
    smlm_vectors smlmicro smlm_tables)

# Only the container reader reads an image's header and directory: the
# check refuses any C source of the tree but the reader's and the tests',
# the ports' app test among them, which seals an image it has changed, that
# names a field of either (chokepoint_check.rb).  Its seed tree holds a
# reader, which may, and a source that reads one, which is refused by name.
add_test(NAME container_chokepoint COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb container ${smlm_root}
    runtime/src/container.c,runtime/ports/arm-m/test_app.c runtime/test)
add_test(NAME container_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb container
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_seeds src/container.c)
set_tests_properties(container_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION
    "src/reads_header.c: names SMLM_IMAGE_HEADER_MAGIC_OFFSET")

# Only these hosts load an image, each from storage that nothing writes while the
# engine lives.
add_test(NAME image_storage_chokepoint COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb image_storage ${smlm_root}
    runtime/ports/readymade/start.c,runtime/ports/readymade/start.h,runtime/ports/rp2/ready.c,runtime/ports/zephyr/serve.c,runtime/ports/zephyr/app.c,runtime/ports/page/page.c,tools/smlm/smlm.c
    runtime/include runtime/src runtime/test)
add_test(NAME image_storage_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb image_storage
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_seeds/storage host.c)
set_tests_properties(image_storage_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION
    "third/loads_elsewhere.c: names smlm_load")

# Only the trace writer names the functions that build a trace record, so
# every record is written through the one macro that asks for a reader first.
add_test(NAME trace_record_chokepoint COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb trace_record ${smlm_root}
    runtime/src/trace_writer.c,runtime/src/trace_writer.h runtime/test)
add_test(NAME trace_record_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb trace_record
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_seeds src/container.c)
set_tests_properties(trace_record_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION
    "src/builds_record.c: names smlm_trace_build_")

# Of the runtime's own sources only the text queue's names the host's take of what
# an app says, so no trace and no other part of the engine carries a text out.
add_test(NAME text_queue_chokepoint COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb text_queue
    ${PROJECT_SOURCE_DIR}/src text_queue.c)
add_test(NAME text_queue_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb text_queue
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_seeds src/container.c)
set_tests_properties(text_queue_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION "src/traces_text.c: names smlm_text_")

# The sources that every port shares hold one statement of inline assembly, an
# empty one, in the computed-goto loop.  The check refuses its seed
# tree's step that asks the core for a barrier, and a second statement in the
# loop's own source.
add_test(NAME inline_asm_chokepoint COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb inline_asm
    ${PROJECT_SOURCE_DIR} src/interp.c)
add_test(NAME inline_asm_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb inline_asm
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_seeds/inline_asm src/interp.c)
set_tests_properties(inline_asm_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION
    "src/barrier.h: holds __asm__.*may hold inline assembly 1 times, not 2")
# Only the window's module changes the window of a call and the reserve
# behind it, only that module and the engine poll, only the engine names its
# stop flag, and only a poll loads a flag through a reader, at one place: each
# check refuses the source of its seed tree that breaks the rule, a debit
# written beside the module, a poll made in a step, a load beside the
# reader and a second load in a poll.
add_test(NAME window_chokepoint COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb window ${smlm_root}
    runtime/src/fuel_window.h runtime/test)
add_test(NAME window_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb window
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_seeds window/window.h)
set_tests_properties(window_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION
    "window/debits_window.c: names window_only.*window/fills_window.c: names")
add_test(NAME ready_flag_chokepoint COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb ready_flag ${smlm_root}
    runtime/src/watches.c,runtime/ports/rp2/test_input_bank.c,runtime/ports/rp2/test_recorder.c,runtime/ports/rp2/test_serial_line.c,runtime/ports/rp2/test_spi_bus.c,runtime/ports/rp2/test_spi_pads.c,runtime/ports/rp2/test_uart.c,runtime/ports/zephyr/host/radio_script.c,runtime/ports/zephyr/host/test_spi_bus.c,runtime/ports/zephyr/host/test_bluetooth_link.c,runtime/ports/zephyr/host/test_board_messages.c,runtime/ports/zephyr/host/test_pins.c,runtime/ports/zephyr/test_plain_pins.c,runtime/ports/zephyr/host/test_serial_line.c,runtime/ports/zephyr/test_line_board.c,runtime/ports/zephyr/test_spi_board.c,runtime/ports/zephyr/test_pulse_board.c,runtime/ports/zephyr/host/test_recorder.c
    runtime/test)
add_test(NAME ready_flag_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb ready_flag
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_seeds window/window.h)
set_tests_properties(ready_flag_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION "ready/driver.c: names signaled")
add_test(NAME timers_set_chokepoint COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb timers_set ${smlm_root}
    runtime/src/timers.h,runtime/src/timers.c,runtime/src/peers.c runtime/test)
add_test(NAME timers_set_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb timers_set
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_seeds window/window.h)
set_tests_properties(timers_set_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION
    "timers/sets_a_due_time.c: names smlm_timers_set")
add_test(NAME window_open_chokepoint COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb window_open ${smlm_root}
    runtime/src/fuel_window.h,runtime/src/interp.c runtime/test)
add_test(NAME window_open_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb window_open
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_seeds window/window.h)
set_tests_properties(window_open_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION
    "window/opens_window.c: names smlm_fuel_window_open")
add_test(NAME stop_poll_chokepoint COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb stop_poll ${smlm_root}
    runtime/src/stop_poll.h,runtime/src/fuel_window.h,runtime/src/engine.c
    runtime/test)
add_test(NAME stop_poll_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb stop_poll
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_seeds window/window.h)
set_tests_properties(stop_poll_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION
    "window/polls.c: names smlm_stop_poll")
add_test(NAME stop_load_chokepoint COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb stop_load ${smlm_root}
    runtime/src/stop_poll.h runtime/test)
add_test(NAME stop_load_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb stop_load
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_seeds stop_flag/stop_poll.h)
set_tests_properties(stop_load_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION "stop_flag/stop_poll.h: may .* 1 times, not 2")
add_test(NAME stop_flag_chokepoint COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb stop_flag ${smlm_root}
    runtime/src/engine.c runtime/test)
add_test(NAME stop_flag_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb stop_flag
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_seeds stop_flag/engine.c)
set_tests_properties(stop_flag_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION "stop_flag/engine.c: may .* 3 times, not 4")

# Only the object memory and the interpreter open object_access.h, where
# the object memory's type is complete, and steps.h: the check refuses any
# source or build file of the tree but object.c, heap_use.c, which only tells
# how full the heap is, and interp.c that defines
# SMLM_OBJECT_ACCESS or SMLM_INTERPRETER, the macros the two headers ask
# for.  The host tests reach the object memory through object.h; the
# compile seeds, which must not compile, are exempt.  Its seed tree holds
# the object memory, which may, and a source, a CMakeLists.txt and a
# .cmake file that define one each by #define, a compile definition and
# -D, each refused.
add_test(NAME object_access_chokepoint COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb object_access
    ${smlm_root} runtime/src/object.c,runtime/src/heap_use.c,runtime/src/interp.c
    runtime/test/chokepoint_seeds runtime/test/compile_seeds)
add_test(NAME object_access_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb object_access
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_seeds src/object.c)
set_tests_properties(object_access_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION
    "src/CMakeLists.txt: defines SMLM_INTERPRETER.*src/opens_objects.c: defines SMLM_OBJECT_ACCESS.*src/seed.cmake: defines SMLM_OBJECT_ACCESS")

# shape_table.h, where the shape table view is complete, opens for
# SMLM_ADMISSION, SMLM_OBJECT_ACCESS or SMLM_INTERPRETER:
# object_access_chokepoint guards the latter two, this check the first,
# refusing any source or build file of the tree but admission.c that
# defines SMLM_ADMISSION.  The compile seeds,
# which must not compile, are exempt.  Its seed tree holds admission, which
# may, and a source that defines it, which is refused.
add_test(NAME shape_table_chokepoint COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb shape_table
    ${smlm_root} runtime/src/admission.c
    runtime/test/chokepoint_seeds runtime/test/compile_seeds)
add_test(NAME shape_table_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb shape_table
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_seeds src/admission.c)
set_tests_properties(shape_table_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION "src/opens_shapes.c: defines SMLM_ADMISSION")

# The nRF54L15's engine clock never wraps because nothing clears or stops
# the GRTC's counter, and an image in RRAM stays unchanged because nothing
# enables RRAM writes: the check refuses any C source of the tree but the
# port's one start of the counter that names the counter's enable, clear or
# stop, or the RRAM controller's write configuration.  Its seed tree holds
# the start, which may, and two sources refused: one stops the counter,
# one clears it by a shortcut.
add_test(NAME counter_chokepoint COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb counter ${smlm_root}
    runtime/ports/nrf54l15/counter.c runtime/test/chokepoint_seeds)
add_test(NAME counter_chokepoint_seed_refused COMMAND ${SMLM_RUBY}
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_check.rb counter
    ${CMAKE_CURRENT_SOURCE_DIR}/chokepoint_seeds ports/counter.c)
set_tests_properties(counter_chokepoint_seed_refused PROPERTIES
    PASS_REGULAR_EXPRESSION
    "ports/clears_by_shortcut.c: names SHORTS.*ports/stops_counter.c: names TASKS_STOP")

# The fuzzing build (SMLM_FUZZER, runtime/CMakeLists.txt): the target as a
# libFuzzer binary, compiled from its own source since libFuzzer supplies
# main, and the soak run, soak.rb, which make soak starts.  The run takes
# the strict sanitizer options of the tests, and its bounds from make soak
# through the environment.  A port's host_tests.cmake adds its own targets in
# the soak target's property SMLM_PORT_FUZZ.
if(SMLM_FUZZER)
	# An input is what the collector's program is made from, not bytes that the
	# runtime compares: telling the engine of comparisons takes half the time.
	target_compile_options(smlmicro_differential PRIVATE
	    -fno-sanitize-coverage=trace-cmp)
	add_executable(fuzz_admission fuzz_admission.c)
	target_include_directories(fuzz_admission PRIVATE
	    ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(fuzz_admission PRIVATE smlm_support smlm_unit
	    smlmicro_counting smlm_tables)
	target_compile_definitions(fuzz_admission PRIVATE SMLM_EVERY_DISPATCH)
	target_link_options(fuzz_admission PRIVATE -fsanitize=fuzzer)
	smlm_fuzz_collector(fuzz_collector smlmicro_differential)
	target_compile_options(fuzz_collector PRIVATE
	    -fno-sanitize-coverage=trace-cmp)
	target_link_options(fuzz_collector PRIVATE -fsanitize=fuzzer)
	add_executable(fuzz_shapes fuzz_shapes.c)
	target_include_directories(fuzz_shapes PRIVATE
	    ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(fuzz_shapes PRIVATE smlm_test_base smlmicro
	    smlm_tables)
	target_link_options(fuzz_shapes PRIVATE -fsanitize=fuzzer)
	add_executable(fuzz_container fuzz_container.c)
	target_include_directories(fuzz_container PRIVATE
	    ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(fuzz_container PRIVATE smlmicro smlm_tables)
	target_link_options(fuzz_container PRIVATE -fsanitize=fuzzer)
	add_executable(fuzz_trace fuzz_trace.c)
	target_include_directories(fuzz_trace PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(fuzz_trace PRIVATE smlm_trace_readers smlmicro
	    smlm_tables)
	target_link_options(fuzz_trace PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_run_line fuzz_run_line.c)
	target_link_libraries(fuzz_run_line PRIVATE smlm_run_lines)
	target_link_options(fuzz_run_line PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_speech fuzz_speech.c)
	target_link_libraries(fuzz_speech PRIVATE smlm_speech)
	target_link_options(fuzz_speech PRIVATE -fsanitize=fuzzer)
	add_executable(fuzz_speech_gsm fuzz_speech_gsm.c)
	target_link_libraries(fuzz_speech_gsm PRIVATE smlm_speech_gsm)
	target_link_options(fuzz_speech_gsm PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_slot fuzz_slot.c line_checks.c)
	target_link_libraries(fuzz_slot PRIVATE smlm_slot)
	target_link_options(fuzz_slot PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_store fuzz_store.c store_bytes.c kept_bytes.c)
	target_link_libraries(fuzz_store PRIVATE smlm_store)
	target_link_options(fuzz_store PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_rows fuzz_rows.c rows_bytes.c kept_bytes.c)
	target_link_libraries(fuzz_rows PRIVATE smlm_rows)
	target_link_options(fuzz_rows PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_loader fuzz_loader.c line_checks.c loader_board.c)
	target_link_libraries(fuzz_loader PRIVATE smlm_loader)
	target_link_options(fuzz_loader PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_button_loader fuzz_loader.c line_checks.c loader_board.c)
	target_link_libraries(fuzz_button_loader PRIVATE smlm_button_loader)
	target_link_options(fuzz_button_loader PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_board_text fuzz_board_text.c)
	target_link_libraries(fuzz_board_text PRIVATE smlm_board)
	target_link_options(fuzz_board_text PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_firmware_file fuzz_firmware_file.c)
	target_link_libraries(fuzz_firmware_file PRIVATE smlm_board)
	target_link_options(fuzz_firmware_file PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_rom_board fuzz_rom_board.c)
	target_link_libraries(fuzz_rom_board PRIVATE smlm_board)
	target_link_options(fuzz_rom_board PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_serial_board fuzz_serial_board.c line_checks.c)
	target_link_libraries(fuzz_serial_board PRIVATE smlm_board)
	target_link_options(fuzz_serial_board PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_schemas fuzz_schemas.c)
	target_link_libraries(fuzz_schemas PRIVATE smlm_schema_text)
	target_link_options(fuzz_schemas PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_needs fuzz_needs.c)
	target_link_libraries(fuzz_needs PRIVATE smlm_needs_text smlm_tables)
	target_link_options(fuzz_needs PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_snapshot fuzz_snapshot.c)
	target_include_directories(fuzz_snapshot PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(fuzz_snapshot PRIVATE smlm_snapshot_text
	    smlm_tables)
	target_link_options(fuzz_snapshot PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_tables fuzz_tables.c fuzz_tables_entry.c)
	target_include_directories(fuzz_tables PRIVATE
	    ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(fuzz_tables PRIVATE smlm_schema_text
	    smlm_test_base smlmicro smlm_tables)
	target_link_options(fuzz_tables PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_messages fuzz_messages.c)
	target_include_directories(fuzz_messages PRIVATE
	    ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(fuzz_messages PRIVATE smlm_fuzz_tables smlmicro
	    smlm_tables)
	target_link_options(fuzz_messages PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_decode fuzz_decode.c textless_codec.c)
	target_include_directories(fuzz_decode PRIVATE
	    ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(fuzz_decode PRIVATE smlm_fuzz_tables smlmicro
	    smlm_tables)
	target_link_options(fuzz_decode PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_characteristic fuzz_characteristic.c
	    characteristic_script.c
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth/characteristic.c)
	target_include_directories(fuzz_characteristic PRIVATE
	    ${PROJECT_SOURCE_DIR}/ports/bluetooth)
	target_link_libraries(fuzz_characteristic PRIVATE smlmicro smlm_tables)
	target_link_options(fuzz_characteristic PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_radio_message ${radio_message})
	target_link_libraries(fuzz_radio_message PRIVATE smlmicro smlm_kinds
	    smlm_radio_message_vectors)
	target_link_options(fuzz_radio_message PRIVATE -fsanitize=fuzzer)

	add_executable(fuzz_bluetooth_check)
	target_link_libraries(fuzz_bluetooth_check PRIVATE
	    smlm_fuzz_bluetooth_check)
	target_link_options(fuzz_bluetooth_check PRIVATE -fsanitize=fuzzer)

	add_custom_target(soak
	    COMMAND ${CMAKE_COMMAND} -E env ${sanitizer_env}
	        ${SMLM_RUBY} ${CMAKE_CURRENT_SOURCE_DIR}/soak.rb
	        --fuzz admission:$<TARGET_FILE:fuzz_admission>:$<TARGET_FILE:fuzz_admission_seeds>
	        --fuzz container:$<TARGET_FILE:fuzz_container>:$<TARGET_FILE:fuzz_container_seeds>
	        --fuzz trace:$<TARGET_FILE:fuzz_trace>:$<TARGET_FILE:fuzz_trace_seeds>
	        --fuzz collector:$<TARGET_FILE:fuzz_collector>:$<TARGET_FILE:fuzz_collector_seeds>
	        --fuzz shapes:$<TARGET_FILE:fuzz_shapes>:$<TARGET_FILE:fuzz_shapes_seeds>
	        --fuzz run_line:$<TARGET_FILE:fuzz_run_line>:$<TARGET_FILE:fuzz_run_line_seeds>
	        --fuzz speech:$<TARGET_FILE:fuzz_speech>:$<TARGET_FILE:fuzz_speech_seeds>
	        --fuzz speech_gsm:$<TARGET_FILE:fuzz_speech_gsm>:$<TARGET_FILE:fuzz_speech_gsm_seeds>
	        --fuzz slot:$<TARGET_FILE:fuzz_slot>:$<TARGET_FILE:fuzz_slot_seeds>
	        --fuzz store:$<TARGET_FILE:fuzz_store>:$<TARGET_FILE:fuzz_store_seeds>
	        --fuzz rows:$<TARGET_FILE:fuzz_rows>:$<TARGET_FILE:fuzz_rows_seeds>
	        --fuzz loader:$<TARGET_FILE:fuzz_loader>:$<TARGET_FILE:fuzz_loader_seeds>
	        --fuzz button_loader:$<TARGET_FILE:fuzz_button_loader>:$<TARGET_FILE:fuzz_button_loader_seeds>
	        --fuzz board_text:$<TARGET_FILE:fuzz_board_text>:$<TARGET_FILE:fuzz_board_text_seeds>
	        --fuzz firmware_file:$<TARGET_FILE:fuzz_firmware_file>:$<TARGET_FILE:fuzz_firmware_file_seeds>
	        --fuzz serial_board:$<TARGET_FILE:fuzz_serial_board>:$<TARGET_FILE:fuzz_serial_board_seeds>
	        --fuzz rom_board:$<TARGET_FILE:fuzz_rom_board>:$<TARGET_FILE:fuzz_rom_board_seeds>
	        --fuzz schemas:$<TARGET_FILE:fuzz_schemas>:$<TARGET_FILE:fuzz_schemas_seeds>
	        --fuzz needs:$<TARGET_FILE:fuzz_needs>:$<TARGET_FILE:fuzz_needs_seeds>
	        --fuzz snapshot:$<TARGET_FILE:fuzz_snapshot>:$<TARGET_FILE:fuzz_snapshot_seeds>
	        --fuzz tables:$<TARGET_FILE:fuzz_tables>:${CMAKE_CURRENT_BINARY_DIR}/fuzz_tables_seeds
	        --fuzz messages:$<TARGET_FILE:fuzz_messages>:${CMAKE_CURRENT_BINARY_DIR}/fuzz_messages_seeds
	        --fuzz decode:$<TARGET_FILE:fuzz_decode>:${CMAKE_CURRENT_BINARY_DIR}/fuzz_decode_seeds
	        --fuzz characteristic:$<TARGET_FILE:fuzz_characteristic>:$<TARGET_FILE:fuzz_characteristic_seeds>
	        --fuzz radio_message:$<TARGET_FILE:fuzz_radio_message>:$<TARGET_FILE:fuzz_radio_message_seeds>
	        --fuzz bluetooth_check:$<TARGET_FILE:fuzz_bluetooth_check>:$<TARGET_FILE:fuzz_bluetooth_check_seeds>
	        --schedules $<TARGET_FILE:test_schedules>
	        --dir ${CMAKE_CURRENT_BINARY_DIR}/soak
	        "$<GENEX_EVAL:$<TARGET_PROPERTY:soak,SMLM_PORT_FUZZ>>"
	    COMMAND_EXPAND_LISTS USES_TERMINAL VERBATIM)
	add_dependencies(soak fuzz_admission fuzz_admission_seeds
	    fuzz_container fuzz_container_seeds fuzz_trace fuzz_trace_seeds
	    fuzz_collector fuzz_collector_seeds
	    fuzz_shapes fuzz_shapes_seeds fuzz_run_line fuzz_run_line_seeds
	    fuzz_speech fuzz_speech_seeds fuzz_speech_gsm fuzz_speech_gsm_seeds
	    fuzz_slot fuzz_slot_seeds fuzz_store fuzz_store_seeds fuzz_loader fuzz_loader_seeds fuzz_rows fuzz_rows_seeds
	    fuzz_button_loader fuzz_button_loader_seeds
	    fuzz_board_text fuzz_board_text_seeds
	    fuzz_firmware_file fuzz_firmware_file_seeds
	    fuzz_serial_board fuzz_serial_board_seeds
	    fuzz_rom_board fuzz_rom_board_seeds
	    fuzz_schemas fuzz_schemas_seeds fuzz_needs fuzz_needs_seeds
	    fuzz_snapshot fuzz_snapshot_seeds
	    fuzz_tables
	    fuzz_messages fuzz_decode fuzz_characteristic
	    fuzz_characteristic_seeds fuzz_bluetooth_check
	    fuzz_bluetooth_check_seeds fuzz_radio_message fuzz_radio_message_seeds
	    test_schedules)
endif()

# interp.h declares smlm_interpret_by and the strategies only with
# SMLM_EVERY_DISPATCH, which the counting archive defines for itself.  The
# targets whose sources name a strategy define it too, each for itself, so
# that no other target linking a runtime archive or the test support sees
# interp.h declare them (owner's decision); one missing here fails to
# compile.
foreach(target IN ITEMS smlm_support smlm_fuzz_admission test_object
    test_process test_schedules test_window test_build)
	target_compile_definitions(${target} PRIVATE SMLM_EVERY_DISPATCH)
endforeach()

include(link_check.cmake)

# The engine's suites over images that no read reaches between two runs, as on a flash that
# the host erases or writes there (over_span.c): each is the suite's own program, linked
# with the engine's functions that may look at an image under other names.  Left out are
# the suites that call a step of the engine's own between two runs, which no host can.  The
# seed runs the engine while the memory refuses.
add_library(smlm_engine_own OBJECT ${PROJECT_SOURCE_DIR}/src/engine.c
    ${PROJECT_SOURCE_DIR}/src/loader.c ${PROJECT_SOURCE_DIR}/src/snapshot.c)
target_include_directories(smlm_engine_own PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(smlm_engine_own PRIVATE smlm_tables)
target_compile_options(smlm_engine_own PRIVATE ${SMLM_FREESTANDING})
target_compile_definitions(smlm_engine_own PRIVATE smlm_run=smlm_engine_own_run
    smlm_load=smlm_engine_own_load
    smlm_health_device=smlm_engine_own_health_device
    smlm_snapshot=smlm_engine_own_snapshot)
foreach(seed IN ITEMS "" _seed_run_inside)
	add_library(smlm_over_span${seed} STATIC over_span.c
	    $<TARGET_OBJECTS:smlm_engine_own>)
	target_include_directories(smlm_over_span${seed} PRIVATE
	    ${PROJECT_SOURCE_DIR}/include)
endforeach()
target_compile_definitions(smlm_over_span_seed_run_inside PRIVATE
    SMLM_OVER_SPAN_SEED_RUN_INSIDE)
foreach(row IN ITEMS "test_deadlines" "test_devices" "test_engine" "test_messages"
    "test_monitors" "test_places" "test_processes" "test_replies" "test_restarts"
    "test_run" "test_scoped_ends" "test_settings" "test_snapshot" "test_spawns"
    "test_text_queue" "test_timers" "test_run|_seed_run_inside")
	string(REPLACE "|" ";" row "${row}")
	list(POP_FRONT row suite seed)
	set(name ${suite}_over_span${seed})
	get_target_property(libraries ${suite} LINK_LIBRARIES)
	list(FILTER libraries EXCLUDE REGEX "^smlmicro$")
	add_executable(${name} ${suite}.c)
	target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
	target_link_libraries(${name} PRIVATE ${libraries} smlm_over_span${seed}
	    smlmicro)
	add_test(NAME ${name} COMMAND ${name})
	if(seed)
		set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION
		    "an image was read while an operation was out")
	endif()
	if(SMLM_SANITIZE)
		target_compile_definitions(${name} PRIVATE SMLM_SANITIZED)
		set_tests_properties(${name} PROPERTIES
		    ENVIRONMENT "${sanitizer_env}")
	endif()
endforeach()
