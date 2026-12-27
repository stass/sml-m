/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Behind a reset by software the board starts twice: its first start resets it once
 * more, and the second goes on.  The runner's reset line has brought this life of the
 * firmware, by a reset of the firmware's own.  The life before came from the
 * debugger's reset, and its count holds only where the board had this firmware
 * already: a load writes over the counts.
 *
 * The first start's reset is to be made in constant latency, which it awaits by the
 * chip's status.  So early a start has set nothing of the chip up, and the case fails
 * where the status does not come.
 */

#include "port_test.h"
#include "test_source.h"
#include "test_starts.h"

/* No source fires. */
void
smlm_port_test_device_irq(void)
{
}

bool
smlm_port_test_run(void)
{
	const smlm_zephyr_starts_t starts = smlm_zephyr_starts();

	smlm_port_test_value("starts", "last life", starts.before);
	smlm_port_test_value("starts", "this life", starts.now);
	smlm_port_test_value("starts", "latency reads", starts.latency_reads);
	return (smlm_port_test_report("starts", starts.now == 2) &&
	    smlm_port_test_report("constant_latency",
	    starts.latency_reads != SMLM_ZEPHYR_LATENCY_NEVER));
}
