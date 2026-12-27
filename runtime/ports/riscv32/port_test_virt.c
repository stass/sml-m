/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * This port's side of the ports' shared tests (port_test.h), and their
 * firmware's entry.  The port's third timer plays the device.
 */

#include "port_test.h"
#include "virt.h"

const uint32_t smlm_port_test_ms = SMLM_VIRT_TICK_HZ / 1000;
const bool smlm_port_test_board_clock = false;
const bool smlm_port_test_idle_keeps_mask = true;

uint64_t
smlm_port_test_now(void)
{
	return (smlm_virt_now());
}

void
smlm_port_test_doorbell_ring(void)
{
	smlm_virt_doorbell_ring();
}

void
smlm_port_test_doorbell_clear(void)
{
	smlm_virt_doorbell_clear();
}

void
smlm_port_test_idle_until(uint64_t wake)
{
	smlm_virt_idle_until(wake);
}

bool
smlm_port_test_post(uint32_t queue, const smlm_event_t *event)
{
	return (smlm_virt_post(queue, event));
}

void
smlm_port_test_quiesce(void)
{
	smlm_virt_quiesce();
}

smlm_err
smlm_port_test_init(smlm_engine_t **out, const smlm_config_t *config)
{
	size_t fast = smlm_required(config, SMLM_MEMORY_FAST);
	size_t normal = smlm_required(config, SMLM_MEMORY_NORMAL);
	smlm_virt_arena_t place = smlm_virt_arenas();
	const smlm_arena_t arenas[] = {
		{ place.fast, fast, SMLM_MEMORY_FAST },
		{ place.normal, normal, SMLM_MEMORY_NORMAL },
	};

	if (fast > place.fast_bytes || normal > place.normal_bytes)
		return (SMLM_ERR_ARENA_SIZE);
	return (smlm_virt_init(out, arenas, 2, config));
}

void
smlm_port_test_device_at(uint64_t at)
{
	smlm_virt_timer_set(SMLM_VIRT_TIMER_DEVICE, at);
	smlm_virt_timers_enable();
}

bool
smlm_port_test_device_fired(void)
{
	bool fired = smlm_virt_timer_due(SMLM_VIRT_TIMER_DEVICE);

	smlm_virt_timer_set(SMLM_VIRT_TIMER_DEVICE, SMLM_NEVER);
	return (fired);
}

void
smlm_port_test_device_off(void)
{
	smlm_virt_timer_set(SMLM_VIRT_TIMER_DEVICE, SMLM_NEVER);
}

/* A timer set for a time that never comes, and the interrupt enabled. */
bool
smlm_port_test_source_on(uint32_t number)
{
	switch (number) {
	case 0:
		smlm_virt_timer_set(SMLM_VIRT_TIMER_DEVICE, SMLM_NEVER - 1);
		return (true);
	case 1:
		smlm_virt_timers_enable();
		return (true);
	default:
		return (false);
	}
}

void
smlm_port_test_sources_off(void)
{
	smlm_virt_quiesce();
}

bool
smlm_port_test_quiet(void)
{
	return (smlm_virt_quiet());
}

/* No watchdog runs. */
void
smlm_port_test_pass(void)
{
}

void
smlm_port_test_say(const char *line)
{
	smlm_virt_puts(line);
	smlm_virt_puts("\n");
}

void
smlm_virt_device_irq(void)
{
	smlm_port_test_device_irq();
}

int
smlm_virt_main(void)
{
	return (smlm_port_test_run() ? SMLM_VIRT_EXIT_PASS :
	    SMLM_VIRT_EXIT_FAIL);
}
