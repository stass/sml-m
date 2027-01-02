/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A microphone on every port: the one driver of the kind Samples.input, the functions that
 * a port gives it for the hardware that listens and the report that it takes, and the row
 * of a board's table.
 *
 * The hardware takes samples by itself, SMLM_SAMPLES_HEARD_A_SECOND of them, and writes
 * them in runs, one while the driver has the one before.  Everything that a holder learns
 * is made from these runs, where the driver is handed one (smlm_samples_heard).
 *
 * Both runs lie in the input's place.  A run is the hardware's from the start, or from the
 * return of its report, until its next report or the return of the stop, and nobody else
 * reads it then.  The run that is being written when a holder ends is reported to nobody.
 * Its bytes stay in the place, where no operation reaches them, until a start writes there.
 *
 * The driver keeps the loudest run since its figure was last asked for.  How loud a run is
 * is the mean of the squares of its levels around their own mean, so a level at which the
 * hardware rests is nothing heard.
 *
 * While it records it also makes the levels of speech of each run (voice.h) and gathers
 * them to a frame, which is what a codec makes bytes of at once: a whole block of the one that
 * every program gets (speech.h), half a block of the denser one (speech_gsm.h), which a
 * binding's parameter asks for.  The work on a frame has parts, and a run is followed by so few
 * of them that a handler is short and a frame is still done before the next one is there.  So
 * there are two frames at the most, one that is gathered and one at work.
 *
 * A block is the driver's until it is taken, the program's while it is lent, and keeps its
 * place then whatever the program asks for meanwhile.  Where the room is full the levels are
 * counted and dropped before they are coded, and so are all behind them until the program was
 * told how many: so what is missing is always behind every block that the room has.  A block
 * that a loss or the end cuts short is kept with the frames that it has.
 */

#ifndef SMLM_SAMPLES_INPUT_H
#define	SMLM_SAMPLES_INPUT_H

#include <stdbool.h>
#include <stdint.h>

#include "smlm_kind_Samples_input.h"
#include "smlm_kinds.h"
#include "smlmicro.h"
#include "speech.h"
#include "speech_gsm.h"
#include "voice.h"

/* The rate, from which a port takes its clocks, and a run of 8 ms of it. */
#define	SMLM_SAMPLES_HEARD_A_SECOND	16000
#define	SMLM_SAMPLES_HEARD_RUN		(SMLM_SAMPLES_HEARD_A_SECOND / 125)
#define	SMLM_SAMPLES_HEARD_RUNS		2
#define	SMLM_SAMPLES_HEARD_BLOCKS	8	/* of speech, a quarter of a second or more */
/* Room for two frames of the denser codec, which is more than one of the other. */
#define	SMLM_SAMPLES_HEARD_LEVELS	(2 * SMLM_SPEECH_GSM_FRAME_SAMPLES)

typedef struct smlm_samples_input smlm_samples_input_t;

/*
 * The port's side: the functions of one input, a constant that its entry names.  None of
 * them calls a function below or waits, but for a time that the chip fixes, and start and
 * stop are called under the lock.
 *
 * settling_runs is the count of runs behind each start in which the microphone and what
 * feeds it come to rest, and which nobody is told of.
 *
 * least_decibels is how loud a sound is whose run has a mean square of 1: the decibels of
 * sound pressure of one step of a level.  It follows from the microphone's sensitivity and
 * the hardware's scale, and a run that is quieter is answered as it.
 *
 * greatest_factor is by how much a recording is louder at the most than what the hardware
 * writes (voice.h), from 1 to SMLM_VOICE_GREATEST_FACTOR: what makes a voice at half a meter
 * about as loud as the scale bears.
 *
 * most_hiss is how strong the hardware's own noise can be in what it writes, as the root of
 * its mean square, with which a recording is cleaned of it: at most 32,767, and 0 where it is less than a
 * person hears, and then a recording is what it was heard as.
 *
 * open brings the hardware to its first state, in which it stands still and the microphone
 * has no supply, whatever an engine before left there.  It is called once, as an engine
 * configures the input, and no report comes behind it of a run from before.
 *
 * start gives the microphone its supply and begins with the input's first run.  The
 * hardware goes from one run to the other with no sample missing between them.
 *
 * The port reports each run once, in their order, by smlm_samples_heard, when the hardware
 * writes nothing of it any more.  It calls that under the lock, or from the handler that the
 * lock keeps out.  The work on a whole run is done in the call, and with it a share of a
 * frame's, which for the denser codec is the most of it: so a port lets other handlers in
 * meanwhile, or states what that makes them wait.  The end of a recording and a loss do up to
 * two frames' at once.  It hands on no run that is written again meanwhile: where a report is
 * later than the run behind it bears, the port says how many runs are missing behind it, by
 * smlm_samples_missed under the same lock, and begins anew with the first run.
 *
 * stop ends the hardware's work and takes the supply.  It may be called in a report, whose
 * run is the last of a recording.  When it returns no run is written any more, and no report
 * comes of one from before it.  The port forgets the input's address
 * there, so it is quiet where it holds none.
 *
 * lock keeps every other context from running a function of the input's until unlock,
 * whichever context it is called in, and before is what it answered.
 */
