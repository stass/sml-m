/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The board's own check of its radio, as an engine runs it over the desk's
 * table at the load of images that are written by hand: every board of the
 * specification and what it says of each, an app that was left out, and the
 * check's fuzz target over the same boards.
 */

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assembly.h"
#include "bluetooth_bindings.h"
#include "check.h"
#ifdef SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_COUNT
#include "console_identifier.h"
#endif
#include "container_samples.h"
#include "defs.h"
#include "desk.h"
#include "fuzz_bluetooth_check.h"
#include "pins.h"
#include "smlm_bluetooth_check_vectors.h"
#include "smlmicro.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

enum { NEEDS = 8, APPS = 3 };

/* -------------------------------------------------------------- an engine */

static uint64_t
now(void *ctx SMLM_UNUSED)
{
	return (0);
}

static void
alarm_at(void *ctx SMLM_UNUSED, uint64_t at SMLM_UNUSED)
{
}

static const smlm_port_t port = { .now = now, .alarm = alarm_at,
    .tick_hz = 1000000 };

/* The engine. */
typedef struct {
	smlm_engine_t	*e;
	uint8_t		*normal;
} host_t;

/*
 * How many devices of the radio the engine has configured or reset.  Both change
 * what the desk keeps for a device, which host_open() fills with a byte that
 * neither leaves everywhere.
 */
enum { UNTOUCHED = 0xa5 };

static bool
touched(const void *kept, size_t bytes)
{
	for (size_t at = 0; at < bytes; at++)
		if (((const uint8_t *)kept)[at] != UNTOUCHED)
			return (true);
	return (false);
}

static uint32_t
devices_touched(void)
{
	uint32_t count = touched(&smlm_desk_advertisement,
	    sizeof(smlm_desk_advertisement)) ? 1 : 0;

	for (uint32_t i = 0; i < COUNT(smlm_desk_characteristics); i++)
		if (touched(&smlm_desk_characteristics[i],
		    sizeof(smlm_desk_characteristics[i])))
			count++;
	return (count);
}

static void
host_open(smlm_unit_t *unit, host_t *h)
{
	const smlm_config_t cfg = { .apps = APPS, .normal_bytes = 1u << 15,
	    .kinds = smlm_kinds_table, .kind_count = SMLM_KINDS_COUNT,
	    .board = &smlm_board };
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };

	memset(smlm_desk_characteristics, UNTOUCHED,
	    sizeof(smlm_desk_characteristics));
	memset(&smlm_desk_advertisement, UNTOUCHED,
	    sizeof(smlm_desk_advertisement));
	SMLM_CHECK_EQ(unit, smlm_size_arenas(&arena, 1, &cfg), SMLM_OK);
	arena.base = h->normal = smlm_unit_alloc(arena.bytes);
	SMLM_CHECK_EQ(unit, smlm_init(&h->e, &arena, 1, &cfg, &port), SMLM_OK);
}

/* The place of the entry of a kind in the desk's table. */
static uint32_t
entry_of(uint32_t kind)
{
	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		if (smlm_board.devices[i].kind == &smlm_kinds_table[kind])
			return (i);
	}
	abort();
}

/* An app's image and policy, with the storage that both point to. */
typedef struct {
	int64_t			values[NEEDS][SMLM_STATED_VALUES];
	uint8_t			strings[NEEDS][SMLM_STATED_BYTES];
	smlm_binding_t		bindings[NEEDS];
	smlm_policy_t		policy;
	uint8_t			image[SMLM_SAMPLE_MAX];
	size_t			size;
} app_t;

static const char *const names[NEEDS] = { "a", "b", "c", "d", "e", "f", "g",
    "h" };

/*
 * An app of the bindings: a request states those that are no policy's, and one
 * process, which returns at once, holds all that are no settings.
 */
