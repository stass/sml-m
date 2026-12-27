/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The RISC-V build's own interface, private to runtime/ports/riscv32: the
 * devices of QEMU's virt machine that it touches, the console, the end of a run
 * and the arenas the linker script places.  Addresses and fields are of QEMU's
 * model of the machine (hw/riscv/virt.c, hw/intc/riscv_aclint.c,
 * hw/misc/sifive_test.c, hw/char/serial.c).
 */

#ifndef SMLM_VIRT_H
#define	SMLM_VIRT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "smlmicro.h"

/* A run's status: a test passed, failed, or the core faulted. */
enum {
	SMLM_VIRT_EXIT_PASS = 0,
	SMLM_VIRT_EXIT_FAIL = 1,
	SMLM_VIRT_EXIT_FAULT = 3,
};

/* The machine timer's count, which QEMU derives from its host's clock. */
enum { SMLM_VIRT_TICK_HZ = 10000000 };

/*
 * The three timers that the port makes of the core's one comparator: the
 * engine's alarm, the idle's wake, and one left to a firmware as a device.  A
 * timer that has reached its time stays due until it is set again.
 */
typedef enum {
	SMLM_VIRT_TIMER_ALARM,
	SMLM_VIRT_TIMER_WAKE,
	SMLM_VIRT_TIMER_DEVICE,
	SMLM_VIRT_TIMERS,
} smlm_virt_timer_t;

/* The arenas that the linker script places. */
typedef struct {
	void	*fast;
	size_t	 fast_bytes;
	void	*normal;
	size_t	 normal_bytes;
} smlm_virt_arena_t;

smlm_virt_arena_t	smlm_virt_arenas(void);

void	smlm_virt_write(const char *text, size_t length);
void	smlm_virt_puts(const char *text);
void	smlm_virt_put_hex(uint32_t value);
[[noreturn]] void	smlm_virt_exit(int status);

/* Masks interrupts and returns what smlm_virt_unmask puts back. */
static inline uint32_t
smlm_virt_mask(void)
{
	uint32_t status;

	__asm__ volatile ("csrrci %0, mstatus, 8" : "=r"(status) : : "memory");
	return (status);
}

static inline void
smlm_virt_unmask(uint32_t status)
{
	__asm__ volatile ("csrs mstatus, %0" : : "r"(status & 8) : "memory");
}

/*
 * The engine's clock and alarm.  smlm_virt_init is the one way to an engine in
 * real time, and smlm_virt_init_scripted to one on the scripted mode's port,
 * whose alarm never fires.  Both refuse with SMLM_ERR_PORT a second engine, and
 * one on a machine that is not quiet: a timer set, or an interrupt enabled.
 *
 * smlm_virt_quiesce turns every timer and interrupt off and forgets the engine.
 * smlm_virt_post, from a handler or the thread, posts to the engine with
 * interrupts masked; false, posting nothing, without one.
 */
smlm_err	smlm_virt_init(smlm_engine_t **out, const smlm_arena_t arenas[],
		    size_t count, const smlm_config_t *config);
smlm_err	smlm_virt_init_scripted(smlm_engine_t **out,
		    const smlm_arena_t arenas[], size_t count,
		    const smlm_config_t *config, const smlm_port_t *port);
void		smlm_virt_quiesce(void);
bool		smlm_virt_quiet(void);
bool		smlm_virt_post(uint32_t queue, const smlm_event_t *event);
uint64_t	smlm_virt_now(void);

/* Sets a timer for a time, at once for one that has passed; off at SMLM_NEVER. */
void		smlm_virt_timer_set(smlm_virt_timer_t timer, uint64_t at);

/* Whether the timer is set and has reached its time. */
bool		smlm_virt_timer_due(smlm_virt_timer_t timer);

/* Turns on the machine timer's interrupt, for a firmware with no engine. */
void		smlm_virt_timers_enable(void);

/*
 * The host loop's doorbell and idle.  The idle returns at once if the doorbell
 * has rung since the last clear or the clock has reached wake, and otherwise
 * sleeps until one of them or any interrupt.
 */
void		smlm_virt_doorbell_ring(void);
void		smlm_virt_doorbell_clear(void);
void		smlm_virt_idle_until(uint64_t wake);

/*
 * The handler of the device's timer, which has to set it again or turn it off.
 * A firmware that uses the timer defines it, in an object file that it links.
 */
void		smlm_virt_device_irq(void);

/* The firmware's program: its return ends the run with that status. */
int		smlm_virt_main(void);

#endif /* !SMLM_VIRT_H */
