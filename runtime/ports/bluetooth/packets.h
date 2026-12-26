/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The two packets of a board that advertises over Bluetooth: the
 * advertisement, which every receiver in range has, and the answer to a scan,
 * for a scanner that asks.  The one calculation of both, for a radio's driver,
 * which sends them, and for a check, which asks whether they fit.
 */

#ifndef SMLM_ADVERTISEMENT_PACKETS_H
#define	SMLM_ADVERTISEMENT_PACKETS_H

#include <stdbool.h>
#include <stdint.h>

#include "smlm_bluetooth.h"

/*
 * What the bindings of a board state for its packets, an identifier being its
 * 16 bytes in the order in which it is written.  The calculation keeps none of
 * the pointers, and one whose count is 0 may be null.
 */
typedef struct smlm_advertisement_lines {
	/* The name on the air, the default one where no binding states any. */
	const uint8_t		*name;
	/* The identifiers of the services to list, concatenated. */
	const uint8_t		*listed;
	/*
	 * What the data goes out under, an identifier or a company's number.
	 * Under a key of any other length no data goes out, and that such a
	 * key is wrong is for a check to say: the packets fit without it.
	 */
	const uint8_t		*key;
	/* The service of each characteristic of the board; it may repeat. */
	const uint8_t *const	*services;
	uint32_t		 name_bytes;
	uint32_t		 listed_bytes;
	uint32_t		 key_bytes;	/* 0 without data */
	uint32_t		 service_count;
	/* The bound of the data, at most SMLM_BLUETOOTH_DATA_BYTES. */
	uint32_t		 data_bytes;
} smlm_advertisement_lines_t;

/*
 * The advertised data, count being at most SMLM_BLUETOOTH_DATA_BYTES.  Without
 * data its field is left out; data of no bytes has a field that is empty behind
 * the key.
 */
typedef struct smlm_advertisement_data {
	uint8_t		bytes[SMLM_BLUETOOTH_DATA_BYTES];
	uint32_t	count;
	bool		present;
} smlm_advertisement_data_t;

/*
 * A packet of count bytes.  One with a count above SMLM_BLUETOOTH_PACKET_BYTES
 * does not fit: it holds the first of its bytes and is not to be sent.
 */
typedef struct smlm_advertisement_packet {
	uint8_t		bytes[SMLM_BLUETOOTH_PACKET_BYTES];
	uint32_t	count;
} smlm_advertisement_packet_t;

typedef struct smlm_advertisement_packets {
	smlm_advertisement_packet_t	advertisement;
	smlm_advertisement_packet_t	scan_answer;
} smlm_advertisement_packets_t;

/*
 * Lays out both packets, with zeros behind the bytes of each.  Lines that a
 * check admitted, with data of at most data_bytes, make packets that fit.
 */
void	smlm_advertisement_lay(const smlm_advertisement_lines_t *lines,
	    const smlm_advertisement_data_t *data,
	    smlm_advertisement_packets_t *packets);

#endif /* !SMLM_ADVERTISEMENT_PACKETS_H */
