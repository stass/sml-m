/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Sound on every port: the one driver of the kind Samples.output, the functions that a
 * port gives it for the hardware that plays and the report that it takes, and the row
 * of a board's table.
 *
 * The program writes blocks of samples into the output's room, or blocks of recorded speech,
 * of which the driver makes samples at once, in the same place and by the same law.  The
 * driver makes runs of levels of them all, and the hardware plays one run while it has the
 * next, so that it goes from one to the other with no work of the processor between two
 * samples.
 *
 * All of that memory lies in the output's place, and each piece of it has one owner.
 * A block is the program's while it is lent, the driver's from its close until the last
 * of its samples is in a run or is cut, and free otherwise.  A run is the hardware's
 * from its start to its report, whatever the program does meanwhile and also behind its
 * end, and the driver's at every other time.
 *
 * The hardware rests at a level that its port states: 0 where a sound swings around the
 * middle, as on I2S, and the lowest on a pad that is low between two sounds.  The driver
 * goes from there to a sound, from a sound to there, and from where a cut left the output
 * to the next one in steps of at most SMLM_SAMPLES_FADE_STEP, by levels of its own.
 * Hardware that begins anew first plays as many runs of rest as its port states, in which
 * an amplifier wakes that slept without its clocks.  A whole run of rest goes behind the
 * last sound, so that hardware which stops then cuts nothing else.  Every other level is a
 * sample's, as the law or the speech has it, and no driver and no port makes a sound louder
 * or softer, but for speech by the share that a port states.  Only a port whose loudspeaker is
 * part of the board holds each level to the most that this loudspeaker may have, where there is
 * such a level.
 *
 * Recorded speech comes by one of two codecs (speech.h, speech_gsm.h), and a block says by its
 * length by which.  One of the denser codec is played on from the one before it.  Where the last
 * that the program handed over was another thing, or a cut or an end came between, it begins a
 * recording.  A program that is late lost no block, so what it sends then goes on.
 *
 * Recorded speech has half as many levels as are played.  Between each two goes one that
 * the filter of half_band.h finds from four on each side, so speech is heard half a
 * thousandth of a second later, and the last three of its levels in a sound are not.
 *
 * A gap is a place where a sound went to rest, or the hardware stopped in it, and more was
 * accepted behind that with no cut between.  Each holder has a count of its own.
 */

#ifndef SMLM_SAMPLES_H
#define	SMLM_SAMPLES_H

#include <stdbool.h>
#include <stdint.h>

#include "half_band.h"
#include "smlm_kind_Samples_output.h"
#include "smlm_kinds.h"
#include "smlmicro.h"
#include "speech.h"
#include "speech_gsm.h"

#define	SMLM_SAMPLES_A_SECOND		16000
#define	SMLM_SAMPLES_BLOCK		512	/* bytes, a sample each */
#define	SMLM_SAMPLES_BLOCKS		8
#define	SMLM_SAMPLES_RUN		128	/* levels: 8 ms */
#define	SMLM_SAMPLES_RUNS		2	/* that the hardware has at once */
#define	SMLM_SAMPLES_FADE_STEP		256	/* of a full scale of 32768 */

typedef struct smlm_samples_output smlm_samples_output_t;

/*
 * A run: the levels as the driver writes them, and the room for them as an I2S block
 * sends them, a frame of two channels of 16 bits for each level.
 */
typedef union smlm_samples_run {
	int16_t		levels[SMLM_SAMPLES_RUN];
	uint32_t	frames[SMLM_SAMPLES_RUN];
} smlm_samples_run_t;

/*
 * What a block of the room holds: samples, of which a second of recorded speech has half as
 * many as the output plays.  While they are made of a recorded block their levels lie there.
 */
typedef union smlm_samples_block {
	uint8_t		samples[SMLM_SAMPLES_BLOCK];
	int16_t		levels[SMLM_SAMPLES_BLOCK / sizeof(int16_t)];
} smlm_samples_block_t;

static_assert(2 * SMLM_SPEECH_A_SECOND == SMLM_SAMPLES_A_SECOND &&
    SMLM_SPEECH_BLOCK_BYTES <= SMLM_SAMPLES_BLOCK &&
    SMLM_SPEECH_BLOCK_SAMPLES <= SMLM_SAMPLES_BLOCK / sizeof(int16_t) &&
    SMLM_SPEECH_GSM_BLOCK_BYTES <= SMLM_SPEECH_BLOCK_BYTES &&
    SMLM_SPEECH_GSM_FRAME_SAMPLES +
    SMLM_SPEECH_GSM_FRAME_SAMPLES * sizeof(int16_t) <= SMLM_SAMPLES_BLOCK,
    "a block of speech has room, and its levels while samples are made of them");

