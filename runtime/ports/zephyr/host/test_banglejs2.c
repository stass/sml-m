/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The Bangle.js 2's first code (glue/boards/banglejs2_start.c), its feeder of the
 * watchdog (banglejs2_feed.c) and its start of the slow clock (banglejs2_clock.c) over
 * the chip's registers as plain memory.  A region of the access control takes no write
 * once it has been set, as the chip's.
 */

#include <setjmp.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "banglejs2.h"
#include "fake_banglejs2.h"

enum {
	PAGE_BYTES = 4096,
	FLASH_PAGES = 256,
	NO_WRITES = 2,
	/* An output with its input buffer off, and an input with its pull-up. */
	OUTPUT = 0x3,
	BUTTON_INPUT = 0xc,
	ASKED = 0xf,
	/* Every value of a pad's configuration: its highest bit is of the sense. */
	CONFIGURATIONS = 1 << 18,
	PATTERN = 0x5a5a5a5a,
};

static struct {
	NRF_WDT_Type	watchdog;
	NRF_ACL_Type	access;
	NRF_GPIO_Type	pads;
	NRF_CLOCK_Type	clock;
	/* The regions that a loader has set, a bit for each, and what they hold. */
	uint32_t	taken;
	NRF_ACL_Type	kept;
	/* The pads that were set low. */
	uint32_t	low;
	bool		masked;
	bool		feeding;
} chip;

static jmp_buf reset_vector;

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
	exit(1);
}

/* ---- the chip ---- */

NRF_WDT_Type *
smlm_fake_watchdog(void)
{
	CHECK(chip.masked);
	return (&chip.watchdog);
}

/* A write into a region that is taken is gone by the next use. */
NRF_ACL_Type *
smlm_fake_access_control(void)
{
	size_t region;

	for (region = 0; region < SMLM_FAKE_REGIONS; region++) {
		if ((chip.taken >> region & 1) != 0)
			chip.access.ACL[region] = chip.kept.ACL[region];
	}
	return (&chip.access);
}

NRF_GPIO_Type *
smlm_fake_pads(void)
{
	/* The button is read, as the watchdog is fed, with no way in between. */
	CHECK(chip.masked);
	if (chip.feeding)
		CHECK(chip.watchdog.RR[0] == 0);
	chip.low |= chip.pads.OUTCLR;
	chip.pads.OUTCLR = 0;
	return (&chip.pads);
}

void
__disable_irq(void)
{
	chip.masked = true;
}

uint32_t
__get_PRIMASK(void)
{
	return (chip.masked);
}

void
__set_PRIMASK(uint32_t masked)
{
	chip.masked = masked != 0;
}

void
__DSB(void)
{
}

[[noreturn]] void
NVIC_SystemReset(void)
{
	longjmp(reset_vector, 1);
}

/* ---- the first code ---- */

/* The chip as the maker's loader leaves it, with every pad in some state. */
static void
leave_the_loader(void)
{
	memset(&chip, 0, sizeof(chip));
	chip.watchdog = (NRF_WDT_Type){
		.RUNSTATUS = 1, .CRV = 5 * 32768, .RREN = 1, .CONFIG = 1,
	};
	memset(&chip.pads, PATTERN & 0xff, sizeof(chip.pads));
	chip.pads.OUTCLR = 0;
}

/* A region that a loader closed, or half closed, before. */
static void
take(size_t region, uint32_t start, uint32_t bytes, uint32_t permission)
{
	chip.taken |= 1u << region;
	chip.kept.ACL[region].ADDR = start;
	chip.kept.ACL[region].SIZE = bytes;
	chip.kept.ACL[region].PERM = permission;
}

/* Whether the first code goes on; else it has reset the chip. */
static bool
goes_on(void)
{
	if (setjmp(reset_vector) != 0)
		return (false);
	soc_early_reset_hook();
	return (true);
}

static bool
is_closed(uint32_t address)
{
	NRF_ACL_Type *access = smlm_fake_access_control();
	size_t region;

	for (region = 0; region < SMLM_FAKE_REGIONS; region++) {
		if (access->ACL[region].PERM == NO_WRITES &&
		    address - access->ACL[region].ADDR < access->ACL[region].SIZE)
			return (true);
	}
	return (false);
}

static void
check_flash_is_closed(void)
{
	uint32_t page;

	for (page = 0; page < FLASH_PAGES; page++)
		CHECK(is_closed(page * PAGE_BYTES));
}

static void
test_start(void)
{
	NRF_WDT_Type watchdog;

	leave_the_loader();
	watchdog = chip.watchdog;
	CHECK(goes_on());
	CHECK(chip.masked);
	check_flash_is_closed();
	CHECK(memcmp(&chip.watchdog, &watchdog, sizeof(watchdog)) == 0);
	CHECK(chip.low == (1u << SMLM_BANGLEJS2_SCREEN |
	    1u << SMLM_BANGLEJS2_BACKLIGHT | 1u << SMLM_BANGLEJS2_MOTOR));
	CHECK(chip.pads.PIN_CNF[SMLM_BANGLEJS2_SCREEN] == OUTPUT);
	CHECK(chip.pads.PIN_CNF[SMLM_BANGLEJS2_BACKLIGHT] == OUTPUT);
	CHECK(chip.pads.PIN_CNF[SMLM_BANGLEJS2_MOTOR] == OUTPUT);
	CHECK(chip.pads.PIN_CNF[SMLM_BANGLEJS2_BUTTON] == BUTTON_INPUT);
}

