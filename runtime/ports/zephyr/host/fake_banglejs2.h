/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of the nRF52840's registers and of the maker's names for them as the
 * Bangle.js 2's own code uses, as plain memory, for its test on a host.  The names are
 * the maker's own, so that the code is compiled unchanged; nothing here is the maker's
 * code.
 */

#ifndef SMLM_FAKE_BANGLEJS2_H
#define	SMLM_FAKE_BANGLEJS2_H

#include <stdint.h>

enum {
	SMLM_FAKE_RELOADS = 8,
	SMLM_FAKE_REGIONS = 8,
	SMLM_FAKE_PADS = 32,
};

typedef struct {
	uint32_t	RUNSTATUS;
	uint32_t	CRV;
	uint32_t	RREN;
	uint32_t	CONFIG;
	uint32_t	RR[SMLM_FAKE_RELOADS];
} NRF_WDT_Type;

typedef struct {
	struct {
		uint32_t	ADDR;
		uint32_t	SIZE;
		uint32_t	PERM;
	}		ACL[SMLM_FAKE_REGIONS];
} NRF_ACL_Type;

typedef struct {
	uint32_t	OUTSET;
	uint32_t	OUTCLR;
	uint32_t	IN;
	uint32_t	PIN_CNF[SMLM_FAKE_PADS];
} NRF_GPIO_Type;

typedef struct {
	uint32_t	TASKS_LFCLKSTART;
	uint32_t	EVENTS_LFCLKSTARTED;
	uint32_t	INTENSET;
	uint32_t	LFCLKSTAT;
	uint32_t	LFCLKSRC;
} NRF_CLOCK_Type;

/* The test sees each use of the registers before it happens. */
#define	NRF_WDT	(smlm_fake_watchdog())
#define	NRF_ACL	(smlm_fake_access_control())
#define	NRF_P0	(smlm_fake_pads())
#define	NRF_CLOCK	(smlm_fake_clock())

NRF_WDT_Type	*smlm_fake_watchdog(void);
NRF_ACL_Type	*smlm_fake_access_control(void);
NRF_GPIO_Type	*smlm_fake_pads(void);
NRF_CLOCK_Type	*smlm_fake_clock(void);

#define	WDT_RUNSTATUS_RUNSTATUS_Running	1u
#define	WDT_CONFIG_SLEEP_Pos		0u
#define	WDT_CONFIG_SLEEP_Msk		(1u << WDT_CONFIG_SLEEP_Pos)
#define	WDT_CONFIG_SLEEP_Run		1u
#define	WDT_RREN_RR0_Msk		1u
#define	WDT_RR_RR_Reload		0x6E524635u

#define	ACL_ACL_PERM_WRITE_Pos		1u
#define	ACL_ACL_PERM_WRITE_Disable	1u

#define	GPIO_PIN_CNF_DIR_Pos		0u
#define	GPIO_PIN_CNF_DIR_Msk		(1u << GPIO_PIN_CNF_DIR_Pos)
#define	GPIO_PIN_CNF_DIR_Input		0u
#define	GPIO_PIN_CNF_DIR_Output		1u
#define	GPIO_PIN_CNF_INPUT_Pos		1u
#define	GPIO_PIN_CNF_INPUT_Msk		(1u << GPIO_PIN_CNF_INPUT_Pos)
#define	GPIO_PIN_CNF_INPUT_Connect	0u
#define	GPIO_PIN_CNF_INPUT_Disconnect	1u
#define	GPIO_PIN_CNF_PULL_Pos		2u
#define	GPIO_PIN_CNF_PULL_Msk		(3u << GPIO_PIN_CNF_PULL_Pos)
#define	GPIO_PIN_CNF_PULL_Pullup	3u

#define	CLOCK_LFCLKSTAT_STATE_Msk	(1u << 16)
#define	CLOCK_LFCLKSTAT_SRC_Xtal	1u
#define	CLOCK_LFCLKSRC_SRC_RC		0u
#define	CLOCK_INTENSET_LFCLKSTARTED_Msk	(1u << 1)

void		__disable_irq(void);
uint32_t	__get_PRIMASK(void);
void		__set_PRIMASK(uint32_t masked);
void		__DSB(void);
[[noreturn]] void	NVIC_SystemReset(void);

/* A number drawn at random, which the test gives. */
uint32_t	sys_rand32_get(void);

#endif /* !SMLM_FAKE_BANGLEJS2_H */
