/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Pads that are looked at at a fixed pace while any of them changes, on every port:
 * one unit for a board, over which a knob's clicks are counted and a remote control's
 * codes are heard.
 *
 * The pace bounds the work, whatever the wires do.  A look reads each pad and tells
 * its line of a change.  Looks begin at a change and end once no pad has changed for
 * SMLM_LOOKS_REST_US: from then on the port reports the next change by an interrupt,
 * and the unit takes no time.  An interrupt that is taken begins the looks also when
 * the change is over by then, so each pad that is listened to costs at most one
 * interrupt for each such rest.
 *
 * A level that lasts longer than the distance between two looks is always seen.  What
 * is shorter may be missed.  A change is dated by the clock at the look that found it.
 */

#ifndef SMLM_LOOKS_H
#define	SMLM_LOOKS_H

#include <stdbool.h>
#include <stdint.h>

/*
 * The figures, stated here alone.  A board states SMLM_LOOKS_APART_US and
 * SMLM_LOOKS_REST_US to its unit in the ticks of its clock.  Where the first is no whole
 * number of them, the distance is at least SMLM_LOOKS_LEAST_US.  The places of a board's
 * table hold at most SMLM_LOOKS_PADS, which the unit does not check.
 */
enum {
	SMLM_LOOKS_APART_US = 125,
	SMLM_LOOKS_LEAST_US = 120,
	SMLM_LOOKS_REST_US = 20000,
	SMLM_LOOKS_PADS = 12,		/* the most that a look reads */
	SMLM_LOOKS_LINE_PADS = 2	/* the most of one line */
};

typedef struct smlm_looks smlm_looks_t;
typedef struct smlm_looks_line smlm_looks_line_t;
typedef struct smlm_looks_listener smlm_looks_listener_t;
typedef struct smlm_looks_port smlm_looks_port_t;

/*
 * A line: the pads of one part, in the storage of its owner, who states the first
 * group before smlm_looks_add and leaves the line alone until smlm_looks_remove.  A
 * pad is the port's number for it and is in one line at most.  rest is in ticks, at most
 * the unit's.  The second group is the unit's, of which the owner may read levels: bit i
 * is whether pads[i] was high at the last look.
 *
 * What the owner keeps beside the line and a listener writes, as a count, the owner
 * reads and changes under the port's lock.
 */
struct smlm_looks_line {
	const smlm_looks_listener_t *told;
	uint32_t		 pads[SMLM_LOOKS_LINE_PADS];
	uint32_t		 pad_count;
	uint32_t		 rest;

	smlm_looks_line_t	*next;
	uint64_t		 changed_at;	/* or when it was added */
	uint32_t		 levels;
	bool			 rested;	/* since changed_at, and told */
};

/*
 * What a line is told, under the unit's lock and with no call of the unit from there.
 *
 * changed: the pads were at the levels before for stood ticks and are at after now.
 * rested: the pads have stood for the line's rest.  It is told once for each rest, by
 * the first look behind it, and always before the change that ends it.
 *
 * A line that is added has not rested, however long its pads stood before.  Its first
 * rest may be told as late as the change that ends it, since adding begins no looks.
 */
struct smlm_looks_listener {
	void		(*changed)(smlm_looks_line_t *line, uint32_t before,
			    uint32_t after, uint64_t stood);
	void		(*rested)(smlm_looks_line_t *line);
};

/*
 * A board's unit.  The board states the first group and leaves the rest cleared.
 * apart is the distance between two looks and rest is how long no pad changes before
 * they end, both in ticks.
 */
struct smlm_looks {
	const smlm_looks_port_t	*port;
	uint32_t		 apart;
	uint32_t		 rest;

	smlm_looks_line_t	*first;
	uint64_t		 due;		/* the next look, while looking */
	uint64_t		 stirred_at;	/* the last change or report */
	bool			 looking;
};

/*
 * The port's side, called under the lock, which none but lock waits for.
 *
 * clock answers the time in ticks, which never goes back.
 *
 * level answers whether the pad is high.
 *
 * ask asks for one report once the pad is high, or low: a call of
 * smlm_looks_reported.  A pad that has the level when it is asked for, or takes it at
 * any time behind that, is reported, by a handler or by the call of ask itself.  forget
 * takes the asking back; a handler that is due already may still report.
 *
 * alarm sets the unit's timer, in place of what it was set to: once the clock reaches
 * at, which may be past, the port calls smlm_looks_due.  With SMLM_NEVER it calls
 * nothing, though a handler that is due already may still run.
 *
 * lock keeps every other context from running a function of this unit until unlock,
 * as the lock of a bus does, and may be taken again by a report within ask.  before is
 * what lock answered.
 */
struct smlm_looks_port {
	uint64_t	(*clock)(smlm_looks_t *looks);
	bool		(*level)(smlm_looks_t *looks, uint32_t pad);
	void		(*ask)(smlm_looks_t *looks, uint32_t pad, bool high);
	void		(*forget)(smlm_looks_t *looks, uint32_t pad);
	void		(*alarm)(smlm_looks_t *looks, uint64_t at);
	uint32_t	(*lock)(smlm_looks_t *looks);
	void		(*unlock)(smlm_looks_t *looks, uint32_t before);
};

/*
 * smlm_looks_add listens to a line that is not listened to, from the levels that its
 * pads have.  The port has made them inputs before.  Its listener, and those of other
 * lines, may be told of a change within the call.
 *
 * smlm_looks_remove ends that at once: behind it the unit neither reads the line's pads
 * nor touches the line.  Those of others go on.  A line that is not listened to is left
 * as it is.
 *
 * smlm_looks_stop removes every line, for an engine that is given up.  A handler that
 * is due behind it finds nothing to do and asks for nothing, so the unit is quiet, and
 * lines may be added again.
 */
void	smlm_looks_add(smlm_looks_t *looks, smlm_looks_line_t *line);
void	smlm_looks_remove(smlm_looks_t *looks, const smlm_looks_line_t *line);
void	smlm_looks_stop(smlm_looks_t *looks);

/*
 * What the port's handlers call: a pad was reported, and the timer's time has come.  The
 * handler rings the port's doorbell behind the call, since a line may have signaled.
 */
void	smlm_looks_reported(smlm_looks_t *looks);
void	smlm_looks_due(smlm_looks_t *looks);

#endif /* !SMLM_LOOKS_H */
