/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of the nRF54L15's registers and of the maker's names for them as the first
 * code of a start uses, for its test on a host, which has the functions.  The names are
 * nrfx's own, so that the code is compiled unchanged; nothing here is nrfx's code.
 */

#ifndef SMLM_FAKE_NRF54L15_START_H
#define	SMLM_FAKE_NRF54L15_START_H

#include <stdint.h>

typedef struct {
	uint32_t	CONSTLATSTAT;
} NRF_POWER_Type;

typedef struct NRF_RESET_Type NRF_RESET_Type;

/* Each use of the registers gives the chip time, in which its status may change. */
#define	NRF_POWER	(smlm_fake_power())
#define	NRF_RESET	((NRF_RESET_Type *)nullptr)
#define	POWER_CONSTLATSTAT_STATUS_Msk	0x1u

NRF_POWER_Type	*smlm_fake_power(void);

/* The reasons of a reset, at the chip's bits. */
#define	NRF_RESET_RESETREAS_RESETPIN_MASK	(1u << 0)
#define	NRF_RESET_RESETREAS_DOG0_MASK		(1u << 1)
#define	NRF_RESET_RESETREAS_DOG1_MASK		(1u << 2)
#define	NRF_RESET_RESETREAS_CTRLAPSOFT_MASK	(1u << 3)
#define	NRF_RESET_RESETREAS_SREQ_MASK		(1u << 6)
#define	NRF_RESET_RESETREAS_LOCKUP_MASK		(1u << 7)

typedef enum {
	NRF_POWER_TASK_CONSTLAT,
	NRF_POWER_TASK_LOWPWR,
} nrf_power_task_t;

void		nrf_power_task_trigger(NRF_POWER_Type *power,
		    nrf_power_task_t task);
void		nrf_power_gpregret_set(NRF_POWER_Type *power, uint32_t n,
		    uint32_t value);
uint32_t	nrf_power_gpregret_get(NRF_POWER_Type const *power, uint32_t n);
uint32_t	nrf_reset_resetreas_get(NRF_RESET_Type const *reset);
void		nrf_reset_resetreas_clear(NRF_RESET_Type *reset, uint32_t mask);

[[noreturn]] void	NVIC_SystemReset(void);
void		SystemInit(void);

/* Zephyr's. */
void		soc_reset_hook(void);

#endif /* !SMLM_FAKE_NRF54L15_START_H */