static void
app_of(app_t *app, const smlm_stated_binding_t *stated, uint32_t needs)
{
	/* One function at 0, of the last slot 15. */
	static const uint8_t table[] = { 0, 0, 0, 15 };
	smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = 64,
	    SMLM_STARTS(1) };
	smlm_sample_need_t asked[NEEDS] = { 0 };
	smlm_asm_t code = { .size = 0 };
	uint32_t bound = 0, bytes, settings = 0;

	if (needs > NEEDS)
		abort();
	for (uint32_t i = 0; i < needs; i++) {
		const smlm_stated_binding_t *s = &stated[i];
		const smlm_kind_t *kind = &smlm_kinds_table[s->kind];

		/* An image has its settings behind its fields. */
		if (s->setting == 0 && settings != 0)
			abort();
		settings += s->setting;
		bytes = smlm_stated_lay(s, app->values[i], app->strings[i]);
		memcpy(asked[i].kind, kind->identification,
		    sizeof(asked[i].kind));
		asked[i].field = names[i];
		if (s->policy != 0) {
			app->bindings[bound++] = (smlm_binding_t){
			    .field = names[i], .parameters = app->values[i],
			    .strings = app->strings[i],
			    .parameter_count = kind->parameter_count, .end = 1,
			    .device = entry_of(s->kind),
			    .owner = s->setting != 0 ? SMLM_OWNER_APP : 0 };
			continue;
		}
		for (uint32_t j = 0; j < kind->parameter_count; j++) {
			if (kind->parameters[j].sort == SMLM_SORT_STRING)
				app->values[i][j] =
				    SMLM_SAMPLE_STRING(app->values[i][j]);
		}
		asked[i].asked = "BLUETOOTH";
		asked[i].values = app->values[i];
		asked[i].value_count = kind->parameter_count;
		asked[i].end = 1;
		asked[i].strings = app->strings[i];
		asked[i].strings_bytes = bytes;
	}
	class.needs = needs - settings;
	app->policy = (smlm_policy_t){ .bindings = app->bindings,
	    .binding_count = bound, .entry_count = SMLM_EVERY_ENTRY };
	smlm_op_ret(&code, 0, 0);
	/* An image without a setting says nothing of settings. */
	app->size = settings == 0 ?
	    smlm_sample_devices_app(code.bytes, smlm_asm_finish(&code), table,
	    sizeof(table), &class, 1, asked, app->image) :
	    smlm_sample_settings_app(code.bytes, smlm_asm_finish(&code), table,
	    sizeof(table), &class, class.needs != 0, asked, settings, 0,
	    app->image);
	if (app->size == 0)
		abort();
}

static smlm_err
load(host_t *h, const smlm_stated_binding_t *stated, uint32_t needs)
{
	app_t app;

	app_of(&app, stated, needs);
	return (smlm_load(h->e, &(smlm_image_t){ .bytes = app.image,
	    .size = app.size }, &app.policy, NULL));
}

static smlm_device_refusal_t
refusal_of(const host_t *h)
{
	smlm_health_report_t report;

	smlm_health(h->e, &report);
	return (report.refusal);
}

/* Whether the last load was refused by the rule for the app's need. */
static bool
refused(const host_t *h, uint32_t rule, uint32_t need, uint32_t setting)
{
	const smlm_device_refusal_t r = refusal_of(h);

	if (r.rule == SMLM_RULE_UNIT_CHECK_REFUSED && r.check == rule &&
	    r.need == need && r.setting == setting && r.field.bytes == 1 &&
	    r.field.untrusted[0] == names[need][0])
		return (true);
	printf("refused by %u, check %u, need %u; expected check %u, need %u\n",
	    r.rule, r.check, r.need, rule, need);
	return (false);
}

/* --------------------------------------------- the specification's boards */

static const smlm_bluetooth_board_t *
board_of(const char *name)
{
	for (uint32_t i = 0; i < COUNT(smlm_bluetooth_check_vector); i++) {
		if (strcmp(smlm_bluetooth_check_vector[i].name, name) == 0)
			return (&smlm_bluetooth_check_vector[i]);
	}
	abort();
}

/*
 * Loads the apps of a board; whether each but the last is admitted, and the
 * last is or is refused as the specification says, with no call of a driver; and
 * whether a start then configures the devices of the apps that were admitted,
 * so that a call would have been counted.
 */
static bool
judged_as_specified(host_t *h, const smlm_bluetooth_board_t *board)
{
	uint32_t first = 0, held = 0, needs;

	for (uint32_t app = 0; app < board->apps; app++) {
		const bool admitted = board->rule == 0 || app + 1 < board->apps;
		smlm_err err;

		for (needs = 0; first + needs < board->count &&
		    board->bindings[first + needs].app == app; needs++)
			continue;
		err = load(h, &board->bindings[first], needs);
		if (err != (admitted ? SMLM_OK : SMLM_ERR_CATALOG)) {
			printf("the load of app %u is %d\n", app, (int)err);
			return (false);
		}
		if (admitted)
			held += needs;
		else if (!refused(h, board->rule, board->binding - first,
		    board->bindings[board->binding].setting))
			return (false);
		first += needs;
	}
	if (devices_touched() != 0)
		return (false);
	return (held == 0 ||
	    (smlm_start(h->e) == SMLM_OK && devices_touched() == held));
}

