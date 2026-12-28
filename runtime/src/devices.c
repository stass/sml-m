/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of kinds and the board's table: devices.h.
 */

#include <stdbool.h>
#include <stdckdint.h>
#include <stddef.h>
#include <stdint.h>

#include "devices.h"
#include "smlm_image.h"
#include "smlm_isa.h"
#include "smlmicro.h"

static_assert(SMLM_OPERATION_UNITS_MAX == SMLM_ISA_DEVICE_UNITS_MAX,
    "the host reads the bound that prices are held to");
static_assert(SMLM_KIND_IDENTIFICATION == SMLM_IMAGE_PROCESS_NEED_KIND_SIZE,
    "a kind is identified by what a need states");
static_assert(SMLM_STRING_BYTES_MAX == SMLM_IMAGE_GREATEST_STRING_BYTES,
    "a kind admits no longer string than a declaration may");
static_assert(SMLM_ISA_DEVICE_ARGUMENT_SLOTS == 3 &&
    SMLM_ISA_DEVICE_RESULT_SLOTS == 2,
    "a driver's function takes every argument and answers every result");

static_assert(SMLM_FORM_CALL == (int)SMLM_IMAGE_DEVICE_FORM_CALL &&
    SMLM_FORM_TAKE == (int)SMLM_IMAGE_DEVICE_FORM_TAKE &&
    SMLM_FORM_TAKE_PREFIX == (int)SMLM_IMAGE_DEVICE_FORM_TAKE_PREFIX &&
    SMLM_FORM_FILL == (int)SMLM_IMAGE_DEVICE_FORM_FILL,
    "the table of a host tool and a firmware's number the forms alike");

static bool	asked_whole(const smlm_device_t *device, uint32_t operation);
static bool	board_whole(const smlm_config_t *cfg,
    const smlm_board_t *board);
static bool	device_whole(const smlm_config_t *cfg,
    const smlm_device_t *device);
static bool	kind_whole(const smlm_config_t *cfg, const smlm_kind_t *kind);
static bool	input_whole(const smlm_config_t *cfg,
    const smlm_parameter_t *parameter);
static bool	name_whole(const char *name);
static bool	offer_whole(const smlm_device_t *device);
static bool	kind_of(const smlm_config_t *cfg, const smlm_kind_t *kind);
static bool	parameter_whole(const smlm_config_t *cfg,
    const smlm_parameter_t *parameter);
static bool	parameters_whole(const smlm_config_t *cfg,
    const smlm_kind_t *kind);
static bool	places_whole(const smlm_device_t *device);
static bool	same_name(const char *a, const char *b);
static bool	storage_whole(const smlm_device_t *device);
static bool	unit_stands(const smlm_board_t *board, const smlm_unit_t *unit);

const smlm_kind_t *
smlm_kind_identified(const smlm_kind_t kinds[], uint32_t count,
    const uint8_t *identification)
{
	for (uint32_t i = 0; i < count; i++)
		if (__builtin_memcmp(kinds[i].identification, identification,
		    SMLM_KIND_IDENTIFICATION) == 0)
			return (&kinds[i]);
	return (NULL);
}

/* Whether kind is an entry of cfg's table of kinds. */
static bool
kind_of(const smlm_config_t *cfg, const smlm_kind_t *kind)
{
	uint32_t i = 0;

	while (i < cfg->kind_count && kind != &cfg->kinds[i])
		i++;
	return (i < cfg->kind_count);
}

static bool
kind_whole(const smlm_config_t *cfg, const smlm_kind_t *kind)
{
	const smlm_operation_t *operation;

	/* An instruction names an operation in one byte. */
	if (kind->operations == NULL || kind->operation_count == 0 ||
	    kind->operation_count > SMLM_ISA_OPERAND_VALUES)
		return (false);
	for (uint32_t i = 0; i < kind->operation_count; i++) {
		operation = &kind->operations[i];
		if (operation->arguments > SMLM_ISA_DEVICE_ARGUMENT_SLOTS ||
		    operation->results > SMLM_ISA_DEVICE_RESULT_SLOTS ||
		    operation->form >= SMLM_FORM_COUNT ||
		    (operation->form != SMLM_FORM_CALL &&
		    operation->results == 0) ||
		    operation->units > SMLM_OPERATION_UNITS_MAX)
			return (false);
	}
	return (parameters_whole(cfg, kind) && kind->end_count > 0 &&
	    kind->end_count <= UINT8_MAX && kind->setting <= 1);
}

