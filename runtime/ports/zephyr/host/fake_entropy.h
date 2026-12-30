/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of Zephyr's entropy interface as the port's start of chance calls, for its
 * test on a host.  The names and what they do are
 * the kernel's own, so that the port is compiled unchanged; nothing here is Zephyr's
 * code.
 */

#ifndef SMLM_FAKE_ENTROPY_H
#define	SMLM_FAKE_ENTROPY_H

#include "fake_kernel.h"

/* The devicetree's entropy device. */
extern const struct device	smlm_fake_entropy;
#define	DT_CHOSEN(name)		name
#define	DEVICE_DT_GET(node)	(&smlm_fake_entropy)

bool	device_is_ready(const struct device *dev);

/* The first fills the buffer or fails, and may wait; the second waits for a flag alone. */
int	entropy_get_entropy(const struct device *dev, uint8_t *buffer,
	    uint16_t length);
int	entropy_get_entropy_isr(const struct device *dev, uint8_t *buffer,
	    uint16_t length, uint32_t flags);

#endif /* !SMLM_FAKE_ENTROPY_H */
