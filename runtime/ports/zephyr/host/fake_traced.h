/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The kernel that says of itself what runs, for the test of glue/time_kept.c. */

#ifndef SMLM_FAKE_TRACED_H
#define	SMLM_FAKE_TRACED_H

#include <stdbool.h>
#include <stdint.h>

#define	BUILD_ASSERT(condition, text)	static_assert(condition, text)
#define	IS_ENABLED(option)		(option)
#define	CONFIG_TRACING_USER		1
#define	CONFIG_TRACING_ISR		1
#define	CONFIG_TRACING_THREAD		1

/* The kernel's idle thread has the priority behind it. */
#define	K_LOWEST_APPLICATION_THREAD_PRIO	14

typedef const int	*k_tid_t;	/* its priority */

unsigned int	irq_lock(void);
void		irq_unlock(unsigned int key);
uint32_t	k_cycle_get_32(void);
uint32_t	sys_clock_hw_cycles_per_sec(void);
k_tid_t		k_current_get(void);
int		k_thread_priority_get(k_tid_t thread);
uint64_t	k_cyc_to_ms_ceil64(uint64_t ticks);

/* What it calls: tracing_user.h. */
void	sys_trace_isr_enter_user(void);
void	sys_trace_isr_exit_user(void);
void	sys_trace_thread_switched_in_user(void);

/* How many interrupts and faults the core is in. */
struct fake_core { uint32_t nested; };
struct fake_core	*arch_curr_cpu(void);

/* The scheduler's function, which the Xtensa core calls behind an interrupt or a fault. */
void	*__real_z_get_next_switch_handle(void *interrupted);
void	*__wrap_z_get_next_switch_handle(void *interrupted);

#endif /* !SMLM_FAKE_TRACED_H */
