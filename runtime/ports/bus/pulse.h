/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Timed pulses on every port: the one driver of the kind Pulse.line, over a unit
 * that its lines share.  A port adds its recorder, which plays a pulse and keeps the
 * times of a pad: a smlm_bus_driver_t and an attach.
 *
 * A line's state is a smlm_pulse_line_t, in the storage of the device's place.  The
 * driver declares none, so a line that no program names takes no memory.
 */

#ifndef SMLM_PULSE_H
#define	SMLM_PULSE_H

#include <stdint.h>

#include "bus.h"
#include "smlm_kind_Pulse_line.h"

/*
 * The figures of the kind, in microseconds but for the times.  A turn is the longest
 * that a time can state.  A recorder is at most the slack late with the end of a pulse
 * and wrong by it with a time, so the longest pulse ends within the turn all the same.
 * It may leave out a stretch of less than ten, whose neighbors are then one.
 */
enum {
	SMLM_PULSE_TURN = 65535,
	SMLM_PULSE_SLACK = 4,
	SMLM_PULSE_LONGEST = SMLM_PULSE_TURN - SMLM_PULSE_SLACK,
	SMLM_PULSE_TIMES = 84		/* the most of one reply */
};

/*
 * A line as the project file states it.  A start is handed its client, which is its
 * first member.  The client's part is the line's pad, and played the pad that its pulse
 * is played on: the trigger, or the line's own where the file states no trigger.  Each is
 * an entry's place in the board's table, whatever the file leaves out.  A recorder's
 * attach may write what its start needs over the two, which nothing else reads behind it.
 * The client's bytes are the room's, in which a time has its low byte first.
 */
typedef struct smlm_pulse_line {
	smlm_bus_client_t	client;
	uint32_t		played;
	uint16_t		room[SMLM_PULSE_TIMES];
} smlm_pulse_line_t;

/*
 * A recorder, the state of its entry in the board's table: the unit that its lines
 * share, and what brings a line's pads to rest.  attach is called once for each line,
 * when the line is configured, before any start: it lets the line's pad go with its
 * pull up and its input on, and drives the trigger low, where there is one.
 */
typedef struct smlm_pulse_recorder {
	smlm_bus_t	*unit;
	void		(*attach)(smlm_pulse_line_t *line);
} smlm_pulse_recorder_t;

/*
 * The recorder's side of the unit.  Every turn ends by itself, so it adds a start and
 * a lock to an abort and an alarm that do nothing (smlm_bus_no_abort, smlm_bus_no_alarm),
 * and its unit is SMLM_BUS_UNTIMED.
 *
 * A start is one turn.  The trigger goes high for smlm_pulse_length microseconds, never
 * for less and at most the slack longer, and does not move for 0.  A line that has none
 * pulls its own pad low for as long and then lets go of it.  It never drives that pad
 * high: the part pulls the same wire low, and two outputs at two levels can harm both.
 * From the moment at which the pulse begins the line's pad is listened to, and how long
 * it was low, high, low and so on goes into the line's room, each time once its stretch
 * has ended.  The first time is always that of a low stretch, and is 0 where the pad was
 * high then; a pad that the pulse itself pulls low has fallen before it is looked at.  The
 * recording ends with smlm_pulse_asked times, or with the turn's time, counted from
 * that moment, whichever is first; the stretch under way then is no time of the reply.
 * The turn ends when the recording has ended and the pulse is over.  A recorder that
 * cannot count the times while it listens ends every turn with the turn's time, and
 * leaves out of the reply what came behind the times asked for.
 *
 * A turn has one report, from the recorder's handler and never inside the start, also
 * where nothing was asked for.  It comes within the turn's time, the work of the
 * recorder's end and the longest that its handler can be kept waiting, of which the
 * recorder states the last two.  Nothing that the wire does delays it, and no more work
 * than the recorder states comes of what the wire does.
 *
 * The room is the recorder's from the start to the report, and it writes there alone,
 * at most the times asked for.  It reads the pulse before it writes.  At the report
 * nothing can write there any more, the pads are at rest, and an interrupt that is still
 * pending is not taken for the end of the next line's turn, which may start inside it.
 * A holder that ends changes none of this: the turn runs to its report, whose times
 * nobody gets, and the pads stay as attach left them.  So a host that gives an engine
 * up waits for smlm_bus_quiet and for the handler to return, and then no recorder holds
 * an address of a room.
 *
 * No program and no part can keep a turn from its end, so one that does not end is a
 * failure of the firmware, and until the board is reset its line is busy and every
 * other waits.  The recorder tells the port how long the turn at the pad has lasted, by
 * which the port's loop finds such a one.
 */
