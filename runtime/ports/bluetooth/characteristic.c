/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A Bluetooth characteristic: characteristic.h.
 *
 * Every function that changes or reads the state does it in one stretch under the
 * lock, and calls the port's other functions after it: what they lead to finds the
 * state as it is to be.
 */

#include "characteristic.h"

static void
keep(smlm_characteristic_value_t *value, const uint8_t *bytes, uint32_t length)
{
	__builtin_memcpy(value->bytes, bytes, length);
	value->length = length;
}

/* ---------------------------------------------------------- the program's side */

bool
smlm_characteristic_lend_value(smlm_characteristic_t *c, smlm_lent_t *lent)
{
	if (c->lent)
		return (false);
	c->lent = true;
	smlm_bluetooth_lock();
	*lent = (smlm_lent_t){ .bytes = c->span, .length = c->value.length };
	__builtin_memcpy(c->span, c->value.bytes, c->value.length);
	smlm_bluetooth_unlock();
	return (true);
}

void
smlm_characteristic_returned(void *state, uint32_t count)
{
	smlm_characteristic_t *c = state;

	(void)count;
	c->lent = false;
}

bool
smlm_characteristic_lend_room(smlm_characteristic_t *c, smlm_lent_t *lent)
{
	if (c->lent)
		return (false);
	c->lent = true;
	*lent = (smlm_lent_t){ .room = c->span, .length = c->most };
	return (true);
}

void
smlm_characteristic_replace(void *state, uint32_t count)
{
	smlm_characteristic_t *c = state;
	bool owes = false;

	smlm_bluetooth_lock();
	if (count != c->value.length ||
	    __builtin_memcmp(c->value.bytes, c->span, count) != 0) {
		keep(&c->value, c->span, count);
		owes = c->listener != 0;
		c->owed = c->owed || owes;
	}
	smlm_bluetooth_unlock();
	c->lent = false;
	if (owes)
		smlm_bluetooth_wake();
}

void
smlm_characteristic_discard(void *state)
{
	smlm_characteristic_t *c = state;

	c->lent = false;
}

uint32_t
smlm_characteristic_count(smlm_characteristic_t *c)
{
	uint32_t writes;

	smlm_bluetooth_lock();
	writes = c->writes;
	c->writes = 0;
	smlm_bluetooth_unlock();
	return (writes);
}

void
smlm_characteristic_reset(void *state, uint32_t end)
{
	smlm_characteristic_t *c = state;

	(void)end;
	smlm_bluetooth_lock();
	keep(&c->value, c->first.bytes, c->first.length);
	c->writes = 0;
	c->owed = false;
	smlm_bluetooth_unlock();
	c->lent = false;
}

/* ------------------------------------------------------------ the phone's side */

smlm_bluetooth_answer_t
smlm_characteristic_phone_read(smlm_characteristic_t *c, uint32_t offset,
    uint8_t *bytes, uint32_t room, uint32_t *count)
{
	smlm_bluetooth_answer_t answer = SMLM_BLUETOOTH_ANSWER_OFFSET_PAST_END;

	if (!c->phone_reads)
		return (SMLM_BLUETOOTH_ANSWER_READ_NOT_PERMITTED);
	smlm_bluetooth_lock();
	if (offset <= c->value.length) {
		const uint32_t rest = c->value.length - offset;

		*count = rest < room ? rest : room;
		__builtin_memcpy(bytes, c->value.bytes + offset, *count);
		answer = SMLM_BLUETOOTH_ANSWER_SERVED;
	}
	smlm_bluetooth_unlock();
	return (answer);
}

/* What a write is answered, which depends on nothing that changes. */
static smlm_bluetooth_answer_t
judge(const smlm_characteristic_t *c, const smlm_characteristic_write_t *write)
{
	if (!write->asks)
		return (SMLM_BLUETOOTH_ANSWER_IGNORED);
	if (write->part)
		return (SMLM_BLUETOOTH_ANSWER_NOT_SUPPORTED);
	if (!c->phone_writes)
		return (SMLM_BLUETOOTH_ANSWER_WRITE_NOT_PERMITTED);
	if (write->offset != 0)
		return (SMLM_BLUETOOTH_ANSWER_OFFSET_PAST_END);
	if (write->count > c->most)
		return (SMLM_BLUETOOTH_ANSWER_WRONG_LENGTH);
	return (SMLM_BLUETOOTH_ANSWER_SERVED);
}

smlm_bluetooth_answer_t
smlm_characteristic_phone_write(smlm_characteristic_t *c,
    const smlm_characteristic_write_t *write)
{
	const smlm_bluetooth_answer_t answer = judge(c, write);

	if (answer != SMLM_BLUETOOTH_ANSWER_SERVED)
		return (answer);
	smlm_bluetooth_lock();
	keep(&c->value, write->bytes, write->count);
	if (c->writes < SMLM_BLUETOOTH_COUNT_MOST)
		c->writes++;
	c->owed = false;
	smlm_bluetooth_unlock();
	smlm_device_ready(c->ready);
	smlm_bluetooth_ring();
	return (answer);
}

void
smlm_characteristic_phone_listens(smlm_characteristic_t *c, uint32_t link)
{
	if (!c->phone_listens)
		return;
	smlm_bluetooth_lock();
	if (c->listener != link) {
		c->listener = link;
		c->owed = false;
	}
	smlm_bluetooth_unlock();
}

/* ----------------------------------------------- the side of the driver's thread */

bool
smlm_characteristic_take_debt(smlm_characteristic_t *c,
    smlm_characteristic_sending_t *sending)
{
	bool owed;

	smlm_bluetooth_lock();
	owed = c->owed;
	if (owed) {
		keep(&sending->value, c->value.bytes, c->value.length);
		sending->listener = c->listener;
		c->owed = false;
	}
	smlm_bluetooth_unlock();
	return (owed);
}
