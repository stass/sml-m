/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "range_memory.h"

#include <stdlib.h>
#include <string.h>

#include "kept_bytes.h"

enum { ERASED = 0xff };

static void
settle(range_cell_t *cell, const smlm_kept_page_t *content)
{
	cell->range[0] = *content;
	cell->readings = 1;
	cell->clean = false;
}

void
range_memory_put(range_memory_t *memory, uint32_t cell,
    const smlm_kept_page_t *slot)
{
	memory->cells[cell] = (range_cell_t){ .readings = 1 };
	settle(&memory->cells[cell], slot);
}

static void
clean(range_cell_t *cell)
{
	*cell = (range_cell_t){ .readings = 1, .clean = true };
	memset(&cell->range[0], ERASED, sizeof(cell->range[0]));
}

void
range_memory_erase(range_memory_t *memory)
{
	for (uint32_t c = 0; c < RANGE_CELLS; c++)
		clean(&memory->cells[c]);
}

bool
range_memory_reading(const range_memory_t *memory, uint32_t n,
    const smlm_kept_page_t *cells[static RANGE_CELLS])
{
	for (uint32_t c = 0; c < RANGE_CELLS; c++) {
		cells[c] = &memory->cells[c].range[n % memory->cells[c].readings];
		n /= memory->cells[c].readings;
	}
	return (n == 0);
}

bool
range_memory_may_be_whole(const range_memory_t *memory, uint32_t cell)
{
	const range_cell_t *of = &memory->cells[cell];

	for (uint32_t i = 0; i < of->readings; i++)
		if (kept_bytes_is_whole(&of->range[i]))
			return (true);
	return (false);
}

/*
 * What is left of bits that a write makes zero, content the whole of them: a part, which
 * is none, every other one, or all but one.
 */
static smlm_kept_page_t
torn_write(const smlm_kept_page_t *content, uint32_t part)
{
	smlm_kept_page_t left = *content;

	if (part % 3 == 0)
		memset(&left, ERASED, sizeof(left));
	else if (part % 3 == 1)
		for (uint32_t i = 0; i < sizeof(left.bytes); i++)
			left.bytes[i] |= 0x55;
	else
		for (uint32_t i = sizeof(left.bytes); i-- > 0;)
			if (left.bytes[i] != ERASED) {
				left.bytes[i] |= (uint8_t)(left.bytes[i] + 1);
				break;
			}
	if (kept_bytes_is_whole(&left))
		abort();
	return (left);
}

/*
 * What the writes that did not complete left in the unit of op is chosen anew, but for
 * the cell that op writes.  A bit of n for each says whether it is whole.
 */
static bool
choose_anew(range_memory_t *memory, const smlm_range_op_t *op, uint32_t n)
{
	range_cell_t *const unit = &memory->cells[op->unit * RANGE_SLOTS];
	uint32_t loose = 0;
	smlm_kept_page_t torn;

	for (uint32_t s = 0; s < RANGE_SLOTS; s++)
		if (s != op->slot && unit[s].is_half)
			loose++;
	if (n >> loose != 0)
		return (false);

	for (uint32_t s = 0; s < RANGE_SLOTS; s++) {
		if (s == op->slot || !unit[s].is_half)
			continue;
		torn = torn_write(&unit[s].half, s + 1);
		settle(&unit[s], n % 2 != 0 ? &unit[s].half : &torn);
		n /= 2;
	}
	return (true);
}

/* The bits that content has zero are zero in the cell as well. */
static void
write_bits(range_cell_t *cell, const smlm_kept_page_t *content)
{
	smlm_kept_page_t bits = cell->range[0];

	for (uint32_t i = 0; i < sizeof(bits.bytes); i++)
		bits.bytes[i] &= content->bytes[i];
	settle(cell, &bits);
}

bool
range_memory_completes(range_memory_t *memory, const smlm_range_op_t *op,
    uint32_t n)
{
	smlm_kept_page_t content;

	if (op->work == SMLM_RANGE_ERASE) {
		if (n != 0)
			return (false);
		for (uint32_t s = 0; s < RANGE_SLOTS; s++)
			clean(&memory->cells[op->unit * RANGE_SLOTS + s]);
		return (true);
	}

	memcpy(&content, op->from, sizeof(content));
	if (!choose_anew(memory, op, n))
		return (false);
	write_bits(&memory->cells[range_cell_of(op)], &content);
	return (true);
}

/*
 * A whole content of a cell may be there still, or is torn: from now on each start reads
 * the one or the other.  Of a torn one nothing whole comes.
 */
static void
half_erase(range_cell_t *cell, uint32_t part)
{
	smlm_kept_page_t whole, torn;
	bool any = false;

	for (uint32_t i = 0; i < cell->readings; i++)
		if (kept_bytes_is_whole(&cell->range[i])) {
			whole = cell->range[i];
			any = true;
		}
	torn = torn_write(any ? &whole : &cell->range[0], part);
	*cell = (range_cell_t){ .readings = 1 };
	settle(cell, &torn);
	if (any) {
		cell->range[1] = whole;
		cell->readings = 2;
	}
}

bool
range_memory_breaks_off(range_memory_t *memory, const smlm_range_op_t *op,
    uint32_t n)
{
	range_cell_t *cell;
	smlm_kept_page_t content, left;

	if (op->work == SMLM_RANGE_ERASE) {
		if (n != 0)
			return (false);
		for (uint32_t s = 0; s < RANGE_SLOTS; s++)
			half_erase(&memory->cells[op->unit * RANGE_SLOTS + s],
			    op->unit + s);
		return (true);
	}

	memcpy(&content, op->from, sizeof(content));
	if (!choose_anew(memory, op, n / 2))
		return (false);
	left = n % 2 != 0 ? content : torn_write(&content, range_cell_of(op));
	cell = &memory->cells[range_cell_of(op)];
	write_bits(cell, &left);
	cell->half = content;
	cell->is_half = true;
	return (true);
}
