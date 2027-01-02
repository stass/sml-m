# SPDX-License-Identifier: BSD-2-Clause
#
# The build for a Cortex-M4 with its FPU, which is a core's and no board's: the
# runtime archive under each of the three dispatch strategies, with the link
# check on each, the check of the steps' code, the qualification of the
# floating-point helpers on QEMU, and the archives that a Zephyr firmware for
# such a core links.  Configured by the top-level Makefile's check-cortex-m4f
# with toolchain.cmake and SMLM_PORT=cortex-m4f.

if(NOT SMLM_CORE_SQRT STREQUAL single OR SMLM_PORT_SHARED_WORDS)
	message(FATAL_ERROR "This core has an FPU of single precision and "
	    "exclusive access: configure with ports/cortex-m4f/toolchain.cmake, "
	    "which sets SMLM_CORE_SQRT to single and not SMLM_PORT_SHARED_WORDS")
endif()

# The core builds every strategy; one the compiler stops building for it
# is a failure here, not a strategy quietly left out.
if(NOT smlm_dispatch_offered STREQUAL SMLM_DISPATCH_STRATEGIES)
	message(FATAL_ERROR "${CMAKE_C_COMPILER} builds only "
	    "${smlm_dispatch_offered} of the dispatch strategies "
	    "${SMLM_DISPATCH_STRATEGIES} for the Cortex-M4")
endif()

# The floating-point helpers this build links, each with the evidence of its
# qualification, which the link check admits and no other.
set(SMLM_FLOAT_HELPERS ${CMAKE_CURRENT_SOURCE_DIR}/float_helpers.txt)
set(SMLM_SANITIZE OFF)
include(${PROJECT_SOURCE_DIR}/test/link_check.cmake)
set(SMLM_STRAIGHT_DISPATCH 1)
set(SMLM_STEP_SIZES_switch MOV=14 ADDOI=20 JNZ=15 LDF=37)
set(SMLM_STEP_SIZES_tail MOV=11 ADDOI=14 JNZ=12 LDF=35)
set(SMLM_STEP_SIZES_goto LI=9 MOV=10 ADD=12 SUB=12 AND=12 SHR=11 ADDOI=13
    JNZ=10 JMP=7 JEQ=14 JLT=14 JEQI=13 JLTI=13 LDF=36)
include(${PROJECT_SOURCE_DIR}/ports/arm-m/step_code.cmake)
include(${PROJECT_SOURCE_DIR}/ports/arm-m/qualify_float_helpers.cmake)
smlm_qualify_float_helpers(MACHINE mps2-an386
    MEMORY ${CMAKE_CURRENT_SOURCE_DIR}/an386.ld
    MULTILIB armv7m_hard_fpv4_sp_d16_unaligned_size)

# The instructions that a block of recorded speech takes and the drivers' work beside it
# (speech_work.c), counted by a machine whose clock is its instructions, in the firmware of
# the qualification above.
set(vectors ${CMAKE_CURRENT_BINARY_DIR}/gen/speech)
add_custom_command(OUTPUT ${vectors}/smlm_speech_vectors.h
    COMMAND ${SMLM_RUBY} ${smlm_root}/tools/gen/speech_vectors.rb ${vectors}
    DEPENDS ${smlm_tables_inputs} ${smlm_root}/spec/speech/vectors.rb
        ${smlm_root}/spec/speech/vectors.txt VERBATIM)
set(arm_m ${PROJECT_SOURCE_DIR}/ports/arm-m)
set(memory ${CMAKE_CURRENT_SOURCE_DIR}/an386.ld)
add_executable(speech_work ${arm_m}/speech_work.c ${arm_m}/qualify_m_profile.c
    ${PROJECT_SOURCE_DIR}/ports/pins/samples_input.c ${PROJECT_SOURCE_DIR}/ports/pins/voice.c
    ${PROJECT_SOURCE_DIR}/ports/pins/samples.c
    ${vectors}/smlm_speech_vectors.h)
target_compile_options(speech_work PRIVATE ${SMLM_FREESTANDING})
target_include_directories(speech_work PRIVATE ${vectors}
    ${PROJECT_SOURCE_DIR}/test)
target_link_libraries(speech_work PRIVATE smlm_speech smlm_speech_gsm smlm_kinds
    ${SMLM_ARM_RUNTIMES}/lib/libc.a
    ${SMLM_ARM_RUNTIMES}/lib/libclang_rt.builtins.a)
target_link_options(speech_work PRIVATE -nostdlib --ld-path=${SMLM_LLD}
    -Wl,-T,${memory} -Wl,-T,${arm_m}/qualify_float_helpers.ld -Wl,--gc-sections)
set_target_properties(speech_work PROPERTIES SUFFIX .elf
    LINK_DEPENDS "${memory};${arm_m}/qualify_float_helpers.ld")
add_test(NAME qemu_speech_work COMMAND ${SMLM_RUBY}
    ${PROJECT_SOURCE_DIR}/ports/an547/qemu_run.rb --qemu ${SMLM_QEMU}
    --machine mps2-an386 --argument=-icount --argument=shift=0,sleep=off,align=off
    --timeout 60 --expect-status 0
    --log ${CMAKE_CURRENT_BINARY_DIR}/speech_work.log $<TARGET_FILE:speech_work>)

set(SMLM_APP_IMAGES "" CACHE FILEPATH
    "The app test's programs, app_images.c as app_images.rb wrote it")
set(SMLM_ZEPHYR_CORE arm)
include(${PROJECT_SOURCE_DIR}/ports/zephyr/archives.cmake)
# The evidence of the bound of the engine thread's stack there.
include(${PROJECT_SOURCE_DIR}/ports/arm-m/stack_bound.cmake)
smlm_stack_ir(smlmicro)
if(SMLM_APP_IMAGES)
	include(${CMAKE_CURRENT_SOURCE_DIR}/app.cmake)
endif()
