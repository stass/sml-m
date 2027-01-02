/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The runners' devices that lend memory for a callback: the two of a stream, a
 * part on an I2C bus and one on an SPI bus, whose operations have one form, and
 * a tag, whose kind the differential test of apps declares.  A reader's input
 * arrives a piece at each take, with a loss, moments with nothing new and an
 * end; a writer's room is another at each send, some of them none; the replies
 * on a bus go round, a failure and on I2C a timeout among them, but for the part
 * with registers, which has an address of its own (runner_sensor.h), and for the
 * part on SPI while it is sent a converter's byte, whose replies are a
 * converter's.  Each signals wherever a further attempt can come to something.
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

extern const smlm_operation_t runner_bus_operations[], runner_tag_operations[];
extern smlm_device_call_t *const runner_reader_calls[];
extern smlm_device_call_t *const runner_writer_calls[];
extern smlm_device_call_t *const runner_bus_calls[];
extern smlm_device_call_t *const runner_tag_calls[];
extern const smlm_scope_t runner_reader_scopes[], runner_writer_scopes[],
    runner_bus_scopes[], runner_spi_scopes[], runner_tag_scopes[];

/*
 * What the lines are made of: the start of one of the device's, which says what
 * happened to an operation; the end of one with bytes, behind how; and the line of
 * an opening without an argument that answered as a driver does.
 */
void	runner_print_act(const runner_device_state_t *device, const char *act,
	    uint32_t operation);
void	runner_print_bytes(const char *how, const uint8_t *bytes,
	    uint32_t count);
void	runner_print_opening(const runner_device_state_t *device,
	    uint32_t operation, uint64_t answer, const smlm_lent_t *lent);

/*
 * A board's check knows an entry by its kind's row of the release's table, and a runner's
 * table of kinds has a copy of that row: the binding gets the one of the count entries that
 * its own is a copy of, which names the row itself.
 */
void	runner_show_entry(const smlm_device_t entries[], uint32_t count,
	    smlm_unit_binding_t *binding);

#endif /* !SMLM_RUNNER_STREAMS_H */
