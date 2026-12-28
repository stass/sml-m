/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The fuzz target of a characteristic's phone side: fuzz_characteristic.h. */

#include <stdlib.h>
#include <string.h>

#include "characteristic.h"
#include "fuzz_characteristic.h"

/* What the bytes choose from at each step. */
enum {
	PHONE_WRITE,		/* flags, offset, count, bytes */
	PHONE_READ,		/* offset, room */
	PHONE_LISTENS,		/* link */
	LEND_OR_RETURN,
	PROGRAM_WRITE,		/* count, bytes */
	COUNT,
	RESET,
	TAKE_DEBT,
	STEPS
};

/* The flags of a phone's write. */
enum { ASKS = 1, PART = 2 };

/* The input that is left.  Behind its end there are zeros. */
typedef struct {
	const uint8_t	*data;
	size_t		 size;
} input_t;

typedef struct {
	uint8_t		bytes[UINT8_MAX];
	uint32_t	length;
	uint32_t	writes;
	uint32_t	listener;
	bool		owed;
} model_t;

static uint32_t
byte_of(input_t *in)
{
	if (in->size == 0)
		return (0);
	in->size--;
	return (*in->data++);
}

static uint32_t
offset_of(input_t *in)
{
	const uint32_t low = byte_of(in);

	return (low | byte_of(in) << 8);
}

/* An allocation of exactly count bytes, so that a sanitizer sees one more. */
static uint8_t *
exactly(uint32_t count)
{
	uint8_t *bytes = calloc(count == 0 ? 1 : count, 1);

	if (bytes == NULL)
		abort();
	return (bytes);
}

static uint8_t *
bytes_of(input_t *in, uint32_t count)
{
	uint8_t *bytes = exactly(count);

	for (uint32_t i = 0; i < count; i++)
		bytes[i] = (uint8_t)byte_of(in);
	return (bytes);
}

static void
set(model_t *m, const uint8_t *bytes, uint32_t length)
{
	memcpy(m->bytes, bytes, length);
	m->length = length;
}

/* Whether the value is the model's, and so are the count, the link and the debt. */
static bool
same(const smlm_characteristic_t *c, const model_t *m)
{
	return (c->value.length == m->length &&
	    memcmp(c->value.bytes, m->bytes, m->length) == 0 &&
	    c->writes == m->writes && c->listener == m->listener &&
	    c->owed == m->owed);
}

static bool
phone_write(smlm_characteristic_t *c, model_t *m, input_t *in)
{
	const uint32_t flags = byte_of(in);
	const uint32_t offset = offset_of(in);
	const uint32_t count = byte_of(in);
	uint8_t *bytes = bytes_of(in, count);
	const smlm_characteristic_write_t write = { .bytes = bytes,
	    .count = count, .offset = offset, .asks = (flags & ASKS) != 0,
	    .part = (flags & PART) != 0 };
	const bool stores = c->phone_writes && (flags & (ASKS | PART)) == ASKS &&
	    offset == 0 && count <= c->most;
	bool right;

	c->ready->signaled = 0;
	right = stores == (smlm_characteristic_phone_write(c, &write) ==
	    SMLM_BLUETOOTH_ANSWER_SERVED) && stores == (c->ready->signaled != 0);
	if (stores) {
		set(m, bytes, count);
		if (m->writes < SMLM_BLUETOOTH_COUNT_MOST)
			m->writes++;
		m->owed = false;
	}
	free(bytes);
	return (right);
}

static bool
phone_read(smlm_characteristic_t *c, const model_t *m, input_t *in)
{
	const uint32_t offset = offset_of(in);
	const uint32_t room = byte_of(in);
	uint8_t *bytes = exactly(room);
	uint32_t count = 0;
	const bool serves = c->phone_reads && offset <= m->length;
	const bool served = smlm_characteristic_phone_read(c, offset, bytes, room,
	    &count) == SMLM_BLUETOOTH_ANSWER_SERVED;
	bool right = served == serves;

	if (serves) {
		const uint32_t rest = m->length - offset;

		right = right && count == (rest < room ? rest : room) &&
		    memcmp(bytes, m->bytes + offset, count) == 0;
	}
	free(bytes);
	return (right);
}

/* A program's write, for which nothing may be lent. */
static bool
program_write(smlm_characteristic_t *c, model_t *m, input_t *in)
{
	smlm_lent_t lent;
	uint32_t count;

	if (!smlm_characteristic_lend_room(c, &lent) || lent.length != c->most)
		return (false);
	count = byte_of(in) % (lent.length + 1);
	for (uint32_t i = 0; i < count; i++)
		lent.room[i] = (uint8_t)byte_of(in);
	if (count != m->length || memcmp(lent.room, m->bytes, count) != 0) {
		set(m, lent.room, count);
		m->owed = m->owed || m->listener != 0;
	}
	smlm_characteristic_replace(c, count);
	return (true);
}

