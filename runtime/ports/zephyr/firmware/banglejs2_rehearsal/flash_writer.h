/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the closed flash's case writes, a page in each half of flash that nothing uses.
 */

#ifndef SMLM_BANGLEJS2_REHEARSAL_FLASH_WRITER_H
#define	SMLM_BANGLEJS2_REHEARSAL_FLASH_WRITER_H

#define	SMLM_REHEARSAL_LOWER_PAGE	0x60000u
#define	SMLM_REHEARSAL_UPPER_PAGE	0xC0000u

/* Each returns where the chip lets it write, and else ends in a bus fault. */
void	smlm_rehearsal_write_lower(void);
void	smlm_rehearsal_erase_lower(void);
void	smlm_rehearsal_write_upper(void);
void	smlm_rehearsal_erase_upper(void);

#endif /* !SMLM_BANGLEJS2_REHEARSAL_FLASH_WRITER_H */
