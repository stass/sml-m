# SPDX-License-Identifier: BSD-2-Clause
#
# The glue of an Arm Cortex-M core.

set(smlm_core_sources ${smlm_core}/core.c ${smlm_core}/memory.c)
set(smlm_core_includes)
# The archives pass f32 values in the FPU's registers.
set(smlm_core_needs FP_HARDABI ARM_MPU HW_STACK_PROTECTION EXTRA_EXCEPTION_INFO)
# A handler that runs while the kernel masks interrupts, a core that may not
# write the board's registers, and a switch that saves registers on a thread's
# stack, where the stack's bound does not count them.
set(smlm_core_excludes ZERO_LATENCY_IRQS TRUSTED_EXECUTION_NONSECURE USE_SWITCH)
# What ends a thread that overruns its stack: the core's limit register, or on
# a core without one a guard of the memory protection unit's.
set(smlm_core_needs_one_of BUILTIN_STACK_GUARD MPU_STACK_GUARD)
# Our archives' enumerated types have the width of an int and Zephyr's
# the least that holds them.  No interface between the two has one.
zephyr_ld_options(-Wl,--no-enum-size-warning)
