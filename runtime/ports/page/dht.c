/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The answers of a DHT11 and of a DHT22: dht.h.
 *
 * Seeded faults: SMLM_PAGE_SEED_BIT_EXCHANGED has two neighboring bits of the humidity
 * in each other's place, and SMLM_PAGE_SEED_NO_SIGN says a temperature below zero as the
 * same one above it.
 */

#include "dht.h"

/* The least pulse that a sensor answers, by the sheets. */
enum { LEAST_FOR_DHT11 = 18000, LEAST_FOR_DHT22 = 1000 };

/* The times that make an answer, in microseconds. */
enum {
	WAIT_OF_DHT11 = 13,
	WAIT_OF_DHT22 = 30,
	BEGINS = 80,		/* low, and then high */
	BEFORE_A_BIT = 50,
	ZERO = 27,
	ONE = 70
};

/* The places of an answer in front of the first bit's. */
enum { WAIT_AT, BEGINS_LOW_AT, BEGINS_HIGH_AT, BITS_AT };

/* The bit of the 16 of a temperature that says that it is below zero. */
enum { BELOW_ZERO_OF_DHT11 = 0x80, BELOW_ZERO_OF_DHT22 = 0x8000 };

bool
smlm_dht_answers(smlm_dht_t sensor, uint32_t pulse)
{
	return (pulse >= (sensor == SMLM_DHT11 ? LEAST_FOR_DHT11 :
	    LEAST_FOR_DHT22));
}

static uint32_t
size_of(int32_t temperature)
{
	return (temperature < 0 ? 0 - (uint32_t)temperature :
	    (uint32_t)temperature);
}

/* A DHT11 has a byte for whole percents and one for tenths, which it leaves 0. */
static uint32_t
humidity_bits(const smlm_dht_reading_t *reading)
{
	uint32_t bits = reading->humidity;
	uint32_t shift = 0;

	if (reading->sensor == SMLM_DHT11) {
		bits /= 10;
		shift = 8;
	}
#ifdef SMLM_PAGE_SEED_BIT_EXCHANGED
	bits = (bits & ~3u) | (bits & 1) << 1 | (bits >> 1 & 1);
#endif
	return (bits << shift);
}

/* A DHT11 has a byte for whole degrees and one for tenths, a DHT22 the tenths in both. */
static uint32_t
temperature_bits(const smlm_dht_reading_t *reading)
{
	const uint32_t size = size_of(reading->temperature);
	uint32_t bits = size;
	uint32_t below_zero = BELOW_ZERO_OF_DHT22;

	if (reading->sensor == SMLM_DHT11) {
		bits = size / 10 << 8 | size % 10;
		below_zero = BELOW_ZERO_OF_DHT11;
	}
#ifdef SMLM_PAGE_SEED_NO_SIGN
	below_zero = 0;
#endif
	return (reading->temperature < 0 ? below_zero | bits : bits);
}

smlm_dht_bits_t
smlm_dht_bits(const smlm_dht_reading_t *reading)
{
	const uint32_t humidity = humidity_bits(reading);
	const uint32_t temperature = temperature_bits(reading);
	smlm_dht_bits_t bits = { .bytes = { (uint8_t)(humidity >> 8),
	    (uint8_t)humidity, (uint8_t)(temperature >> 8),
	    (uint8_t)temperature } };

	for (uint32_t i = 0; i < SMLM_DHT_BYTES - 1; i++)
		bits.bytes[SMLM_DHT_BYTES - 1] += bits.bytes[i];
	return (bits);
}

uint32_t
smlm_dht_time(smlm_dht_t sensor, const smlm_dht_bits_t *bits, uint32_t at)
{
	uint32_t bit;

	if (at == WAIT_AT)
		return (sensor == SMLM_DHT11 ? WAIT_OF_DHT11 : WAIT_OF_DHT22);
	if (at < BITS_AT)
		return (BEGINS);
	if ((at - BITS_AT) % 2 == 0)
		return (BEFORE_A_BIT);
	bit = (at - BITS_AT) / 2;
	return ((bits->bytes[bit / 8] << bit % 8 & 0x80) != 0 ? ONE : ZERO);
}
