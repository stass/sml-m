/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The threads of a firmware: test_threads.h. */

#include "port_test.h"
#include "smlm_zephyr.h"
#include "test_threads.h"

static bool
same(const char *a, const char *b)
{
	while (*a != '\0' && *a == *b) {
		a++;
		b++;
	}
	return (*a == *b);
}

/* The list, and how many threads were seen and how many of them it has. */
struct count {
	const smlm_zephyr_listed_thread_t *list;
	uint32_t	entries;
	uint32_t	seen;
	uint32_t	listed;
};

static void
see(const char *name, int32_t priority, void *context)
{
	struct count *count = context;
	uint32_t before = count->listed;

	count->seen++;
	for (uint32_t i = 0; i < count->entries; i++)
		if (same(name, count->list[i].name) &&
		    priority == count->list[i].priority)
			count->listed++;
	smlm_port_test_value("thread", name, (uint32_t)priority);
	if (count->listed == before)
		smlm_port_test_fail("thread not in the list", name,
		    (uint32_t)priority);
}

bool
smlm_zephyr_test_threads(const smlm_zephyr_listed_thread_t *list, uint32_t entries)
{
	struct count count = { .list = list, .entries = entries };

	smlm_zephyr_threads(see, &count);
	if (count.seen != entries || count.listed != entries)
		return (smlm_port_test_fail("threads", "seen", count.seen));
	return (true);
}
