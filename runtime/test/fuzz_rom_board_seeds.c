/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */
/*
 * Writes the seed corpus of fuzz_rom_board into the directory that is named: a load and
 * a stop whose loader is honest, installations, whole and broken off at a step, text
 * before an answer, answers of another command, of another chip and with a refusal, a
 * report, and an old answer.
 */

#include <stdio.h>
#include <string.h>

#include "fuzz_rom_board.h"

#define	HONEST	"\x80"
#define	OTHER_CHIP							\
	"\x22\xC0\x01\x14\x18\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\x05\0\0\0"	\
	"\0\0\0\0\0\0\0\0\xC0"
/* A refusal of the first watchdog's first write. */
#define	REFUSAL	"\x0E\xC0\x01\x09\x04\0\0\0\0\0\x01\x05\0\0\xC0"
/* A digest that is not the file's. */
#define	OTHER_DIGEST							\
	"\x2E\xC0\x01\x13\x24\0\0\0\0\0" "0123456789abcdef0123456789abcdef"	\
	"\0\0\0\0\xC0"
#define	REPORT	"\nsmlmicro 00000002 0.1 A board\nnone\nend\n"
/* What a program says, between two reports. */
#define	SPEAKS	"text 5ab8b3c6 0000000000000000 00000000 =a \\\\ \\n\\x1b\n"	\
	"count 32da2c3d 0000000000000001\n"

static int
write_seed(const char *directory, const char *name, const char *bytes,
    size_t count)
{
	char path[1024];
	FILE *f;
	size_t wrote;

	(void)snprintf(path, sizeof(path), "%s/%s", directory, name);
	f = fopen(path, "wb");
	if (f == NULL)
		return (1);
	wrote = fwrite(bytes, 1, count, f);
	return (fclose(f) != 0 || wrote != count);
}

#define	SEED(name, bytes) \
	write_seed(argv[1], (name), (bytes), sizeof(bytes) - 1)

int
main(int argc, char **argv)
{
	int bad;

	if (argc != 2)
		return (2);
	bad = SEED("load", "\0");
	bad |= SEED("stop", "\x01");
	bad |= SEED("text", "\0" "\x8C" "ESP-ROM\r\n\xC0\xDB\xC0" HONEST HONEST);
	bad |= SEED("chip", "\0" HONEST OTHER_CHIP);
	bad |= SEED("refused", "\0" HONEST HONEST REFUSAL);
	bad |= SEED("report", "\x03" HONEST HONEST HONEST REPORT);
	bad |= SEED("speaks", "\x03" HONEST HONEST HONEST REPORT SPEAKS REPORT);
	bad |= SEED("stale", "\x05\x25" "\xC0\x01\x08\x04\0\0\0\0\0\0\0\0\0\xC0" "smlmicro" HONEST);
	bad |= SEED("install", "\x08");
	bad |= SEED("install_lost", "\x08\x64" HONEST HONEST HONEST);
	bad |= SEED("install_chip", "\x08\x01" OTHER_CHIP);
	bad |= SEED("install_digest", "\x08\xFE" OTHER_DIGEST);
	bad |= SEED("install_write", "\x08\xFE" HONEST HONEST HONEST "\x02\xC0\xC0");
	bad |= SEED("install_whole", "\x08\xFF" "\x02\xC0\xC0" HONEST);
	return (bad);
}