static void
test_boards(smlm_unit_t *unit)
{
	uint32_t refusing = 0;

	for (uint32_t i = 0; i < COUNT(smlm_bluetooth_check_vector); i++) {
		const smlm_bluetooth_board_t *board =
		    &smlm_bluetooth_check_vector[i];
		host_t h;

		host_open(unit, &h);
		if (!judged_as_specified(&h, board))
			smlm_unit_fail(unit, __FILE__, __LINE__, board->name);
		refusing |= 1u << board->rule;
		free(h.normal);
	}
	/* Boards that are admitted, and one at least for each rule. */
	SMLM_CHECK_EQ(unit, refusing,
	    (1u << (SMLM_BLUETOOTH_CHECK_RULE_COUNT + 1)) - 1);
}

/* ------------------------------------------------- an app that is left out */

/*
 * The first app of the board stays as it was when the second is refused; and
 * what the second would have given the table, by policy's word too, is not there
 * for a list of the third.
 */
static void
test_app_left_out(smlm_unit_t *unit)
{
	const smlm_bluetooth_board_t *lamp = board_of("lamp");
	const smlm_bluetooth_board_t *battery = board_of("battery");
	smlm_stated_binding_t out[2] = { battery->bindings[0],
	    battery->bindings[0] };
	smlm_stated_binding_t lists = {
	    .kind = SMLM_KINDS_KIND_Bluetooth_advertisement, .setting = 1 };
	const smlm_stated_value_t *service = &out[0].values[
	    SMLM_KINDS_PARAMETER_Bluetooth_characteristic_service];
	/* The declaration of a characteristic, under the battery's base. */
	uint8_t kept[SMLM_BLUETOOTH_IDENTIFIER_BYTES];
	host_t h;

	memcpy(kept, service->bytes, sizeof(kept));
	kept[2] = 0x28;
	kept[3] = 0x03;
	out[0].policy = 1;
	out[1].values[SMLM_KINDS_PARAMETER_Bluetooth_characteristic_identifier]
	    .bytes = kept;
	lists.values[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_listed] =
	    *service;

	host_open(unit, &h);
	/* The lamp's characteristic, without its name. */
	SMLM_CHECK_EQ(unit, load(&h, lamp->bindings, 1), SMLM_OK);
	SMLM_CHECK_EQ(unit, load(&h, out, 2), SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, refused(&h, SMLM_BLUETOOTH_CHECK_RULE_IDENTIFIER_KEPT, 1,
	    0));
	SMLM_CHECK_EQ(unit, load(&h, &lists, 1), SMLM_ERR_CATALOG);
	SMLM_CHECK(unit, refused(&h, SMLM_BLUETOOTH_CHECK_RULE_LISTED_UNSTATED, 0,
	    1));
	SMLM_CHECK_EQ(unit, load(&h, out, 1), SMLM_OK);
	SMLM_CHECK_EQ(unit, load(&h, &lists, 1), SMLM_OK);
	SMLM_CHECK_EQ(unit, devices_touched(), 0);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	SMLM_CHECK_EQ(unit, devices_touched(), 3);
	free(h.normal);
}

#ifdef SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_COUNT
/* ------------------------------------------ the console of the firmware's own */

/*
 * The board whose console is a service refuses an app each of its identifiers in the
 * place that the console has it in, and in no other.
 */
static void
test_console_identifiers(smlm_unit_t *unit)
{
	static const uint32_t places[] = {
	    SMLM_KINDS_PARAMETER_Bluetooth_characteristic_service,
	    SMLM_KINDS_PARAMETER_Bluetooth_characteristic_identifier };
	uint8_t bytes[SMLM_BLUETOOTH_IDENTIFIER_BYTES];

	for (uint32_t i = 1; i <= SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_COUNT; i++) {
		smlm_bluetooth_console_identifier(
		    (smlm_bluetooth_console_identifier_t)i, bytes);
		for (uint32_t j = 0; j < COUNT(places); j++) {
			const bool kept = (j == 0) ==
			    (i == SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_SERVICE);
			smlm_stated_binding_t app = board_of("maker")->bindings[0];
			host_t h;

			app.values[places[j]].bytes = bytes;
			host_open(unit, &h);
			SMLM_CHECK_EQ(unit, load(&h, &app, 1),
			    kept ? SMLM_ERR_CATALOG : SMLM_OK);
			if (kept)
				SMLM_CHECK(unit, refused(&h,
				    SMLM_BLUETOOTH_CHECK_RULE_IDENTIFIER_KEPT, 0, 0));
			free(h.normal);
		}
	}
}
#endif

