/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The bound on the USB host's control requests (control.h) on the host:
 * over every request type and request and the lengths about each bound, the
 * one request with data from the host that is admitted is the line coding of
 * seven bytes, and every request without such data is admitted, but for one to an
 * endpoint that the device has not: 0 and 2 each way, and 1 to the host, are those
 * it has.  The test fails with each seed: a request whose direction nobody looks
 * at, and one whose endpoint.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "control.h"

static const uint16_t lengths[] = { 0, 1, 2, 6, 7, 8, 63, 64, 65, 255, 256,
    256 + 7, 0xffff };

/* What the request must get, stated apart from the code under test. */
static bool
wanted(unsigned type, unsigned request, unsigned index, uint16_t length)
{
	if (type % 32 == 2 && index != 0 && index != 128 && index != 2 &&
	    index != 129 && index != 130)
		return (false);
	if (type >= 128 || length == 0)
		return (true);
	return (type == 33 && request == 32 && length == 7);
}

int
main(void)
{
	unsigned wrong = 0;

	for (unsigned type = 0; type < 256; type++)
		for (unsigned request = 0; request < 256; request++)
			for (size_t i = 0;
			    i < sizeof(lengths) / sizeof(lengths[0]); i++) {
				const uint8_t setup[SMLM_RP2040_SETUP_BYTES] = {
				    [0] = (uint8_t)type, [1] = (uint8_t)request,
				    [6] = (uint8_t)lengths[i],
				    [7] = (uint8_t)(lengths[i] >> 8) };

				wrong += smlm_rp2040_setup_admitted(setup) !=
				    wanted(type, request, 0, lengths[i]);
			}
	for (unsigned type = 0; type < 256; type++)
		for (unsigned index = 0; index < 256; index++)
			for (unsigned request = 0; request < 4; request++) {
				const uint8_t setup[SMLM_RP2040_SETUP_BYTES] = {
				    [0] = (uint8_t)type, [1] = (uint8_t)request,
				    [4] = (uint8_t)index };

				wrong += smlm_rp2040_setup_admitted(setup) !=
				    wanted(type, request, index, 0);
			}
	if (wrong != 0)
		printf("%u requests judged wrongly\n", wrong);
	return (wrong != 0);
}