static bool
take_debt(smlm_characteristic_t *c, model_t *m)
{
	smlm_characteristic_sending_t sending;
	const bool owed = m->owed;

	m->owed = false;
	if (smlm_characteristic_take_debt(c, &sending) != owed)
		return (false);
	return (!owed || (sending.listener == m->listener &&
	    sending.value.length == m->length &&
	    memcmp(sending.value.bytes, m->bytes, m->length) == 0));
}

bool
smlm_fuzz_characteristic(const uint8_t *data, size_t size)
{
	input_t in = { data, size };
	const uint32_t most = 1 + byte_of(&in) % SMLM_BLUETOOTH_VALUE_BYTES;
	const uint32_t rights = byte_of(&in);
	smlm_ready_t written = { 0 };
	smlm_characteristic_t c = { .most = most, .ready = &written,
	    .phone_reads = (rights & 1) != 0,
	    .phone_writes = (rights & 2) != 0, .phone_listens = (rights & 4) != 0 };
	model_t m = { 0 };
	model_t at_lending = { 0 };
	smlm_lent_t lent = { 0 };
	bool right = true;

	c.first.length = byte_of(&in) % (most + 1);
	memset(c.first.bytes, 'F', c.first.length);
	set(&m, c.first.bytes, c.first.length);
	smlm_characteristic_reset(&c, 1);
	while (right && in.size > 0) {
		switch (byte_of(&in) % STEPS) {
		case PHONE_WRITE:
			right = phone_write(&c, &m, &in);
			break;
		case PHONE_READ:
			right = phone_read(&c, &m, &in);
			break;
		case PHONE_LISTENS: {
			const uint32_t link = byte_of(&in);

			smlm_characteristic_phone_listens(&c, link);
			if (c.phone_listens && link != m.listener) {
				m.listener = link;
				m.owed = false;
			}
			break;
		}
		case LEND_OR_RETURN:
			if (c.lent) {
				smlm_characteristic_returned(&c, lent.length);
				break;
			}
			right = smlm_characteristic_lend_value(&c, &lent);
			at_lending = m;
			break;
		case PROGRAM_WRITE:
			if (!c.lent)
				right = program_write(&c, &m, &in);
			break;
		case COUNT: {
			const uint32_t writes = m.writes;

			m.writes = 0;
			right = smlm_characteristic_count(&c) == writes;
			break;
		}
		case RESET:
			smlm_characteristic_reset(&c, 1);
			set(&m, c.first.bytes, c.first.length);
			m.writes = 0;
			m.owed = false;
			break;
		case TAKE_DEBT:
		default:
			right = take_debt(&c, &m);
			break;
		}
		right = right && same(&c, &m) && (!c.lent ||
		    (lent.length == at_lending.length &&
		    memcmp(lent.bytes, at_lending.bytes, lent.length) == 0));
	}
	return (right);
}

/* A value of at most two bytes, which a phone may read, write and be told of. */
#define	OF_TWO	1, 7, 1

static const uint8_t stored[] = { OF_TWO, LEND_OR_RETURN,
	PHONE_WRITE, ASKS, 0, 0, 2, 'a', 'b', PHONE_READ, 1, 0, 22,
	LEND_OR_RETURN, LEND_OR_RETURN, COUNT };
static const uint8_t too_long[] = { OF_TWO,
	PHONE_WRITE, ASKS, 0, 0, 3, 'a', 'b', 'c', COUNT };
static const uint8_t refused[] = { OF_TWO, PHONE_WRITE, 0, 0, 0, 1, 'a',
	PHONE_WRITE, ASKS | PART, 0, 0, 1, 'a', PHONE_WRITE, ASKS, 1, 0, 1, 'a',
	PHONE_READ, 0, 1, 22 };
static const uint8_t told[] = { OF_TWO, PHONE_LISTENS, 5, PROGRAM_WRITE, 1, 'p',
	TAKE_DEBT, PROGRAM_WRITE, 1, 'p', TAKE_DEBT, PROGRAM_WRITE, 1, 'q',
	PHONE_WRITE, ASKS, 0, 0, 1, 'a', TAKE_DEBT, PROGRAM_WRITE, 1, 'r',
	PHONE_LISTENS, 0, TAKE_DEBT };
static const uint8_t ended[] = { OF_TWO, PHONE_LISTENS, 5, PROGRAM_WRITE, 1, 'p',
	LEND_OR_RETURN, RESET, TAKE_DEBT, COUNT, PROGRAM_WRITE, 1, 'p', TAKE_DEBT };

#define	SEED(seed)	{ #seed, seed, sizeof(seed) }

const smlm_fuzz_characteristic_seed_t
    smlm_fuzz_characteristic_seeds[SMLM_FUZZ_CHARACTERISTIC_SEEDS] = {
	SEED(stored), SEED(too_long), SEED(refused), SEED(told), SEED(ended) };

int	LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	if (!smlm_fuzz_characteristic(data, size))
		abort();
	return (0);
}
