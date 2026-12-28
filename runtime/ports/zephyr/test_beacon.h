/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */


/*
 * The radio beside a test on a board that has no runner (firmware/test_beacon.c), under
 * the runtime's compiler and Zephyr's both.
 */

#ifndef SMLM_ZEPHYR_TEST_BEACON_H
#define	SMLM_ZEPHYR_TEST_BEACON_H

/* The radio advertises from here on, as often as it may, if the firmware has one. */
void	smlm_test_beacon(void);

#endif /* !SMLM_ZEPHYR_TEST_BEACON_H */
