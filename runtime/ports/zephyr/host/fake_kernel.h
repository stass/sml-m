/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of a kernel as the port's glue calls, for its tests on a host: a
 * count of ticks that moves only while a thread waits, semaphores, a timer and a
 * thread.  The names and what they do are the kernel's own, so that the glue
 * is compiled unchanged; nothing here is Zephyr's code.
 *
 * A timer's handler and the test's publisher run where an interrupt would:
 * when the count reaches their time in a wait, or, for the publisher, at the
 * entry of the next wait.
 */

#ifndef SMLM_FAKE_KERNEL_H
#define	SMLM_FAKE_KERNEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define	CONFIG_SYS_CLOCK_TICKS_PER_SEC	31250
#define	ARG_UNUSED(x)			((void)(x))
#define	CONTAINER_OF(member, type, field)	\
	((type *)(void *)((char *)(member) - offsetof(type, field)))

/* A wait: none, for good, or until a tick, which is held as -2 - tick. */
typedef struct {
	int64_t	ticks;
} k_timeout_t;

#define	K_NO_WAIT		((k_timeout_t){ 0 })
#define	K_FOREVER		((k_timeout_t){ -1 })
#define	K_TIMEOUT_ABS_TICKS(t)	\
	((k_timeout_t){ -2 - ((int64_t)(t) < 0 ? 0 : (int64_t)(t)) })

static inline int64_t
k_ms_to_ticks_ceil64(int64_t ms)
{
	return ((ms * CONFIG_SYS_CLOCK_TICKS_PER_SEC + 999) / 1000);
}

struct k_sem {
	unsigned int	count;
	unsigned int	limit;
};

struct k_timer {
	void	(*expired)(struct k_timer *timer);
	bool	running;
	int64_t	at;
};

/* An item of the system's work queue, and what waits for one. */
struct k_work {
	void	(*handler)(struct k_work *work);
};
struct k_work_sync {
	bool	unused;
};

#define	K_WORK_DEFINE(name, function)	\
	struct k_work name = { .handler = (function) }
#define	K_SEM_DEFINE(name, initial, most)	\
	struct k_sem name = { .count = (initial), .limit = (most) }
#define	K_TIMER_DEFINE(name, handler, stopped)	\
	struct k_timer name = { .expired = (handler) }

/* In milliseconds, a part of a tick being a whole one. */
#define	K_TIMEOUT_ABS_MS(t)	K_TIMEOUT_ABS_TICKS(			\
	((int64_t)(t) * CONFIG_SYS_CLOCK_TICKS_PER_SEC + 999) / 1000)

typedef void	k_thread_entry_t(void *a, void *b, void *c);

/* A thread, whose stack is the host's own. */
struct k_thread {
	k_thread_entry_t	*entry;
	int			 priority;
};
typedef struct k_thread *k_tid_t;
typedef uint8_t	k_thread_stack_t;

/* The kernel's idle thread has the priority behind it. */
#define	K_LOWEST_APPLICATION_THREAD_PRIO	14
#define	K_THREAD_STACK_DEFINE(name, bytes)	k_thread_stack_t name[bytes]
#define	K_THREAD_STACK_SIZEOF(name)		sizeof(name)

k_tid_t	k_thread_create(struct k_thread *thread, k_thread_stack_t *stack,
	    size_t bytes, k_thread_entry_t *entry, void *a, void *b, void *c,
	    int priority, uint32_t options, k_timeout_t delay);
int	k_thread_name_set(k_tid_t thread, const char *name);
void	k_thread_start(k_tid_t thread);
void	k_sched_lock(void);
void	k_sched_unlock(void);

int64_t	k_uptime_get(void);
int64_t	k_uptime_ticks(void);
void	k_sem_give(struct k_sem *sem);
int	k_sem_take(struct k_sem *sem, k_timeout_t timeout);
int	k_work_submit(struct k_work *work);
bool	k_work_flush(struct k_work *work, struct k_work_sync *sync);
void	k_timer_start(struct k_timer *timer, k_timeout_t at,
	    k_timeout_t period);
void	k_timer_stop(struct k_timer *timer);
int64_t	k_timer_remaining_ticks(const struct k_timer *timer);

#define	ARRAY_SIZE(a)	(sizeof(a) / sizeof((a)[0]))

/* What the kernel runs before the engine thread; the test runs it. */
#define	SYS_INIT(function, level, priority)	\
	int (*const smlm_fake_init)(void) = (function)
extern int	(*const smlm_fake_init)(void);

[[noreturn]] void	k_panic(void);

struct device {
	uint32_t	number;
};

/* The devicetree's one node; a property's elements are its driver's fake's. */
#define	DT_PATH(node)		node
#define	DT_FOREACH_PROP_ELEM(node, property, each)	\
	SMLM_FAKE_EACH_##property(node, each)
#define	DT_NODE_HAS_PROP(node, property)	SMLM_FAKE_HAS_##property

#endif /* SMLM_FAKE_KERNEL_H */
