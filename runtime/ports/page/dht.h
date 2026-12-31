/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The answer of a DHT11 and of a DHT22, two sensors of temperature and humidity, to a
 * pulse on their one wire: when they answer at all, the 40 bits that say a reading, and
 * the times for which the wire is low and high behind the pulse.  One model, which the
 * board that a page draws has on its line, and the runners of the tests on theirs.
 *
 * It is made from the makers' sheets, and nothing here was read from a real part.  It
 * is a sensor that never fails, and that answers however soon it is asked again, where a
 * real one wants a second or two between: one that is not there, or whose answer is
 * damaged or late, is its caller's to make.
 */

#ifndef SMLM_DHT_H
#define	SMLM_DHT_H

#include <stdbool.h>
#include <stdint.h>

typedef enum smlm_dht : uint8_t { SMLM_DHT11, SMLM_DHT22 } smlm_dht_t;

/*
 * What a sensor measures: tenths of a degree Celsius and tenths of a percent, of which a
 * DHT11 says whole percents alone.  A reading may lie outside what the sensor's sheet
 * says that it measures, as long as its bits have room for it.
 */
typedef struct smlm_dht_reading {
	smlm_dht_t	sensor;
	int32_t		temperature;
	uint32_t	humidity;
} smlm_dht_reading_t;

enum {
	SMLM_DHT_BYTES = 5,
	/*
	 * The times of an answer, in microseconds: how long the wire stays high before
	 * the sensor pulls it low, a low and a high that begin the answer, and a low
	 * and a high for each bit.  The low behind the last bit is none of them.
	 */
	SMLM_DHT_TIMES = 3 + 2 * 8 * SMLM_DHT_BYTES,
};

/* The bits of an answer, the first in the highest place of the first byte. */
typedef struct smlm_dht_bits {
	uint8_t	bytes[SMLM_DHT_BYTES];
} smlm_dht_bits_t;

/* Whether the sensor answers a pulse that holds its wire low for so many microseconds. */
[[nodiscard]] bool	smlm_dht_answers(smlm_dht_t sensor, uint32_t pulse);

/* The bits by which the sensor says the reading, their sum in the last byte. */
[[nodiscard]] smlm_dht_bits_t	smlm_dht_bits(const smlm_dht_reading_t *reading);

/* The time in the place at, below SMLM_DHT_TIMES, of the answer with the bits. */
[[nodiscard]] uint32_t	smlm_dht_time(smlm_dht_t sensor, const smlm_dht_bits_t *bits,
			    uint32_t at);

#endif /* !SMLM_DHT_H */
