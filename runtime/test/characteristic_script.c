/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The scripted port of a characteristic: characteristic_script.h. */

#include <stddef.h>

#include "characteristic.h"
#include "characteristic_script.h"

smlm_characteristic_script_t smlm_characteristic_script;

static smlm_characteristic_script_t *const script = &smlm_characteristic_script;

/* Moves what the lock guards out of its place, and puts others there each time. */
static void
hide(smlm_characteristic_t *c)
{
	static uint8_t other;

	other++;
	script->guarded = (smlm_characteristic_guarded_t){ .value = c->value,
	    .writes = c->writes, .listener = c->listener, .owed = c->owed };
	c->value = (smlm_characteristic_value_t){ .length = 2,
	    .bytes = { other, other } };
	c->writes = 1000;
	c->listener = 1000;
	c->owed = !c->owed;
}

static void
show(smlm_characteristic_t *c)
{
	c->value = script->guarded.value;
	c->writes = script->guarded.writes;
	c->listener = script->guarded.listener;
	c->owed = script->guarded.owed;
}

void
smlm_characteristic_script_watch(smlm_characteristic_t *characteristic)
{
	*script = (smlm_characteristic_script_t){ .watched = characteristic };
	hide(characteristic);
}

/* Another context may run here, which the lock would keep out. */
static void
step(void)
{
	script->broken = script->broken || script->locked;
	if (script->step != NULL)
		script->step();
}

void
smlm_bluetooth_lock(void)
{
	step();
	script->locked = true;
	if (script->watched != NULL)
		show(script->watched);
}

void
smlm_bluetooth_unlock(void)
{
	script->broken = script->broken || !script->locked;
	if (script->watched != NULL)
		hide(script->watched);
	script->locked = false;
	step();
}

void
smlm_bluetooth_wake(void)
{
	script->wakes++;
	step();
}

void
smlm_bluetooth_ring(void)
{
	script->rings++;
	step();
}
