/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The runners' devices that lend memory for a callback: the two of a stream, a
 * part on an I2C bus, and a tag, whose kind the differential test of apps
 * declares.  A reader's input arrives a piece at each take, with a loss, moments
 * with nothing new and an end; a writer's room is another at each send, some of them none; the replies on
 * the bus go round, a failure and a timeout among them.  Each signals wherever a
 * further attempt can come to something.
 *
 * An opening and a close print a line each,
 *
 *	S G opened DEVICE OPERATION ARGUMENTS = lent BYTES
 *	S G opened DEVICE OPERATION ARGUMENTS = room COUNT
 *	S G opened DEVICE OPERATION ARGUMENTS = declined ANSWERS
 *	S G closed DEVICE OPERATION whole
 *	S G closed DEVICE OPERATION prefix COUNT
 *	S G closed DEVICE OPERATION sent BYTES
 *	S G closed DEVICE OPERATION nothing
 *
 * with BYTES as hexadecimal digits, a hyphen for none.
 */

#ifndef SMLM_RUNNER_STREAMS_H
#define SMLM_RUNNER_STREAMS_H

#include "runner_devices.h"
#include "smlmicro.h"

extern const smlm_operation_t runner_reader_operations[],
    runner_writer_operations[], runner_bus_operations[], runner_tag_operations[];
extern smlm_device_call_t *const runner_reader_calls[];
extern smlm_device_call_t *const runner_writer_calls[];
extern smlm_device_call_t *const runner_bus_calls[];
extern smlm_device_call_t *const runner_tag_calls[];
extern const smlm_scope_t runner_reader_scopes[], runner_writer_scopes[],
    runner_bus_scopes[], runner_tag_scopes[];

#endif /* !SMLM_RUNNER_STREAMS_H */