/* With any other watchdog the chip is reset, and no pad is touched before. */
static void
test_other_watchdogs(void)
{
	static const NRF_WDT_Type others[] = {
		{ .RUNSTATUS = 0, .CRV = 5 * 32768, .RREN = 1, .CONFIG = 1 },
		{ .RUNSTATUS = 1, .CRV = 5 * 32768 - 1, .RREN = 1, .CONFIG = 1 },
		{ .RUNSTATUS = 1, .CRV = 5 * 32768 + 1, .RREN = 1, .CONFIG = 1 },
		{ .RUNSTATUS = 1, .CRV = 5 * 32768, .RREN = 0, .CONFIG = 1 },
		{ .RUNSTATUS = 1, .CRV = 5 * 32768, .RREN = 2, .CONFIG = 1 },
		{ .RUNSTATUS = 1, .CRV = 5 * 32768, .RREN = 3, .CONFIG = 1 },
		{ .RUNSTATUS = 1, .CRV = 5 * 32768, .RREN = 1, .CONFIG = 0 },
		{ .RUNSTATUS = 1, .CRV = 5 * 32768, .RREN = 1, .CONFIG = 8 },
	};
	size_t i;

	for (i = 0; i < sizeof(others) / sizeof(others[0]); i++) {
		leave_the_loader();
		chip.watchdog = others[i];
		CHECK(!goes_on() && "another watchdog");
		CHECK(chip.pads.PIN_CNF[SMLM_BANGLEJS2_MOTOR] == PATTERN);
	}
}

/* A loader closes its own pages with the first regions, up to four of them. */
static void
test_regions_of_a_loader(void)
{
	size_t region;

	leave_the_loader();
	take(0, 0, PAGE_BYTES, NO_WRITES);
	take(1, 0xe0000, 0x1e000, NO_WRITES);
	take(2, 0xe0000, 0x1f000, NO_WRITES);
	take(3, 0, 0x30000, NO_WRITES);
	CHECK(goes_on() && "a loader's regions");
	check_flash_is_closed();

	/* With one that the first code needs, it does not go on. */
	for (region = 6; region < SMLM_FAKE_REGIONS; region++) {
		leave_the_loader();
		take(region, 0, PAGE_BYTES, NO_WRITES);
		CHECK(!goes_on() && "a region taken before");
	}
}

/* ---- the feeder ---- */

/* Whether a feed is made with this configuration and level of the button's pad. */
static bool
feeds(uint32_t configuration, bool high, bool masked)
{
	const uint32_t button = 1u << SMLM_BANGLEJS2_BUTTON;
	size_t reload;

	memset(&chip, 0, sizeof(chip));
	chip.masked = masked;
	chip.feeding = true;
	/* Every other pad reads the opposite. */
	chip.pads.IN = high ? button : ~button;
	chip.pads.PIN_CNF[SMLM_BANGLEJS2_BUTTON] = configuration;
	smlm_banglejs2_feed();
	CHECK(chip.masked == masked);
	CHECK(chip.pads.PIN_CNF[SMLM_BANGLEJS2_BUTTON] == configuration);
	for (reload = 1; reload < SMLM_FAKE_RELOADS; reload++)
		CHECK(chip.watchdog.RR[reload] == 0);
	CHECK(chip.watchdog.RR[0] == 0 ||
	    chip.watchdog.RR[0] == WDT_RR_RR_Reload);
	return (chip.watchdog.RR[0] != 0);
}

static void
test_feed(void)
{
	uint32_t configuration;

	for (configuration = 0; configuration < CONFIGURATIONS; configuration++) {
		CHECK(feeds(configuration, true, false) ==
		    ((configuration & ASKED) == BUTTON_INPUT));
		CHECK(!feeds(configuration, false, false));
	}
	CHECK(feeds(BUTTON_INPUT, true, true));
}

/* Nothing of the clock is used behind its start. */
NRF_CLOCK_Type *
smlm_fake_clock(void)
{
	CHECK(chip.clock.TASKS_LFCLKSTART == 0);
	return (&chip.clock);
}

/* A start with what a loader left of the clock's state, over a pattern as the source. */
static void
start_slow_clock(uint32_t state)
{
	memset(&chip, 0, sizeof(chip));
	chip.clock.LFCLKSTAT = state;
	chip.clock.LFCLKSRC = PATTERN;
	chip.clock.EVENTS_LFCLKSTARTED = 1;
	nrfx_clock_lfclk_start();
	CHECK(chip.clock.TASKS_LFCLKSTART == 1);
	CHECK(chip.clock.EVENTS_LFCLKSTARTED == 0);
	CHECK(chip.clock.INTENSET == CLOCK_INTENSET_LFCLKSTARTED_Msk);
	CHECK(chip.clock.LFCLKSTAT == state);
	CHECK(chip.clock.LFCLKSRC == PATTERN);
}

/*
 * The clock runs from the chip's oscillator or from the crystal, or the watchdog alone
 * keeps it running, whose state may then read as at rest.
 */
static void
test_slow_clock(void)
{
	start_slow_clock(CLOCK_LFCLKSTAT_STATE_Msk);
	start_slow_clock(CLOCK_LFCLKSTAT_STATE_Msk | CLOCK_LFCLKSTAT_SRC_Xtal);
	start_slow_clock(0);
}

int
main(void)
{
	test_start();
	test_other_watchdogs();
	test_regions_of_a_loader();
	test_feed();
	test_slow_clock();
	return (0);
}
