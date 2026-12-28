/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Writes the seed corpus of the container fuzz target (fuzz_container.h),
 * every sample of container_samples.h and an app of each program of
 * spec/isa that fits one, with a process class, and the apps of
 * exchange_samples.h, one new file each under the directory its command line
 * names.
 */

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "assembly.h"
#include "container_samples.h"
#include "exchange_samples.h"
#include "fixture_hex.h"
#include "sample_devices.h"
#include "smlm_admission_vectors.h"

/* Writes the size bytes at image to the new file name under dir. */
static bool
write_seed(const char *dir, const char *name, const uint8_t *image,
    size_t size)
{
	char path[1024];
	FILE *file;
	int n;

	n = snprintf(path, sizeof(path), "%s/%s", dir, name);
	if (n < 0 || (size_t)n >= sizeof(path)) {
		fprintf(stderr, "fuzz_container_seeds: path of %s too long\n",
		    name);
		return (false);
	}
	file = fopen(path, "wbx");
	if (file == NULL) {
		perror(path);
		return (false);
	}
	if (fwrite(image, 1, size, file) != size) {
		perror(path);
		fclose(file);
		return (false);
	}
	if (fclose(file) != 0) {
		perror(path);
		return (false);
	}
	return (true);
}

/* An app whose requests the target's board admits, or not for another pin. */
static size_t
asking_app(const char *pin, uint8_t image[SMLM_SAMPLE_MAX])
{
	const smlm_sample_need_t needs[] = {
		{ .kind = PIN_BYTES, .field = "led", .asked = pin, .end = 4 },
		{ .kind = BUS_BYTES, .field = "bus", .asked = "I2C0", .end = 1,
		    .values = bus_values, .value_count = 2 } };
	const smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = 64,
	    SMLM_STARTS(1), .needs = 2 };
	const uint8_t table[] = { 0, 0, 0, 15 };
	smlm_asm_t code = { .size = 0 };

	smlm_op_ret(&code, 0, 0);
	return (smlm_sample_devices_app(code.bytes, smlm_asm_finish(&code),
	    table, sizeof(table), &class, 1, needs, image));
}

/* An app with two parts of one bus, the second with the pad of that name. */
static size_t
parts_app(const char *pad, uint8_t image[SMLM_SAMPLE_MAX])
{
	const size_t bytes = strlen(pad);
	const int64_t first[] = { SMLM_SAMPLE_STRING(2), SMLM_SAMPLE_STRING(2) };
	const int64_t second[] = { SMLM_SAMPLE_STRING(0),
	    SMLM_SAMPLE_STRING((int64_t)bytes) };
	const smlm_sample_need_t needs[] = {
		{ .kind = PART_BYTES, .field = "knob", .asked = "SPI", .end = 1,
		    .values = first, .value_count = 2,
		    .strings = (const uint8_t *)"abD7", .strings_bytes = 4 },
		{ .kind = PART_BYTES, .field = "dial", .asked = "SPI", .end = 1,
		    .values = second, .value_count = 2,
		    .strings = (const uint8_t *)pad,
		    .strings_bytes = (uint32_t)bytes } };
	const smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = 64,
	    SMLM_STARTS(1), .needs = 2 };
	const uint8_t table[] = { 0, 0, 0, 15 };
	smlm_asm_t code = { .size = 0 };

	smlm_op_ret(&code, 0, 0);
	return (smlm_sample_devices_app(code.bytes, smlm_asm_finish(&code),
	    table, sizeof(table), &class, 1, needs, image));
}

/*
 * An app with a line on the pad of the first name, which its driver reads, and on
 * that of the second, if it has bytes, and an input pin.
 */
static size_t
line_app(const char *read, const char *second, uint8_t image[SMLM_SAMPLE_MAX])
{
	char both[2 * SMLM_NAME_BYTES_MAX + 1];
	const int bytes = snprintf(both, sizeof(both), "%s%s", read, second);
	const int64_t names[] = { SMLM_SAMPLE_STRING((int64_t)strlen(read)),
	    SMLM_SAMPLE_STRING((int64_t)strlen(second)) };
	const int64_t pull[] = { 0 };
	const smlm_sample_need_t needs[] = {
		{ .kind = LINE_BYTES, .field = "echo", .asked = "LINE", .end = 1,
		    .values = names, .value_count = 2,
		    .strings = (const uint8_t *)both,
		    .strings_bytes = (uint32_t)bytes },
		{ .kind = INPUT_BYTES, .field = "key", .asked = "D5", .end = 1,
		    .values = pull, .value_count = 1 } };
	const smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = 64,
	    SMLM_STARTS(1), .needs = 2 };
	const uint8_t table[] = { 0, 0, 0, 15 };
	smlm_asm_t code = { .size = 0 };

	smlm_op_ret(&code, 0, 0);
	return (smlm_sample_devices_app(code.bytes, smlm_asm_finish(&code),
	    table, sizeof(table), &class, 1, needs, image));
}

/*
 * An app with a note in a field and one as a setting, which starts with first.
 */
static size_t
noting_app(char first, uint8_t image[SMLM_SAMPLE_MAX])
{
	const int64_t lengths[][2] = { { 7, SMLM_SAMPLE_STRING(5) },
	    { 20, SMLM_SAMPLE_STRING(1) } };
	const uint8_t text = (uint8_t)first;
	const smlm_sample_need_t needs[] = {
		{ .kind = NOTE_BYTES, .field = "note", .asked = "NOTE",
		    .end = 1, .values = lengths[0], .value_count = 2,
		    .strings = (const uint8_t *)"hello", .strings_bytes = 5 },
		{ .kind = NOTE_BYTES, .field = "note", .asked = "NOTE",
		    .end = 1, .values = lengths[1], .value_count = 2,
		    .strings = &text, .strings_bytes = 1 } };
	const smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = 64,
	    SMLM_STARTS(1), .needs = 1 };
	const uint8_t table[] = { 0, 0, 0, 15 };
	smlm_asm_t code = { .size = 0 };

	smlm_op_ret(&code, 0, 0);
	return (smlm_sample_settings_app(code.bytes, smlm_asm_finish(&code),
	    table, sizeof(table), &class, 1, needs, 1, 0, image));
}