/*
 * Whether a pad is one that its driver does not read, or states a kind whose one
 * parameter has its pull among its values.
 */
static bool
input_whole(const smlm_config_t *cfg, const smlm_parameter_t *parameter)
{
	const smlm_kind_t *input = parameter->input;

	if (input == NULL)
		return (parameter->pull == 0);
	return (kind_of(cfg, input) && input->parameter_count == 1 &&
	    input->parameters != NULL &&
	    input->parameters[0].sort == SMLM_SORT_NUMBER &&
	    parameter->pull >= input->parameters[0].least &&
	    parameter->pull <= input->parameters[0].greatest);
}

/*
 * A number fits 32 bits, as a request's does, whose high half says which values
 * are strings, and the length of a string the bound of every declaration.
 */
static bool
parameter_whole(const smlm_config_t *cfg, const smlm_parameter_t *parameter)
{
	const int64_t least = parameter->least, greatest = parameter->greatest;

	if (parameter->sort == SMLM_SORT_PAD)
		return (least == 0 && greatest == UINT32_MAX &&
		    kind_of(cfg, parameter->pad) && parameter->pad_end != 0 &&
		    parameter->pad_end <= parameter->pad->end_count &&
		    input_whole(cfg, parameter));
	if (parameter->pad != NULL || parameter->pad_end != 0 ||
	    parameter->input != NULL || parameter->pull != 0 || least > greatest)
		return (false);
	if (parameter->sort == SMLM_SORT_STRING)
		return (least >= 0 && greatest <= SMLM_STRING_BYTES_MAX);
	return (parameter->sort == SMLM_SORT_NUMBER && least >= INT32_MIN &&
	    greatest <= UINT32_MAX);
}

/* No kind has more names in one list than operations. */
static bool
parameters_whole(const smlm_config_t *cfg, const smlm_kind_t *kind)
{
	if (kind->parameter_count > SMLM_ISA_OPERAND_VALUES ||
	    (kind->parameters == NULL && kind->parameter_count != 0))
		return (false);
	for (uint32_t i = 0; i < kind->parameter_count; i++)
		if (!parameter_whole(cfg, &kind->parameters[i]))
			return (false);
	return (true);
}

/* Whether device has every function that its driver is asked the operation by. */
static bool
asked_whole(const smlm_device_t *device, uint32_t operation)
{
	const uint32_t form = device->kind->operations[operation].form;
	const smlm_scope_t *scope;

	if (form == SMLM_FORM_CALL)
		return (device->calls[operation] != NULL);
	if (device->scopes == NULL)
		return (false);
	scope = &device->scopes[operation];
	return (scope->open != NULL && scope->close != NULL &&
	    (form != SMLM_FORM_FILL || scope->discard != NULL));
}

/* Whether device is of an entry of cfg's kinds, with all its functions. */
static bool
device_whole(const smlm_config_t *cfg, const smlm_device_t *device)
{
	if (!kind_of(cfg, device->kind) || device->calls == NULL ||
	    device->reset == NULL || device->configure == NULL)
		return (false);
	for (uint32_t i = 0; i < device->kind->operation_count; i++)
		if (!asked_whole(device, i))
			return (false);
	return (places_whole(device) && name_whole(device->name) &&
	    offer_whole(device) && storage_whole(device));
}

/* Whether the states of device's places are a range that an address reaches. */
static bool
places_whole(const smlm_device_t *device)
{
	size_t bytes;

	return (device->places != 0 && device->places <= UINT16_MAX &&
	    (device->place_bytes == 0 ||
	    device->state != NULL) &&
	    !ckd_mul(&bytes, device->places, device->place_bytes));
}

