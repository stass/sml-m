/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What the nRF52840's devicetree and kernel must be for the port. */

#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include "board.h"
#include "channel_pad.h"
#ifdef CONFIG_SMLMICRO_READY
#include <hal/nrf_power.h>

#include "smlm_zephyr_ready.h"
#endif

/*
 * A tick is one of the counter that counts while the chip sleeps: a faster
 * kernel would name times that the counter cannot tell apart.
 */
BUILD_ASSERT(CONFIG_SYS_CLOCK_TICKS_PER_SEC ==
    DT_PROP(DT_NODELABEL(rtc1), clock_frequency), "the kernel's tick");

#ifdef CONFIG_SMLMICRO_PINS
#define	PORT(n)		DT_PHANDLE_BY_IDX(DT_PATH(zephyr_user), ports, n)
BUILD_ASSERT(DT_PROP_LEN(DT_PATH(zephyr_user), ports) == 2 &&
    DT_PROP(PORT(0), port) == 0 && DT_PROP(PORT(1), port) == 1,
    "the devicetree's ports");
#endif

#ifdef CONFIG_PWM
/*
 * The devicetree's channels are the outputs of the board's table, in its order,
 * each held high, which is dark, from the first configuration of its pad on.
 */
#define	DARK_CHANNEL_IS(n, pad)						\
	(CHANNEL_IS(n, pad) && DT_PROP(CHANNEL_GROUP(n), nordic_invert))

BUILD_ASSERT(DT_PROP_LEN(DT_PATH(zephyr_user), pwms) ==
    SMLM_ZEPHYR_PWM_OUTPUTS, "the devicetree's PWM channels");
BUILD_ASSERT(DARK_CHANNEL_IS(0, SMLM_ZEPHYR_LD2_RED), "the red PWM channel");
BUILD_ASSERT(DARK_CHANNEL_IS(1, SMLM_ZEPHYR_LD2_GREEN), "the green PWM channel");
BUILD_ASSERT(DARK_CHANNEL_IS(2, SMLM_ZEPHYR_LD2_BLUE), "the blue PWM channel");
#endif

#ifdef CONFIG_SMLMICRO_READY
/*
 * A register that keeps its value over a reset by software.  The delivered loader
 * goes by it where its bits 7 to 3 are 10101 and leaves it alone elsewhere.
 */
#define	KEPT		1	/* GPREGRET2 */
#define	OUR_RESET	0x5C

smlm_zephyr_start_t
smlm_zephyr_board_start(void)
{
	const uint32_t reasons = nrf_power_resetreas_get(NRF_POWER);
	/* A core that locks up is reset at once, before the watchdog would. */
	const uint32_t failure = NRF_POWER_RESETREAS_DOG_MASK |
	    NRF_POWER_RESETREAS_LOCKUP_MASK;
	const uint32_t named = NRF_POWER_RESETREAS_RESETPIN_MASK |
	    failure | NRF_POWER_RESETREAS_SREQ_MASK;
	const bool ours = nrf_power_gpregret_get(NRF_POWER, KEPT) == OUR_RESET;

	nrf_power_resetreas_clear(NRF_POWER, reasons);
	nrf_power_gpregret_set(NRF_POWER, KEPT, 0);
	/* The chip records no reason for a start by power. */
	return ((smlm_zephyr_start_t){ .power = reasons == 0,
	    .pin = (reasons & NRF_POWER_RESETREAS_RESETPIN_MASK) != 0,
	    .watchdog = (reasons & failure) != 0,
	    .software = (reasons & NRF_POWER_RESETREAS_SREQ_MASK) != 0,
	    .other = (reasons & ~named) != 0, .ours = ours });
}

void
smlm_zephyr_restart(void)
{
	nrf_power_gpregret_set(NRF_POWER, KEPT, OUR_RESET);
	smlm_zephyr_reset_now();
}
#endif