/* What a start asks for: the pulse, in microseconds, and how many times at most. */
static inline uint32_t
smlm_pulse_length(const smlm_bus_client_t *client)
{
	return (client->bytes[0] | (uint32_t)client->bytes[1] << 8);
}

static inline uint32_t
smlm_pulse_asked(const smlm_bus_client_t *client)
{
	return (client->wanted / (uint32_t)sizeof(uint16_t));
}

/*
 * The one report of a start, which a recorder calls in the place of smlm_bus_report and
 * on its terms: how many times the reply has, or SMLM_PULSE_LOST where it could not
 * keep all of them within the kind's figures.  What it left in the room behind the
 * reply is lent to nobody.  What is more than was asked for is lost too, whatever the
 * recorder meant by it: behind the times of this turn can lie an earlier holder's.
 */
#define	SMLM_PULSE_LOST	UINT32_MAX

void	smlm_pulse_report(smlm_bus_t *unit, uint32_t times);

extern smlm_kinds_calls_Pulse_line_t	smlm_pulse_calls;
extern smlm_kinds_scopes_Pulse_line_t	smlm_pulse_scopes;
smlm_device_configure_t			smlm_pulse_configure;

/* The kind's one end policy: a turn at the pad runs to its end. */
extern const uint8_t	smlm_pulse_every_end[SMLM_KINDS_ENDS_Pulse_line];

/*
 * The entry of a recorder of the unit in, under the name printed: shared is the unit
 * that its lines share and attaches the recorder's attach.  At most count lines have it
 * at once, each with a flag of flags.  A recorder with memory of its own for each line has
 * bytes for a place, which begins with the line's smlm_pulse_line_t.
 */
#define	SMLM_PULSE_ENTRY(in, printed, shared, attaches, count, flags)	\
	SMLM_PULSE_ENTRY_OF((in), (printed), (shared), (attaches), (count), \
	    (flags), sizeof(smlm_pulse_line_t))
#define	SMLM_PULSE_ENTRY_OF(in, printed, shared, attaches, count, flags, bytes) \
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Pulse_line],	\
	    .calls = smlm_pulse_calls, .scopes = smlm_pulse_scopes,	\
	    .reset = smlm_bus_reset, .configure = smlm_pulse_configure,	\
	    .state = (void *)(uintptr_t)&(const smlm_pulse_recorder_t){	\
		.unit = (shared), .attach = (attaches) },		\
	    .ready = (flags), .name = (printed),			\
	    .admits = (const smlm_range_t[]){				\
		[SMLM_KINDS_PARAMETER_Pulse_line_line] = {		\
		    SMLM_KINDS_LEAST_Pulse_line_line,			\
		    SMLM_KINDS_GREATEST_Pulse_line_line },		\
		[SMLM_KINDS_PARAMETER_Pulse_line_trigger] = {		\
		    SMLM_KINDS_LEAST_Pulse_line_trigger,		\
		    SMLM_KINDS_GREATEST_Pulse_line_trigger } },		\
	    .ends = smlm_pulse_every_end,				\
	    .end_count = SMLM_KINDS_ENDS_Pulse_line, .unit = (in),	\
	    .places = (count),						\
	    .storage = { .fixed = (bytes) } }

#endif /* !SMLM_PULSE_H */