/*
 * Whether device, whose range of each parameter is whole, states storage that has
 * a size at every value that it admits, or none.  The size grows with the count,
 * so the greatest value decides.
 */
static bool
storage_whole(const smlm_device_t *device)
{
	const smlm_storage_t *storage = &device->storage;
	const smlm_kind_t *kind = device->kind;
	const smlm_range_t *count = device->admits;
	int64_t least;

	if (smlm_device_stores(device) && device->place_bytes != 0)
		return (false);
	if (storage->each == 0)
		return (storage->counted == 0 &&
		    smlm_storage_bytes(storage, 0) != SIZE_MAX);
	if (storage->counted >= kind->parameter_count ||
	    kind->parameters[storage->counted].sort != SMLM_SORT_NUMBER)
		return (false);
	for (uint32_t i = 0; i < storage->counted; i++)
		count += smlm_device_ranges(device, i);
	least = count->least;
	count += smlm_device_ranges(device, storage->counted) - 1;
	return (least >= 0 && smlm_storage_bytes(storage,
	    (uint32_t)count->greatest) != SIZE_MAX);
}

size_t
smlm_storage_bytes(const smlm_storage_t *storage, uint32_t count)
{
	size_t bytes;

#ifndef SMLM_DEVICES_SEED_SIZE_WRAPS
	if (ckd_mul(&bytes, (size_t)storage->each, count) ||
	    ckd_add(&bytes, bytes, storage->fixed) ||
	    bytes > PTRDIFF_MAX - (SMLM_ARENA_ALIGN - 1))
		return (SIZE_MAX);
#else
	/* Seeded fault: a size that no arena has is what is left of it. */
	bytes = (size_t)storage->each * count + storage->fixed;
#endif
	return ((bytes + SMLM_ARENA_ALIGN - 1) & ~(size_t)(SMLM_ARENA_ALIGN - 1));
}

uint32_t
smlm_name_bytes(const char *name)
{
	uint32_t bytes = 0;

	while (bytes <= SMLM_NAME_BYTES_MAX && name[bytes] != '\0')
		bytes++;
	return (bytes);
}

/* Whether name is one that a request can hold: printable, with no space. */
static bool
name_whole(const char *name)
{
	uint32_t bytes;

	if (name == NULL)
		return (false);
	bytes = smlm_name_bytes(name);
	if (bytes == 0 || bytes > SMLM_NAME_BYTES_MAX)
		return (false);
	for (uint32_t i = 0; i < bytes; i++)
		if (name[i] <= ' ' || name[i] > '~')
			return (false);
	return (true);
}

/*
 * Whether the count ranges from range on are within what parameter has, and each is
 * above the one before it.
 */
static bool
ranges_whole(const smlm_range_t *range, uint32_t count,
    const smlm_parameter_t *parameter)
{
	int64_t from = parameter->least;

	if (count == 0 || (parameter->sort == SMLM_SORT_PAD &&
	    (range->least != 0 || range->greatest != UINT32_MAX)))
		return (false);
	for (uint32_t i = 0; i < count; i++) {
		if (range[i].least < from || range[i].least > range[i].greatest ||
		    range[i].greatest > parameter->greatest)
			return (false);
		from = range[i].greatest + 1;
	}
	return (true);
}

/* Whether what device admits of its kind, which is whole, is the kind's. */
static bool
offer_whole(const smlm_device_t *device)
{
	const smlm_kind_t *kind = device->kind;
	const smlm_range_t *range = device->admits;

	if (device->ends == NULL || device->end_count == 0 ||
	    device->end_count > UINT8_MAX ||
	    (device->admits == NULL && kind->parameter_count != 0))
		return (false);
	for (uint32_t i = 0; i < device->end_count; i++)
		if (device->ends[i] == 0 || device->ends[i] > kind->end_count)
			return (false);
	for (uint32_t i = 0; i < kind->parameter_count; i++) {
		const uint32_t count = smlm_device_ranges(device, i);

		if (!ranges_whole(range, count, &kind->parameters[i]))
			return (false);
		range += count;
	}
	return (true);
}