/*
 * An app of a class that starts and of one into whose slots a program spawns,
 * whose processes share a heap of share bytes at the most, or state one for 0.
 */
static size_t
spawning_app(uint32_t share, uint8_t image[SMLM_SAMPLE_MAX])
{
	const smlm_class_t classes[] = {
		{ .stack_bytes = 64, .heap_space_bytes = 64, SMLM_STARTS(1) },
		{ .stack_bytes = 64, .heap_space_bytes = share != 0 ?
		    share : 64, .shares_heap = share != 0,
		    SMLM_SPAWNED(3) },
	};
	const uint8_t table[] = { 0, 0, 0, 15 };
	smlm_asm_t code = { .size = 0 };

	smlm_op_ret(&code, 0, 0);
	return (smlm_sample_app(code.bytes, smlm_asm_finish(&code), table,
	    sizeof(table), classes, 2, image));
}

int
main(int argc, char *argv[])
{
	/* One that is free, the first part's, the bus's own and none. */
	static const struct {
		const char	*name, *seed;
	} pads[] = { { "D5", "parts" }, { "LED", "parts_one_pin" },
		{ "D4", "parts_own_bus" }, { "D9", "parts_no_pad" } };
	/*
	 * One that can be read, with a second pad and without; none, with one; one
	 * with another pull, one whose input not every policy lets a request name,
	 * and one that is an output alone.
	 */
	static const struct {
		const char	*read, *second, *seed;
	} lines[] = { { "D7", "D4", "line" }, { "D7", "", "line_one_pad" },
		{ "", "D4", "line_no_pad" }, { "D5", "", "line_no_pull" },
		{ "LED", "", "line_not_named" }, { "D4", "", "line_no_input" } };
	const smlm_class_t app = { .stack_bytes = 1024,
	    .heap_space_bytes = 256, .scratch_bytes = 64, .start = 3,
	    .slots = 3, .memory = SMLM_IMAGE_PROCESS_MEMORY_FAST };
	const smlm_named_sample_t *samples;
	uint8_t image[SMLM_SAMPLE_MAX];
	char name[32];
	size_t count, size;
	smlm_exchanges_t exchanges;

	if (argc != 2) {
		fprintf(stderr, "usage: fuzz_container_seeds DIRECTORY\n");
		return (2);
	}
	samples = smlm_samples(&count);
	for (size_t i = 0; i < count; i++) {
		size = smlm_sample_encode(&samples[i].sample, image);
		if (!write_seed(argv[1], samples[i].name, image, size))
			return (1);
	}
	for (size_t i = 0; i < sizeof(smlm_vectors) / sizeof(smlm_vectors[0]);
	    i++) {
		const smlm_vector_t *v = &smlm_vectors[i];

		size = smlm_sample_app(v->code, v->code_bytes, v->table,
		    v->table_bytes, &app, 1, image);
		(void)snprintf(name, sizeof(name), "app_%zu", i);
		if (size != 0 && !write_seed(argv[1], name, image, size))
			return (1);
	}
	smlm_exchanges_write(&exchanges);
	for (size_t i = 0; i < SMLM_EXCHANGES; i++) {
		size = smlm_exchange_image(&exchanges.named[i].program,
		    SMLM_EXCHANGE_LIMIT, image, sizeof(image));
		if (size == 0) {
			fprintf(stderr, "fuzz_container_seeds: %s does not "
			    "fit\n", exchanges.named[i].name);
			return (1);
		}
		if (!write_seed(argv[1], exchanges.named[i].name, image, size))
			return (1);
	}
	size = smlm_fixture_hex(SMLM_DEVICES_EVERY_HEX, image, sizeof(image));
	if (size == 0 || !write_seed(argv[1], "devices_every", image, size))
		return (1);
	size = spawning_app(0, image);
	if (size == 0 || !write_seed(argv[1], "spawns", image, size))
		return (1);
	size = spawning_app(64, image);
	if (size == 0 || !write_seed(argv[1], "shares", image, size))
		return (1);
	size = spawning_app(UINT32_MAX - 3, image);
	if (size == 0 || !write_seed(argv[1], "shares_widest", image, size))
		return (1);
	size = asking_app("D7", image);
	if (size == 0 || !write_seed(argv[1], "asks", image, size))
		return (1);
	size = asking_app("D9", image);
	if (size == 0 || !write_seed(argv[1], "asks_none", image, size))
		return (1);
	size = noting_app('x', image);
	if (size == 0 || !write_seed(argv[1], "notes", image, size))
		return (1);
	size = noting_app('!', image);
	if (size == 0 || !write_seed(argv[1], "notes_refused", image, size))
		return (1);
	for (size_t i = 0; i < sizeof(pads) / sizeof(pads[0]); i++) {
		size = parts_app(pads[i].name, image);
		if (size == 0 || !write_seed(argv[1], pads[i].seed, image, size))
			return (1);
	}
	for (size_t i = 0; i < sizeof(lines) / sizeof(lines[0]); i++) {
		size = line_app(lines[i].read, lines[i].second, image);
		if (size == 0 || !write_seed(argv[1], lines[i].seed, image, size))
			return (1);
	}
	return (0);
}
