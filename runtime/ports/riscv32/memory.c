/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * memcpy, memmove, memset and memcmp for a core that faults on a load or a store
 * that is not aligned.  Two ranges that lie alike within a word move by words
 * between their first and last whole ones, and any others a byte at a time.
 *
 * The seeded fault SMLM_MEMORY_SEED_FORWARD_ONLY makes memmove copy forward
 * whatever the two ranges are.
 */

#include <stddef.h>
#include <stdint.h>

void	*memcpy(void *restrict to, const void *restrict from, size_t bytes);
void	*memmove(void *to, const void *from, size_t bytes);
void	*memset(void *to, int value, size_t bytes);
int	memcmp(const void *left, const void *right, size_t bytes);

/* An aligned word, of whatever type its bytes are. */
typedef uint32_t word_t [[gnu::may_alias]];

enum { WORD = sizeof(word_t) };

#ifdef SMLM_MEMORY_SEED_FORWARD_ONLY
enum { FORWARD_ONLY = 1 };
#else
enum { FORWARD_ONLY = 0 };
#endif

static size_t
within_word(const void *at)
{
	return ((uintptr_t)at % WORD);
}

/* Copies bytes from the lowest up: right where to is not inside from's. */
[[gnu::always_inline]] static inline void
copy_up(uint8_t *to, const uint8_t *from, size_t bytes)
{
	if (within_word(to) == within_word(from)) {
		for (; bytes > 0 && within_word(to) != 0; bytes--)
			*to++ = *from++;
		for (; bytes >= WORD; bytes -= WORD, to += WORD, from += WORD)
			*(word_t *)(void *)to = *(const word_t *)(const void *)from;
	}
	for (; bytes > 0; bytes--)
		*to++ = *from++;
}

/* Copies bytes from the highest down. */
static void
copy_down(uint8_t *to, const uint8_t *from, size_t bytes)
{
	to += bytes;
	from += bytes;
	if (within_word(to) == within_word(from)) {
		for (; bytes > 0 && within_word(to) != 0; bytes--)
			*--to = *--from;
		for (; bytes >= WORD; bytes -= WORD) {
			to -= WORD;
			from -= WORD;
			*(word_t *)(void *)to = *(const word_t *)(const void *)from;
		}
	}
	for (; bytes > 0; bytes--)
		*--to = *--from;
}

void *
memcpy(void *restrict to, const void *restrict from, size_t bytes)
{
	copy_up(to, from, bytes);
	return (to);
}

void *
memmove(void *to, const void *from, size_t bytes)
{
	/* The distance wraps where to lies below from, and is then no overlap. */
	if (!FORWARD_ONLY && (uintptr_t)to - (uintptr_t)from < bytes)
		copy_down(to, from, bytes);
	else
		copy_up(to, from, bytes);
	return (to);
}

void *
memset(void *to, int value, size_t bytes)
{
	uint8_t *at = to;
	uint32_t word = (uint8_t)value * UINT32_C(0x01010101);

	for (; bytes > 0 && within_word(at) != 0; bytes--)
		*at++ = (uint8_t)value;
	for (; bytes >= WORD; bytes -= WORD, at += WORD)
		*(word_t *)(void *)at = word;
	for (; bytes > 0; bytes--)
		*at++ = (uint8_t)value;
	return (to);
}

int
memcmp(const void *left, const void *right, size_t bytes)
{
	const uint8_t *a = left, *b = right;

	for (; bytes > 0; bytes--, a++, b++)
		if (*a != *b)
			return (*a < *b ? -1 : 1);
	return (0);
}
