/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The speaker of a board (speaker.c) and its entry in the board's table, whose name on
 * every board is SPEAKER.  What plays its sounds is the board's player, of which a firmware
 * links one: an I2S transmitter with an amplifier behind it (speaker_i2s.c), or a unit that
 * makes waves on the loudspeaker's own pad (speaker_wave.c).  The board's board.h states
 * the runs of rest in which the player wakes, SMLM_ZEPHYR_SPEAKER_SILENT_RUNS, the level
 * at which it rests, SMLM_ZEPHYR_SPEAKER_REST, by how much recorded speech is softer there,
 * SMLM_ZEPHYR_SPEAKER_SOFTER, and what its own player asks beside them.
 * Only a firmware with the speaker's driver, SMLM_ZEPHYR_SPEAKER, has the entry.
 */

#ifndef SMLM_ZEPHYR_SPEAKER_H
#define	SMLM_ZEPHYR_SPEAKER_H

#ifdef SMLM_ZEPHYR_SPEAKER

#include "board.h"
#include "samples.h"

extern const smlm_samples_port_t	smlm_zephyr_speaker_port;
extern smlm_ready_t	smlm_zephyr_speaker_ready;

/* Whether the hardware has no run, and so reads no memory. */
bool	smlm_zephyr_speaker_quiet(void);

/* The handler of the player, once for each run that it reads no more. */
void	smlm_zephyr_speaker_sent(void);

/*
 * The player.  Each function is what the driver of sound asks of a port (samples.h), where
 * send is the start of a run, the one that lies at the place which of the output's two.
 * stop can also be called in a firmware that has failed, with runs in the hardware.
 */
void		smlm_zephyr_player_open(void);
bool		smlm_zephyr_player_stopped(void);
void		smlm_zephyr_player_send(smlm_samples_run_t *run, uint32_t which);
void		smlm_zephyr_player_stop(void);
uint32_t	smlm_zephyr_player_lock(void);
void		smlm_zephyr_player_unlock(uint32_t before);

/* The entry of a speaker at the unit in, which has the player's pads. */
#define	SMLM_ZEPHYR_SPEAKER_ENTRY(in)					\
	SMLM_SAMPLES_ENTRY((in), "SPEAKER", &smlm_zephyr_speaker_port,	\
	    &smlm_zephyr_speaker_ready),

#else

#define	SMLM_ZEPHYR_SPEAKER_ENTRY(in)

#endif /* SMLM_ZEPHYR_SPEAKER */

#endif /* !SMLM_ZEPHYR_SPEAKER_H */
