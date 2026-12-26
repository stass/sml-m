/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A board's own check of what apps ask of its radio: whether all of their
 * characteristics and the advertisement make a table and two packets that
 * native code can be handed.  An image is input whoever built it, so this and no
 * compiler is what the radio's stack relies on.
 */

#ifndef SMLM_BLUETOOTH_CHECK_H
#define	SMLM_BLUETOOTH_CHECK_H

#include "smlmicro.h"

/*
 * What the check answers, beside the numbers of its rules
 * (smlm_bluetooth_check_rule_t), for a board's table that it is not for: one
 * with an entry of another kind in the unit, or with more places than a board
 * has.
 */
#define	SMLM_BLUETOOTH_CHECK_TABLE	255

/*
 * The check of the unit whose entries are of the kinds Bluetooth.characteristic
 * and Bluetooth.advertisement, with the places that the specification gives
 * each.  Of several faults it answers the
 * rule with the least number, and the first binding that breaks it.
 */
smlm_unit_check_t	smlm_bluetooth_check;

#endif /* !SMLM_BLUETOOTH_CHECK_H */