/* ----------------------------------------------- a table it is not for */

static void
thermometer_at(const void *of, uint32_t index SMLM_UNUSED,
    smlm_unit_binding_t *out)
{
	*out = (smlm_unit_binding_t){ .entry = of, .end = 1 };
}

/* An entry of another kind in the unit is refused, not read as one of the two. */
static void
test_entry_of_another_kind(smlm_unit_t *unit)
{
	const smlm_device_t *entry = &smlm_board.devices[
	    entry_of(SMLM_KINDS_KIND_Temperature_sensor)];
	const smlm_unit_bindings_t bindings = { .at = thermometer_at,
	    .of = entry, .count = 1 };
	uint32_t index = 1;

	SMLM_CHECK_EQ(unit, smlm_bluetooth_check(&bindings, &index),
	    SMLM_BLUETOOTH_CHECK_TABLE);
	SMLM_CHECK_EQ(unit, index, 0);
}

/* --------------------------------------------------------- the fuzz target */

/* Every board as an input, whole, cut short and with each byte changed. */
static void
test_fuzz_corpus(smlm_unit_t *unit)
{
	static uint8_t input[SMLM_FUZZ_BLUETOOTH_BYTES];

	for (uint32_t i = 0; i < COUNT(smlm_bluetooth_check_vector); i++) {
		const smlm_bluetooth_board_t *board =
		    &smlm_bluetooth_check_vector[i];
		const size_t size = smlm_fuzz_bluetooth_check_encode(board,
		    input);

		if (smlm_fuzz_bluetooth_check(input, size) != board->rule)
			smlm_unit_fail(unit, __FILE__, __LINE__, board->name);
		for (size_t at = 0; at < size; at++) {
			(void)smlm_fuzz_bluetooth_check(input, at);
			input[at] ^= 1u << at % 8;
			(void)smlm_fuzz_bluetooth_check(input, size);
			input[at] ^= 1u << at % 8;
		}
	}
	/* Characteristics without number, more than a board has places for. */
	memset(input, 0, sizeof(input));
	SMLM_CHECK_EQ(unit, smlm_fuzz_bluetooth_check(input, sizeof(input)),
	    SMLM_BLUETOOTH_CHECK_TABLE);
}

/* Every committed finding of the fuzz target replays without a crash. */
static void
test_findings_replay(smlm_unit_t *unit)
{
	static uint8_t input[SMLM_FUZZ_BLUETOOTH_BYTES];
	char path[1024];
	struct dirent *entry;
	FILE *file;
	DIR *dir = opendir(SMLM_FUZZ_BLUETOOTH_CHECK_FINDINGS);
	int n;

	SMLM_CHECK(unit, dir != NULL);
	while (dir != NULL && (entry = readdir(dir)) != NULL) {
		if (entry->d_name[0] == '.' ||
		    strcmp(entry->d_name, "README.md") == 0)
			continue;
		n = snprintf(path, sizeof(path), "%s/%s",
		    SMLM_FUZZ_BLUETOOTH_CHECK_FINDINGS, entry->d_name);
		if (n < 0 || (size_t)n >= sizeof(path) ||
		    (file = fopen(path, "rb")) == NULL) {
			smlm_unit_fail(unit, __FILE__, __LINE__,
			    entry->d_name);
			continue;
		}
		(void)smlm_fuzz_bluetooth_check(input,
		    fread(input, 1, sizeof(input), file));
		fclose(file);
	}
	closedir(dir);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_boards),
	SMLM_UNIT_CASE(test_app_left_out),
#ifdef SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_COUNT
	SMLM_UNIT_CASE(test_console_identifiers),
#endif
	SMLM_UNIT_CASE(test_entry_of_another_kind),
	SMLM_UNIT_CASE(test_fuzz_corpus),
	SMLM_UNIT_CASE(test_findings_replay),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