typedef struct smlm_samples_source {
	uint32_t	settling_runs;
	int32_t		least_decibels;
	uint32_t	greatest_factor;
	uint32_t	most_hiss;
	void		(*open)(smlm_samples_input_t *input);
	void		(*start)(smlm_samples_input_t *input);
	void		(*stop)(smlm_samples_input_t *input);
	uint32_t	(*lock)(void);
	void		(*unlock)(uint32_t before);
} smlm_samples_source_t;

/*
 * The blocks, and what a codec carries from a frame to the next.  The denser codec's blocks are
 * so much smaller that what it carries has room beside them.
 */
typedef union smlm_samples_heard_speech {
	struct {
		uint8_t			room[SMLM_SAMPLES_HEARD_BLOCKS][SMLM_SPEECH_BLOCK_BYTES];
		smlm_speech_encoder_t	encoder;
	} plain;
	struct {
		uint8_t	room[SMLM_SAMPLES_HEARD_BLOCKS][SMLM_SPEECH_GSM_BLOCK_BYTES];
		smlm_speech_gsm_encoder_t encoder;
	} dense;
} smlm_samples_heard_speech_t;

static_assert(SMLM_SPEECH_BLOCK_SAMPLES <= SMLM_SAMPLES_HEARD_LEVELS &&
    sizeof(((smlm_samples_heard_speech_t *)0)->dense) <=
    sizeof(((smlm_samples_heard_speech_t *)0)->plain),
    "a recording by the denser codec takes no more room");

/*
 * An input's place.  The configuration writes the first group, and the others are 0 then.
 * The second means nothing at rest but for refused.  The input records while left is not 0.
 * Of the blocks of the room, kept from first on are there, of which the first may be lent, and
 * the one behind them is in the making where it has bytes.  Of the levels, gathered from
 * gathers on are of the next frame, and the frame at works is at work while it has parts.
 */
struct smlm_samples_input {
	const smlm_samples_source_t *source;
	smlm_ready_t	*ready;
	bool		 is_dense;	/* the codec of its recordings */

	bool		 listens;
	bool		 is_measured;	/* loudest is a run's, which nobody was told of */
	bool		 refused;	/* Empty was answered, and no signal since */
	uint32_t	 settling;	/* runs that are still passed over */
	uint64_t	 loudest;	/* the square of a run times its length squared */

	uint64_t	 left;		/* levels that the recording still wants */
	uint32_t	 lost;		/* levels behind the blocks that are there */
	uint32_t	 gathers;
	uint32_t	 gathered;
	uint32_t	 works;
	uint32_t	 worked;	/* the levels of the frame at work */
	uint32_t	 parts;		/* of its work, still to be done */
	uint32_t	 first;
	uint32_t	 kept;
	uint32_t	 made;		/* bytes of the block in the making */
	bool		 lent;
	bool		 refused_take;	/* Empty was answered, and no signal since */
	smlm_voice_t	 voice;
	int16_t		 levels[SMLM_SAMPLES_HEARD_LEVELS];
	uint8_t		 lengths[SMLM_SAMPLES_HEARD_BLOCKS];
	smlm_samples_heard_speech_t speech;

	int16_t		 runs[SMLM_SAMPLES_HEARD_RUNS][SMLM_SAMPLES_HEARD_RUN];
};

/* The report of a run that is full, behind which the port rings its doorbell. */
void	smlm_samples_heard(smlm_samples_input_t *input,
	    const int16_t run[SMLM_SAMPLES_HEARD_RUN]);

/*
 * So many runs at the least were written behind the last report and are in none.  The input
 * may rest behind that, as it does behind a report.
 */
void	smlm_samples_missed(smlm_samples_input_t *input, uint32_t runs);

/* What an entry has for the functions of the kind, and for its ends. */
extern smlm_device_call_t *const
    smlm_samples_input_calls[SMLM_KINDS_OPERATIONS_Samples_input];
extern const smlm_scope_t
    smlm_samples_input_scopes[SMLM_KINDS_OPERATIONS_Samples_input];
extern const uint8_t smlm_samples_input_ends[SMLM_KINDS_ENDS_Samples_input];
/* Every port has both codecs. */
extern const smlm_range_t smlm_samples_input_codecs[SMLM_KINDS_PARAMETERS_Samples_input];
smlm_device_configure_t	smlm_samples_input_configure;
smlm_device_reset_t	smlm_samples_input_reset;

/* The entry of the unit in, whose hardware is by, a smlm_samples_source_t. */
#define	SMLM_SAMPLES_INPUT_ENTRY(in, printed, by, flag)			\
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Samples_input],	\
	    .admits = smlm_samples_input_codecs,			\
	    .calls = smlm_samples_input_calls,				\
	    .scopes = smlm_samples_input_scopes,			\
	    .reset = smlm_samples_input_reset,				\
	    .state = (void *)(uintptr_t)(by),				\
	    .configure = smlm_samples_input_configure,			\
	    .ready = (flag), .name = (printed),				\
	    .ends = smlm_samples_input_ends,				\
	    .end_count = SMLM_KINDS_ENDS_Samples_input,			\
	    .unit = (in), .places = 1,					\
	    .storage = { .fixed = sizeof(smlm_samples_input_t) } }

#endif /* !SMLM_SAMPLES_INPUT_H */
