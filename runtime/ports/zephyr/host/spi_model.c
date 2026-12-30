/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The time, the lock, the handler and the selects of spi_model.h. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "smlm_zephyr.h"
#include "spi_model.h"
#ifdef SMLM_FAKE_ESP32S3_SPI
#include "fake_esp32s3_spi.h"
#else
#include "fake_spim.h"
#endif

spi_model_t spi_model;

const uint32_t smlm_zephyr_tick_hz = 32768;

void
spi_model_require(bool condition, const char *what)
{
	if (condition)
		return;
	(void)printf("FAIL: the controller: %s\n", what);
	exit(EXIT_FAILURE);
}

void
spi_model_reset(smlm_spi_wire_t *wire, const uint32_t selects[])
{
	memset(&spi_model, 0, sizeof(spi_model));
	spi_model.wire = wire;
	spi_model.selects = selects;
	spi_model.now = 1000000;
	spi_controller_reset();
	spi_model_require(spi_model.isr != NULL && spi_model.allowed,
	    "its interrupt is not connected");
}

spi_told_t
spi_model_told(void)
{
	spi_model.told.busy = spi_model.pended || spi_controller_asks() ||
	    spi_controller_is_on();
	return (spi_model.told);
}

void
spi_model_pass(uint64_t ns)
{
	spi_model.now += ns;
}

void
spi_model_runs(bool looped)
{
	spi_model.runs = true;
	spi_model.looped = looped;
}

bool
spi_model_interrupt(void)
{
	if (!spi_model.pended && !spi_controller_asks())
		return (false);
	spi_model_require(!spi_model.masked && !spi_model.inside, "a handler under a mask");
	spi_model.pended = false;
	spi_model.inside = true;
	spi_model.told.interrupts++;
	spi_model.isr();
	spi_model.inside = false;
	return (true);
}

uint32_t
irq_lock(void)
{
	const uint32_t before = spi_model.masked;

	spi_model.masked = true;
	return (before);
}

void
irq_unlock(uint32_t before)
{
	spi_model.masked = before != 0;
}

/* The processor is held in the handler alone, and never with interrupts masked. */
void
k_busy_wait(uint32_t us)
{
	spi_model_require(spi_model.inside && !spi_model.masked,
	    "the engine's thread or a mask waits");
	spi_model.now += us * UINT64_C(1000);
	spi_controller_waited(us);
}

uint64_t
smlm_zephyr_now(void)
{
	if (spi_model.runs && !spi_model.masked && !spi_model.inside &&
	    !spi_model_interrupt() && !spi_model_byte())
		spi_model.now += 1000000000 / smlm_zephyr_tick_hz;
	return (spi_model.now * smlm_zephyr_tick_hz / 1000000000);
}

void (*spi_model_rung)(void);

void
smlm_zephyr_doorbell_ring(void)
{
	if (spi_model_rung != NULL)
		spi_model_rung();
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	for (uint32_t part = 0; part < SPI_PARTS; part++)
		if (spi_model.selects[part] == pin) {
			smlm_spi_wire_select(spi_model.wire, part, high, spi_model.now);
			return;
		}
	if (spi_model.other_pad == NULL || !spi_model.other_pad(pin, high))
		spi_controller_pad(pin, high);
}
