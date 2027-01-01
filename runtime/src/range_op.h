/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The operations on a range of flash that is written a slot at a time: what the pure
 * code over the range names next, and a port carries out.
 *
 * A place is the number of an erase unit in the range and of a slot in the unit, never an
 * address.  One operation is out at a time, and the buffer that it names stays as it is
 * until the port has told how it ended.  The port tells one of two things:
 *
 *	It succeeded.  An erase has turned every bit of the unit to one; a write has left
 *	the slot reading back as it was handed over, which the port has compared; a read
 *	has filled the buffer.
 *
 *	It did not: the memory refused it, or the slot reads otherwise.  Nothing is said of
 *	what the target then holds.
 */

#ifndef SMLM_RANGE_OP_H
#define	SMLM_RANGE_OP_H

#include <stdint.h>

typedef enum smlm_range_work {
	SMLM_RANGE_NOTHING,	/* there is no operation to carry out */
	SMLM_RANGE_READ,	/* of a slot */
	SMLM_RANGE_ERASE,	/* of a unit */
	SMLM_RANGE_WRITE,	/* of a slot */
} smlm_range_work_t;

typedef struct smlm_range_op smlm_range_op_t;

struct smlm_range_op {
	smlm_range_work_t	 work;
	uint32_t		 unit;
	uint32_t		 slot;	/* 0 for an erase */
	uint8_t			*to;	/* a read's, of a slot's bytes */
	const uint8_t		*from;	/* a write's, of a slot's bytes */
};

#endif /* !SMLM_RANGE_OP_H */
