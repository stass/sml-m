/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The glue of messages, scripted: messages_script.h. */

#include "messages_script.h"
#include "smlm_zephyr.h"

messages_script_t messages_script;

bool
smlm_zephyr_messages_begin(void)
{
	return (true);
}

bool
smlm_zephyr_messages_hide(void)
{
	return (true);
}

bool
smlm_zephyr_messages_lay(const uint8_t *data, uint32_t bytes)
{
	(void)data;
	(void)bytes;
	return (true);
}

bool
smlm_zephyr_messages_start(void)
{
	messages_script.starts++;
	smlm_zephyr_messages_sent(1);
	return (true);
}

void
smlm_zephyr_messages_stop(void)
{
}

bool
smlm_zephyr_messages_listen(uint16_t interval, uint16_t window)
{
	(void)interval;
	messages_script.listens = window > 0;
	return (true);
}

bool
smlm_zephyr_messages_deaf(void)
{
	messages_script.listens = false;
	return (true);
}

uint32_t
smlm_zephyr_messages_chance(void)
{
	return (0);
}

void
smlm_zephyr_messages_end_counting(void)
{
}

uint32_t
smlm_zephyr_messages_owes_ms(void)
{
	return (0);
}
