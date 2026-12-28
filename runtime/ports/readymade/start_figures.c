/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a ready-made firmware's own start finds that it has for a program: its
 * smlm_ready_config() run on QEMU's mps3-an547 machine, whose memory lies where the
 * chips of the Cortex-M boards have their flash and their SRAM.  The linked firmware is
 * loaded as it is, this file is linked to its symbols and entered in its place, and
 * nothing else of it runs.  It writes "left BYTES", or "left nothing", over
 * semihosting.  memory_figures.rb links and runs it and gives the symbols below.
 *
 * SMLM_FIGURES_TAKE is the function by which a firmware that copies only the drivers of its
 * program makes the arena, from the kinds that this names: bit i for the kind at place i.
 * The drivers' code runs from smlm_figures_row to its end and lies in flash at
 * smlm_figures_row_load.  The lines then are:
 *
 *	arena BYTES		the arena for no kind
 *	left BYTES		what that leaves
 *	all left BYTES		the same for every kind
 *	kind PLACE left BYTES	and for each that the board has, or
 *	kind PLACE lacks its code	where a function of an entry of the kind lies in the
 *				arena, or what lies behind the arena is not the row's code
 */

#include "semihost.h"
#include "smlm_kinds.h"
#include "start.h"

/* Symbols of the link, of which the address is what they state. */
extern const smlm_board_t	smlm_figures_board;
extern char			smlm_figures_arena_bytes[];
/*
 * The bytes of the firmware's code and data that its startup copies from flash,
 * where they lie there and where they run; none on a chip that runs all its code
 * from flash.
 */
extern const char		smlm_figures_copy_from[];
extern char			smlm_figures_copy_to[];
extern char			smlm_figures_copy_bytes[];

[[noreturn]] void		smlm_figures_reset(void);
[[noreturn, gnu::used]] static void run(void);

/* The machine enters here with no stack; no C runs before it has one. */
[[gnu::naked]] void
smlm_figures_reset(void)
{
	__asm__ volatile (
	    "ldr r0, =smlm_figures_stack_top\n\t"
	    "mov sp, r0\n\t"
	    "ldr r0, =%c0\n\t"
	    "bx r0" :: "i"(run));
}

/* Writes the word, a space, the number and what ends it. */
static void
write_number(const char *word, uint32_t number, const char *end)
{
	char digits[] = "..........";
	char *at = digits + sizeof(digits) - 1;

	do {
		*--at = (char)('0' + number % 10);
		number /= 10;
	} while (number != 0);
	smlm_semihost_write(word);
	smlm_semihost_write(" ");
	smlm_semihost_write(at);
	smlm_semihost_write(end);
}

/* What the start leaves a program of an arena of so many bytes. */
static void
write_left(size_t arena_bytes)
{
	smlm_config_t config;

	if (smlm_ready_config(arena_bytes, smlm_kinds_table, SMLM_KINDS_COUNT,
	    &smlm_figures_board, &config))
		write_number("left", config.normal_bytes, "\n");
	else
		smlm_semihost_write("left nothing\n");
}

#ifdef SMLM_FIGURES_TAKE
smlm_arena_t	SMLM_FIGURES_TAKE(uint32_t named);

extern volatile uint32_t	smlm_figures_row[];
extern volatile uint32_t	smlm_figures_row_end[];
extern const uint32_t		smlm_figures_row_load[];

/* The arena for those kinds, over a row that a program before has written all over. */
static smlm_arena_t
take(uint32_t named)
{
	for (volatile uint32_t *at = smlm_figures_row; at < smlm_figures_row_end;
	    at++)
		*at = UINT32_MAX;
	return (SMLM_FIGURES_TAKE(named));
}

/* Whether the function, which may be null, lies in the arena. */
static bool
within(const smlm_arena_t *arena, uintptr_t function)
{
	return (function - (uintptr_t)arena->base < arena->bytes);
}

/* Whether a function of the entry lies in the arena. */
static bool
lacks_code(const smlm_device_t *entry, const smlm_arena_t *arena)
{
	const smlm_scope_t *scope;
	bool lacks = within(arena, (uintptr_t)entry->reset) ||
	    within(arena, (uintptr_t)entry->configure);

	for (uint32_t i = 0; i < entry->kind->operation_count; i++) {
		lacks |= within(arena, (uintptr_t)entry->calls[i]);
		if (entry->scopes == NULL)
			continue;
		scope = &entry->scopes[i];
		lacks |= within(arena, (uintptr_t)scope->open) ||
		    within(arena, (uintptr_t)scope->close) ||
		    within(arena, (uintptr_t)scope->discard);
	}
	return (lacks);
}

/* Whether another word than the row's own lies behind the arena. */
static bool
other_code(const smlm_arena_t *arena)
{
	const uintptr_t end = (uintptr_t)arena->base + arena->bytes;
	const size_t from = (end - (uintptr_t)smlm_figures_row) /
	    sizeof(uint32_t);

	for (size_t i = from; &smlm_figures_row[i] < smlm_figures_row_end; i++)
		if (smlm_figures_row[i] != smlm_figures_row_load[i])
			return (true);
	return (false);
}

static void
write_each_kind(void)
{
	const smlm_board_t *board = &smlm_figures_board;
	const size_t none = take(0).bytes;

	write_number("arena", (uint32_t)none, "\n");
	write_left(none);
	smlm_semihost_write("all ");
	write_left(take(UINT32_MAX).bytes);
	for (uint32_t place = 0; place < SMLM_KINDS_COUNT; place++) {
		const smlm_arena_t arena = take(1u << place);
		uint32_t entries = 0;
		bool lacks = other_code(&arena);

		for (uint32_t i = 0; i < board->device_count; i++)
			if (board->devices[i].kind == &smlm_kinds_table[place]) {
				entries++;
				lacks |= lacks_code(&board->devices[i], &arena);
			}
		if (entries == 0)
			continue;
		write_number("kind", place, lacks ? " lacks its code\n" : " ");
		if (!lacks)
			write_left(arena.bytes);
	}
}
#endif

static void
run(void)
{
	const uintptr_t bytes = (uintptr_t)smlm_figures_copy_bytes;

	for (uintptr_t i = 0; i < bytes; i++)
		((volatile char *)smlm_figures_copy_to)[i] =
		    smlm_figures_copy_from[i];
#ifdef SMLM_FIGURES_TAKE
	write_each_kind();
#else
	write_left((uintptr_t)smlm_figures_arena_bytes);
#endif
	smlm_semihost_finish(0);
}