static bool
unit_stands(const smlm_board_t *board, const smlm_unit_t *unit)
{
	if (unit->firmware > 1 ||
	    (unit->pins == NULL && unit->pin_count != 0))
		return (false);
	for (uint32_t i = 0; i < unit->pin_count; i++)
		if (unit->pins[i] >= board->pin_count)
			return (false);
	return (true);
}

/* Whether two names, both whole, are one. */
static bool
same_name(const char *a, const char *b)
{
	uint32_t i = 0;

	while (a[i] == b[i] && a[i] != '\0')
		i++;
#ifdef SMLM_DEVICES_SEED_NAME_BEGINS
	/* Seeded fault: a name is taken for every longer one that it begins. */
	return (a[i] == '\0' || b[i] == '\0');
#else
	return (a[i] == b[i]);
#endif
}

/* Entry by entry, each against those before it, which are whole. */
static bool
board_whole(const smlm_config_t *cfg, const smlm_board_t *board)
{
	const smlm_device_t *device;

	if ((board->devices == NULL && board->device_count != 0) ||
	    (board->units == NULL && board->unit_count != 0))
		return (false);
	for (uint32_t i = 0; i < board->unit_count; i++)
		if (!unit_stands(board, &board->units[i]))
			return (false);
	for (uint32_t i = 0; i < board->device_count; i++) {
		device = &board->devices[i];
		if (!device_whole(cfg, device) ||
		    device->unit >= board->unit_count)
			return (false);
		for (uint32_t j = 0; j < i; j++)
			if (board->devices[j].kind == device->kind &&
			    same_name(board->devices[j].name, device->name))
				return (false);
	}
	return (true);
}

/* Whether one of the count ranges from range on has value. */
static bool
in_a_range(const smlm_range_t *range, uint32_t count, int64_t value)
{
	uint32_t i = 0;

#ifndef SMLM_DEVICES_SEED_BETWEEN_RANGES
	while (i < count && value > range[i].greatest)
		i++;
	return (i < count && value >= range[i].least);
#else
	/* Seeded fault: what lies between two of them passes too. */
	return (value >= range[i].least && value <= range[count - 1].greatest);
#endif
}

uint32_t
smlm_device_value_refused(const smlm_device_t *device, const int64_t values[])
{
	const smlm_range_t *range = device->admits;

	for (uint32_t i = 0; i < device->kind->parameter_count; i++) {
		const uint32_t count = smlm_device_ranges(device, i);

#ifdef SMLM_DEVICES_SEED_ANY_LENGTH
		/*
		 * Seeded fault: the length of a string is whatever is stated.
		 */
		if (device->kind->parameters[i].sort == SMLM_SORT_STRING) {
			range += count;
			continue;
		}
#endif
		if (!in_a_range(range, count, values[i]))
			return (i);
		range += count;
	}
	return (SMLM_NONE);
}

bool
smlm_device_ends(const smlm_device_t *device, uint32_t end)
{
	uint32_t i = 0;

#ifdef SMLM_DEVICES_SEED_END_OF_KIND
	/* Seeded fault: any end policy of the kind passes for the entry's. */
	return (end > 0 && end <= device->kind->end_count);
#endif
	while (i < device->end_count && device->ends[i] != end)
		i++;
	return (i < device->end_count);
}

bool
smlm_device_tables_whole(const smlm_config_t *cfg)
{
	if (cfg->kinds == NULL && cfg->kind_count != 0)
		return (false);
	for (uint32_t i = 0; i < cfg->kind_count; i++)
		/* The first of its identification is the kind itself. */
		if (!kind_whole(cfg, &cfg->kinds[i]) ||
		    smlm_kind_identified(cfg->kinds, cfg->kind_count,
		    cfg->kinds[i].identification) != &cfg->kinds[i])
			return (false);
	return (cfg->board == NULL || board_whole(cfg, cfg->board));
}
