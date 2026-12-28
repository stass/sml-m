/* SPDX-License-Identifier: BSD-2-Clause */

/*
 * A firmware that fails, for what a board alone shows of the watchdog.  Twenty seconds after
 * a start the engine's thread feeds no more: with SMLM_FAILS_BUSY it runs on and every
 * interrupt is served, with SMLM_FAILS_MASKED it runs on and none is, and with
 * SMLM_FAILS_HALTED the processor faults.  A start that the watchdog brought does not fail
 * again, so its report can be read and a program loaded.
 */

#include <esp_rom_sys.h>
#include <zephyr/kernel.h>

enum { FAILS_AFTER_MS = 20000, OWN_WATCHDOG = 0x08 };

void	__real_smlm_zephyr_watchdog_feed(void);
void	__wrap_smlm_zephyr_watchdog_feed(void);

void
__wrap_smlm_zephyr_watchdog_feed(void)
{
	if (k_uptime_get() < FAILS_AFTER_MS ||
	    esp_rom_get_reset_reason(0) == OWN_WATCHDOG) {
		__real_smlm_zephyr_watchdog_feed();
		return;
	}
#if defined(SMLM_FAILS_MASKED)
	(void)irq_lock();
#elif defined(SMLM_FAILS_HALTED)
	__builtin_trap();
#elif !defined(SMLM_FAILS_BUSY)
#error "no way to fail is named"
#endif
	for (;;)
		k_busy_wait(1000);
}