/*
 * The port's side: the functions of one output, a constant that its entry names.  None
 * of them waits or calls a function below, and stopped, start and stop are called under
 * the lock.
 *
 * rest is the level at which the hardware rests: what its pads are without a run.
 * silent_runs is the count of runs of that level that it needs before a sound, whenever
 * it begins anew.
 * softer is by how many parts of 256 recorded speech is played softer than it was made.  A
 * microphone makes it up to three quarters of the full scale, so this is 0 but where the
 * loudspeaker is held to less than that.
 *
 * open brings the hardware to its first state: it stands still and drives none of its
 * pads, whatever an engine before left there.  It is called once, as an engine
 * configures the output, with no run in the hardware.
 *
 * start hands the hardware a run, at most SMLM_SAMPLES_RUNS at once, which it plays
 * behind the one that it has with no gap and no level between them.  The port first
 * writes the levels in the form that its hardware sends, in the same memory, and sees
 * to it that the hardware reads what was written, as where a cache lies between.  Where
 * the hardware stands still, start takes the pads and begins the clocks with the run.
 * Hardware that has played every run and finds none stops, falls to rest and never plays
 * one again; the next start begins it anew.
 *
 * stopped answers whether a start would begin the hardware anew, since it was never
 * started or ran out of runs because the handler is late.  The driver asks it under the
 * lock before it makes a run, whether a close or a report is the reason.  It is false
 * only where a run that is started now joins the one before it: a port whose hardware
 * can no longer join a run answers true while a queue still plays, and what that queue
 * holds may then be lost.  Hardware that runs out between the answer and the start, in
 * the time of making one run, jumps to the run's first level: a click, and the beginning
 * of what follows lost to an amplifier that wakes.
 *
 * The port reports each run once, in their order, by smlm_samples_ended from a handler or
 * a thread of its own, when the hardware reads nothing of it any more.  The last levels
 * may still be in a queue of the hardware's, of less than a run.  A report is due
 * before the run behind it ends, which is within 8 ms.
 *
 * stop is called in the report of the last run, which was of rest, and no run is left.  It
 * drops what a queue still holds of it, stops the clocks together and holds every pad
 * low, until the next start.
 *
 * lock keeps every other context from running a function of the output's until unlock,
 * whichever context it is called in, and before is what it answered.  It is held while
 * up to two runs are made, so a port states what that makes its other handlers wait.
 *
 * The port may keep the output's address from a start on and forgets it in stop, behind
 * which the driver touches the output no more in that report.  So the port is quiet where
 * it holds no address of an output, as another context may read under the lock.
 */
typedef struct smlm_samples_port {
	int32_t		rest;
	uint32_t	silent_runs;
	int32_t		softer;
	void		(*open)(smlm_samples_output_t *output);
	bool		(*stopped)(smlm_samples_output_t *output);
	void		(*start)(smlm_samples_output_t *output,
			    smlm_samples_run_t *run);
	void		(*stop)(smlm_samples_output_t *output);
	uint32_t	(*lock)(void);
	void		(*unlock)(uint32_t before);
} smlm_samples_port_t;

/*
 * An output's place.  The configuration writes the first group, and the rest is 0 for an
 * output that has not played.  The blocks from first on are accepted, used samples of the
 * first are in runs already, and the one behind them is the next to be lent.  A length is
 * in the samples that the output plays.
 */
struct smlm_samples_output {
	const smlm_samples_port_t *port;
	smlm_ready_t	*ready;

	uint32_t	 first;
	uint32_t	 accepted;	/* blocks */
	uint32_t	 used;
	uint32_t	 next_run;
	uint32_t	 playing;	/* runs without a report */
	uint32_t	 silent;	/* runs of rest that it still needs */
	int32_t		 level;		/* the last of the last run */
	uint32_t	 gaps;		/* since the last cut */
	bool		 in_a_sound;	/* that level is a sound's */
	bool		 owes_rest;	/* a run of it behind the last one */
	bool		 ran_dry;	/* a sound came to its end, if nothing follows */
	bool		 lent;
	bool		 refused;	/* Busy was answered, and no signal since */
	bool		 ended;		/* a holder, whose end goes on */

	smlm_speech_gsm_decoder_t decoder;
	bool		 speaks;	/* the last block accepted was the decoder's */
	/* The last levels of speech, the newest last, and 0 where there was none. */
	int16_t		 spoken[SMLM_HALF_BAND_LEVELS];
	uint16_t	 lengths[SMLM_SAMPLES_BLOCKS];
	bool		 is_speech[SMLM_SAMPLES_BLOCKS];
	smlm_samples_block_t room[SMLM_SAMPLES_BLOCKS];
	smlm_samples_run_t runs[SMLM_SAMPLES_RUNS];
};

/* The report of a run's end, after which the port rings its doorbell. */
void	smlm_samples_ended(smlm_samples_output_t *output);

/* What an entry has for the functions of the kind, and for its ends. */
extern smlm_device_call_t *const
    smlm_samples_calls[SMLM_KINDS_OPERATIONS_Samples_output];
extern const smlm_scope_t
    smlm_samples_scopes[SMLM_KINDS_OPERATIONS_Samples_output];
extern const uint8_t smlm_samples_ends[SMLM_KINDS_ENDS_Samples_output];
smlm_device_configure_t	smlm_samples_configure;
smlm_device_reset_t	smlm_samples_reset;

/* The entry of the unit in, whose hardware is by, a smlm_samples_port_t. */
#define	SMLM_SAMPLES_ENTRY(in, printed, by, flag)			\
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Samples_output],	\
	    .calls = smlm_samples_calls, .scopes = smlm_samples_scopes,	\
	    .reset = smlm_samples_reset,				\
	    .state = (void *)(uintptr_t)(by),				\
	    .configure = smlm_samples_configure,			\
	    .ready = (flag), .name = (printed),				\
	    .ends = smlm_samples_ends,					\
	    .end_count = SMLM_KINDS_ENDS_Samples_output,		\
	    .unit = (in), .places = 1,					\
	    .storage = { .fixed = sizeof(smlm_samples_output_t) } }

#endif /* !SMLM_SAMPLES_H */
