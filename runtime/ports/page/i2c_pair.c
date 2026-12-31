/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The program's I2C bus: i2c_pair.h.  It has what the rows of the board's own table name
 * (ports/rp2/i2c_pads.h), over the driver of the kind (ports/bus/i2c.h).
 *
 * An exchange takes no time.  A controller's interrupt that is pending comes as soon as
 * the bus's lock lets it: so the transfer is made at the unlock behind its start, and the
 * program finds its outcome at its first look.
 *
 * Seeded fault: SMLM_PAGE_SEED_ANY_ADDRESS has a screen answer at every address.
 */

#include <stddef.h>

#include "i2c_pads.h"
#include "i2c_pair.h"
#include "smlm_page.h"
#include "ssd1306.h"

/* The last bit of a screen's address is the level of one of its pins. */
enum { SCREENS = 2 };

static_assert(SMLM_PAGE_SCREEN_COLUMNS == SMLM_SSD1306_COLUMNS &&
    SMLM_PAGE_SCREEN_ROWS == SMLM_SSD1306_ROWS, "a page tells of the whole glass");

smlm_ready_t smlm_rp2_i2c_ready[SMLM_RP2_I2C_PARTS];
const smlm_range_t smlm_rp2_i2c_admits[] =
    SMLM_I2C_ADMITS(SMLM_KINDS_LEAST_I2c_device_address,
    SMLM_KINDS_GREATEST_I2c_device_address);

static struct {
	bool		begun;		/* a transfer, of the first in the bus's queue */
	uint32_t	clock;		/* in hertz, which changes nothing here */
	smlm_ssd1306_t	screens[SCREENS];
	uint8_t		dots[SMLM_SSD1306_ROWS][SMLM_SSD1306_COLUMNS];
} wires;

/* The screen at the address, or null. */
static smlm_ssd1306_t *
screen_at(uint32_t address)
{
	smlm_page_at_address_info_t row;

#ifdef SMLM_PAGE_SEED_ANY_ADDRESS
	address = SMLM_PAGE_AT_ADDRESS_SCREEN;
#endif
	if (!smlm_page_at_address_lookup((uint8_t)address, &row) ||
	    row.part != SMLM_PAGE_PART_SCREEN)
		return (NULL);
	return (&wires.screens[address % SCREENS]);
}

static void
pair_start([[maybe_unused]] smlm_bus_t *bus,
    [[maybe_unused]] const smlm_bus_client_t *client)
{
	wires.begun = true;
}

/* One thread has the page's board, and nothing interrupts it. */
static uint32_t
pair_lock([[maybe_unused]] smlm_bus_t *bus)
{
	return (0);
}

/*
 * The report unlocks the bus once more, where the transfer of a client that waits would
 * be made in its turn: so the calls nest no deeper than the bus has clients.  None waits
 * here, since each has its outcome before the program does anything else.
 */
static void
pair_unlock(smlm_bus_t *bus, [[maybe_unused]] uint32_t before)
{
	const smlm_bus_client_t *const c = bus->first;
	smlm_ssd1306_t *screen;
	uint32_t error = 0;

	if (!wires.begun)
		return;
	wires.begun = false;
	/* The board's controller cannot send an address alone, and reports no error. */
	if (c->count + c->wanted > 0) {
		screen = screen_at(c->part);
		if (screen != NULL)
			smlm_ssd1306_exchange(screen, c->bytes, c->count, c->bytes,
			    c->wanted);
		else
			error = SMLM_I2C_NO_ANSWER;
	}
	smlm_i2c_report(bus, error, smlm_i2c_now());
}

static const smlm_bus_driver_t driver = { .start = pair_start,
	.abort = smlm_bus_no_abort, .alarm = smlm_bus_no_alarm,
	.lock = pair_lock, .unlock = pair_unlock };

static smlm_bus_t pair = SMLM_BUS_UNTIMED(&driver);

/* The one time that a bus without bounds is told. */
uint64_t
smlm_i2c_now(void)
{
	return (0);
}

void
smlm_rp2_i2c_configure([[maybe_unused]] void *state, smlm_ready_t *ready,
    void *storage, const int64_t parameters[],
    [[maybe_unused]] const uint8_t strings[], [[maybe_unused]] uint32_t end)
{
	smlm_i2c_configure(storage, SMLM_RP2_I2C_ROOM, &pair, &wires.clock, ready,
	    parameters);
}

void
smlm_page_i2c_clear(void)
{
	wires.clock = 0;
	for (uint32_t i = 0; i < SCREENS; i++)
		smlm_ssd1306_power_on(&wires.screens[i]);
}

const uint8_t *
smlm_page_i2c_dots(uint32_t address)
{
	const smlm_ssd1306_t *const screen = screen_at(address);

	if (screen == NULL)
		return (NULL);
	for (uint32_t row = 0; row < SMLM_SSD1306_ROWS; row += 8)
		for (uint32_t x = 0; x < SMLM_SSD1306_COLUMNS; x++) {
			const uint8_t seen = smlm_ssd1306_glass(screen, row / 8, x);

			for (uint32_t bit = 0; bit < 8; bit++)
				wires.dots[row + bit][x] = seen >> bit & 1;
		}
	return (&wires.dots[0][0]);
}
