/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port of a Bluetooth characteristic that a test scripts: its lock and its two
 * signals, which are counted.  step is called wherever another context may run:
 * before the lock is taken, after it is let go, and in each signal.
 *
 * Of a characteristic that is watched, what the lock guards is in its place only
 * while the lock is held.  Otherwise it is in guarded, where a test looks at it,
 * and other values stand in its place, so an access without the lock reads those,
 * or writes what the next lock forgets.
 */

#ifndef SMLM_CHARACTERISTIC_SCRIPT_H
#define	SMLM_CHARACTERISTIC_SCRIPT_H

#include <stdbool.h>
#include <stdint.h>

#include "characteristic.h"

typedef struct smlm_characteristic_guarded {
	smlm_characteristic_value_t	value;
	uint32_t			writes;
	uint32_t			listener;
	bool				owed;
} smlm_characteristic_guarded_t;

typedef struct smlm_characteristic_script {
	void		(*step)(void);		/* or null */
	uint32_t	wakes;
	uint32_t	rings;
	bool		locked;
	bool		broken;			/* a call out of its place */
	smlm_characteristic_t	*watched;	/* or null */
	smlm_characteristic_guarded_t guarded;
} smlm_characteristic_script_t;

extern smlm_characteristic_script_t smlm_characteristic_script;

/* Starts the script anew over a characteristic, which it watches. */
void	smlm_characteristic_script_watch(smlm_characteristic_t *characteristic);

#endif /* !SMLM_CHARACTERISTIC_SCRIPT_H */
