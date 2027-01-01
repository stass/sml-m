/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* A seed of the flash's chokepoint: a command sent by the flash's interface. */

void
send(uint8_t byte)
{
	ssi_hw->dr0 = byte;
}
