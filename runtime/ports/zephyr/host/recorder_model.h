/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A model of the two blocks of a Nordic chip that record timed pulses, of their pads and
 * of the processor's interrupts, behind the names of fake_recorder.h.  Time is in
 * nanoseconds and passes as the test has it pass, and in the glue's own waits.  What the
 * glue may not do of the two ends the test.
 */

#ifndef SMLM_RECORDER_MODEL_H
#define	SMLM_RECORDER_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#define	RECORDER_MODEL_NEVER	UINT64_MAX

typedef struct recorder_model {
	uint64_t	now;

	/* ---- stated by the test, over recorder_model_reset ---- */

	/*
	 * Whether something wired to the pad pulls it low at a time, and until when that
	 * stays so.
	 */
	bool		(*pulls)(uint32_t pad, uint64_t at, uint64_t *until);
	/* The unit has moved the pad, at a time that has just passed. */
	void		(*moves)(uint32_t pad, bool high, uint64_t at);
	/*
	 * How long behind the pulse's edge the sample is taken that the glue knows, less than
	 * a sample's time; and below 0 how long before it, so that the next is the first.
	 */
	int32_t		phase;
	/* The handler of a turn's end is kept from running. */
	bool		held;
	/* The transfer of the next turn that ends is short of its samples. */
	bool		cut;

	/* ---- seen ---- */

	uint64_t	moment;		/* at which the last turn's pulse began */
	uint64_t	ends;		/* the last sample of the turn, or NEVER */
	uint8_t		*from;		/* where the samples of the last turn go */
	uint32_t	bytes;
	uint32_t	interrupts;
	int32_t		latency;	/* the requests for it that stand */
} recorder_model_t;

extern recorder_model_t	recorder_model;

/* Called as the driver rings the doorbell, unless it is null. */
extern void	(*recorder_model_rung)(void);

/* The chip behind a reset, with the glue's interrupt connected. */
void	recorder_model_reset(void);

/* Goes on to a time, or by so long, with every handler that is due. */
void	recorder_model_pass_to(uint64_t time);

/* Runs what is pended or due, as the processor does where nothing masks it. */
void	recorder_model_interrupts(void);

/* Whether a pad is at rest: a line's, let go, or one that is driven low. */
bool	recorder_model_let_go(uint32_t pad);
bool	recorder_model_driven_low(uint32_t pad);

/* The level of a pad at a time that has not passed the last act on it. */
bool	recorder_model_level(uint32_t pad, uint64_t at);

/* Whether both blocks are off and the memory is nobody's but the program's. */
bool	recorder_model_settled(void);

#endif /* !SMLM_RECORDER_MODEL_H */
