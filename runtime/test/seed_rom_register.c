/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A write of a register that no operation names, which must not compile: by an
 * address (SEED_ADDRESS), and by an operation that is made here (SEED_OPERATION).
 */

#include "rom_command.h"

bool	seed_rom_register(rom_command_t *out);

bool
seed_rom_register(rom_command_t *out)
{
#ifdef SEED_ADDRESS
	return (rom_command_register(out, 0x60007000, 0));
#else
	const rom_operation_t burn = { 1, { { 0x60007000, 1, 1 } } };

	return (rom_command_register(out, &burn, 0));
#endif
}
