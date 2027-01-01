/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The analog inputs and the chip's temperature on the board, with nothing wired to it: a
 * pad gives its own converter the two rails, by its output and by its pulls.  What a
 * voltage of a source of its own reads takes a wire.
 */

#include <stddef.h>
#include <stdint.h>

#include "hardware/structs/adc.h"
#include "hardware/structs/clocks.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/sio.h"
#include "pico/platform.h"

#include "analog.h"
#include "board.h"
#include "cycle_count.h"
#include "port_test.h"
#include "rp2.h"
#include "temperature.h"

#define	CASE	"board_analog"

/*
 * The first input with nothing wired, and how far below the upper rail one reading may
 * lie of a pad that drives itself there.  A Pico's supply ripples at a small load, on a
 * Pico W to 74 of 4,095 counts below its mean, so one reading there has 80; and its first
 * input is left to a knob.  Any other board has 40, a Pico 2 too: no reading of a driven
 * pad was low there, and under a pull-up its supply ripples to 22 below the mean.
 */
#ifdef SMLM_RP2_ANALOG_ON_A_PICO
enum { FIRST = 1, BELOW = 1280, BELOW_MICROVOLTS = 66000 };
#else
enum { FIRST = 0, BELOW = 640, BELOW_MICROVOLTS = 33000 };
#endif

/* How far above the lower rail it may lie on every board: 40 counts, 1% of the scale. */
enum { ABOVE = 640, ABOVE_MICROVOLTS = 33000 };

/* The supply, which every board's table states as its inputs' full scale. */
enum { SUPPLY = 3300000 };

/*
 * In thousandths of a degree, what a chip at work has, and more: the upper rail would be
 * 1,480 degrees below zero and ground 437 above.
 */
enum { COLDEST = -40000, WARMEST = 125000 };

/*
 * How far the pad's rail may move the mean of the sensor's readings behind it, in
 * thousandths of a degree: six counts.  Without its bias it moves it by ten degrees.
 */
enum { PAD_MOVES_MOST = 3000 };

/*
 * How far the mean of first readings, each right behind a claim, may lie from that of later
 * ones.  A converter that is read as it comes on is five degrees off.
 */
enum { COLD_MOST = 2000, CLAIMS = 16, OFF_US = 5000 };

/* What a pull of some 60 kilohms leaves of a rail, against the pad's leakage. */
enum { PULLED_LOW_MOST = 200000, PULLED_HIGH_LEAST = 2500000 };

/*
 * The most cycles of a call, the conversion's among them, 271 at 125 MHz and 325 at 150;
 * and of one at a slow converter, whose registers take longer to reach and whose
 * conversion takes 24 us, 3,000 cycles and more.
 */
enum { CALL_CYCLES = 700, SLOW_CALL_CYCLES = 1500 };
enum { SLOW_CONVERSION = SMLM_CHIP_CLOCK_HZ / 1000000 * 24 };

static bool
fail(const char *what, uint32_t value)
{
	return (smlm_port_test_fail(CASE, what, value));
}

static const smlm_device_t *
input_of(uint32_t input)
{
	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		const smlm_device_t *const device = &smlm_board.devices[i];

		if (device->kind ==
		    &smlm_kinds_table[SMLM_KINDS_KIND_Analog_input] &&
		    smlm_number_of(device->state) == input)
			return (device);
	}
	return (NULL);
}

/* Out of line, so that one function makes the call through the table. */
[[gnu::noinline]] static uint32_t
convert(uint32_t input, uint32_t operation)
{
	return ((uint32_t)smlm_analog_calls[operation](
	    SMLM_NUMBER_STATE(input), 0, 0, 0));
}

static uint32_t
read(uint32_t input)
{
	return (convert(input, SMLM_KINDS_OPERATION_Analog_input_read));
}

static uint32_t
microvolts(uint32_t input)
{
	return (convert(input, SMLM_KINDS_OPERATION_Analog_input_microvolts));
}

static void
wait_us(uint32_t us)
{
	const uint64_t from = smlm_rp2_now_us();

	while (smlm_rp2_now_us() < from + us)
		continue;
}

/* The name settle is a driver's, and the stack's bound tells functions by their names. */
static void
let_settle(void)
{
	wait_us(200);
}

/* The pad drives itself, its input buffer staying off. */
static void
drive(uint32_t input, bool high)
{
	const uint32_t pad = SMLM_CHIP_FIRST_ANALOG + input;

	if (high)
		sio_hw->gpio_set = 1u << pad;
	else
		sio_hw->gpio_clr = 1u << pad;
	sio_hw->gpio_oe_set = 1u << pad;
	pads_bank0_hw->io[pad] = PADS_BANK0_GPIO0_DRIVE_VALUE_4MA <<
	    PADS_BANK0_GPIO0_DRIVE_LSB;
	io_bank0_hw->io[pad].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0 <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
}

static bool
near_rail(uint32_t input, bool high)
{
	const uint32_t part = read(input), volts = microvolts(input);

	if (high ? part < UINT16_MAX - BELOW || part > UINT16_MAX :
	    part > ABOVE)
		return (fail("a rail read as", part));
	if (high ? volts < SUPPLY - BELOW_MICROVOLTS || volts > SUPPLY :
	    volts > ABOVE_MICROVOLTS)
		return (fail("a rail in microvolts", volts));
	return (true);
}

/* Each input alone at one rail, with the others at the other. */
static bool
rails(uint32_t inputs)
{
	for (uint32_t alone = FIRST; alone < inputs; alone++)
		for (uint32_t high = 0; high < 2; high++) {
			for (uint32_t i = FIRST; i < inputs; i++)
				drive(i, (i == alone) == (high != 0));
			let_settle();
			for (uint32_t i = FIRST; i < inputs; i++)
				if (!near_rail(i, (i == alone) == (high != 0)))
					return (fail("of the input", i));
		}
	smlm_port_test_value(CASE, "low rail, part",
	    (drive(FIRST, false), let_settle(), read(FIRST)));
	smlm_port_test_value(CASE, "low rail, microvolts", microvolts(FIRST));
	smlm_port_test_value(CASE, "high rail, part",
	    (drive(FIRST, true), let_settle(), read(FIRST)));
	smlm_port_test_value(CASE, "high rail, microvolts", microvolts(FIRST));
	return (true);
}

/* The input under one pull of its pad, all else of which stays as the claim left it. */
static uint32_t
pulled(uint32_t input, uint32_t pull)
{
	hw_write_masked(&pads_bank0_hw->io[SMLM_CHIP_FIRST_ANALOG + input], pull,
	    PADS_BANK0_GPIO0_PUE_BITS | PADS_BANK0_GPIO0_PDE_BITS);
	let_settle();
	return (microvolts(input));
}

/*
 * A claim takes the pad from what drove it; its pulls move it, weakly, up and then down.
 * A pad that the claim left otherwise is refused behind its readings, since an input that
 * is left on shows in them where the chip's pad leaks then: it does not come down.
 */
static bool
pulls(uint32_t inputs)
{
	for (uint32_t i = FIRST; i < inputs; i++) {
		const uint32_t pad = SMLM_CHIP_FIRST_ANALOG + i;
		uint32_t claimed, up, down;

		smlm_analog_configure(SMLM_NUMBER_STATE(i), NULL, NULL, NULL,
		    NULL, SMLM_KINDS_END_Analog_input_release);
		if ((io_bank0_hw->io[pad].status &
		    IO_BANK0_GPIO0_STATUS_OETOPAD_BITS) != 0)
			return (fail("a claimed pad is driven", i));
		claimed = pads_bank0_hw->io[pad];
		up = pulled(i, PADS_BANK0_GPIO0_PUE_BITS);
		down = pulled(i, PADS_BANK0_GPIO0_PDE_BITS);
		pads_bank0_hw->io[pad] = claimed;
		smlm_port_test_value(CASE, "pulled up, microvolts", up);
		smlm_port_test_value(CASE, "pulled down, microvolts", down);
		if (down > PULLED_LOW_MOST || up < PULLED_HIGH_LEAST)
			return (fail("the pulls of the input", i));
		if (claimed != PADS_BANK0_GPIO0_OD_BITS)
			return (fail("a claimed pad is pulled, or its input on", i));
	}
	return (true);
}

/* Out of line, as convert is. */
[[gnu::noinline]] static int32_t
read_sensor(void)
{
	return ((int32_t)smlm_temperature_calls
	    [SMLM_KINDS_OPERATION_Temperature_sensor_read](NULL, 0, 0, 0));
}

static void
claim_sensor(void)
{
	smlm_temperature_configure(NULL, NULL, NULL, NULL, NULL,
	    SMLM_KINDS_END_Temperature_sensor_release);
}

static void
claim_pad(void)
{
	smlm_analog_configure(SMLM_NUMBER_STATE(FIRST), NULL, NULL, NULL, NULL,
	    SMLM_KINDS_END_Analog_input_release);
}

/*
 * The mean of a hundred readings of the sensor, each behind one of the pad at a rail, over
 * the ripple of the board's supply, which moves a reading of a Pico's by three degrees.
 */
static bool
in_turn(bool high, int32_t *mean)
{
	int32_t least = INT32_MAX, most = INT32_MIN, sum = 0;

	drive(FIRST, high);
	let_settle();
	for (uint32_t i = 0; i < 100; i++) {
		int32_t degrees;

		wait_us(100);
		if (!near_rail(FIRST, high))
			return (false);
		degrees = read_sensor();
		if (degrees < COLDEST || degrees > WARMEST)
			return (fail("the chip's temperature, thousandths",
			    (uint32_t)degrees));
		least = degrees < least ? degrees : least;
		most = degrees > most ? degrees : most;
		sum += degrees;
	}
	*mean = sum / 100;
	smlm_port_test_value(CASE, high ? "temperature behind a high pad, least" :
	    "temperature behind a low pad, least", (uint32_t)least);
	smlm_port_test_value(CASE, "the same, mean", (uint32_t)*mean);
	smlm_port_test_value(CASE, "the same, most", (uint32_t)most);
	return (true);
}

/*
 * The chip's temperature and a pad read in turn, whichever was claimed first on a
 * converter that was off, each reading its own: no rail is a temperature that a chip
 * has, and the sensor's readings are the same behind either rail, which they are not
 * without its bias.  The first readings behind the claim are no others either.  How warm
 * the chip is, is written down and passes nothing.
 */
static bool
turns(void)
{
	for (uint32_t sensor_first = 0; sensor_first < 2; sensor_first++) {
		int32_t first = 0, high, low;

		for (uint32_t i = 0; i < CLAIMS; i++) {
			smlm_rp2_analog_off();
			wait_us(OFF_US);
			if (sensor_first != 0)
				claim_sensor();
			claim_pad();
			if (sensor_first == 0)
				claim_sensor();
			first += read_sensor() / CLAIMS;
		}
		smlm_port_test_value(CASE, "first readings behind a claim, mean",
		    (uint32_t)first);
		if (!in_turn(true, &high) || !in_turn(false, &low))
			return (false);
		if (high - low > PAD_MOVES_MOST || low - high > PAD_MOVES_MOST)
			return (fail("the temperature follows the pad read before it",
			    (uint32_t)(high - low)));
		if (first - high > COLD_MOST || high - first > COLD_MOST)
			return (fail("the first readings are off by",
			    (uint32_t)(first - high)));
	}
	return (true);
}

static uint32_t
cycles_of(uint32_t input, uint32_t *answer)
{
	const uint32_t from = smlm_rp2_cycles();

	*answer = read(input);
	return (smlm_rp2_cycles_between(from, smlm_rp2_cycles()));
}

/*
 * The converter's clock, its own of 48 MHz or, slow, a third of the crystal's 12,
 * twelve times slower.  With the clock off altogether an access of the
 * converter's registers does not return, so none is made meanwhile.
 */
static void
converter_clock(bool slow)
{
	clock_hw_t *const clock = &clocks_hw->clk[clk_adc];

	hw_clear_bits(&clock->ctrl, CLOCKS_CLK_ADC_CTRL_ENABLE_BITS);
	let_settle();
	clock->div = (slow ? 3u : 1u) << CLOCKS_CLK_ADC_DIV_INT_LSB;
	clock->ctrl = (slow ? CLOCKS_CLK_ADC_CTRL_AUXSRC_VALUE_XOSC_CLKSRC :
	    CLOCKS_CLK_ADC_CTRL_AUXSRC_VALUE_CLKSRC_PLL_USB) <<
	    CLOCKS_CLK_ADC_CTRL_AUXSRC_LSB;
	hw_set_bits(&clock->ctrl, CLOCKS_CLK_ADC_CTRL_ENABLE_BITS);
	let_settle();
}

/* A call takes its time and no more, whatever the converter does. */
static bool
times(void)
{
	uint32_t least = UINT32_MAX, most = 0, answer, cycles;

	smlm_rp2_cycles_begin();
	drive(FIRST, true);
	let_settle();
	for (uint32_t i = 0; i < 1000; i++) {
		cycles = cycles_of(FIRST, &answer);
		if (answer < UINT16_MAX - BELOW)
			return (fail("one of many reads", answer));
		if (cycles > most)
			most = cycles;
		if (cycles < least)
			least = cycles;
	}
	smlm_port_test_value(CASE, "least cycles of a read", least);
	smlm_port_test_value(CASE, "most cycles of a read", most);
	if (most > CALL_CYCLES)
		return (fail("cycles of a read", most));

	/* A conversion of 24 us: the call that starts it does not wait for it. */
	converter_clock(true);
	most = 0;
	for (uint32_t i = 0; i < 20; i++) {
		/* The conversion before is done, and the console's work too. */
		let_settle();
		cycles = cycles_of(FIRST, &answer);
		if (cycles > most)
			most = cycles;
		if (cycles > SLOW_CALL_CYCLES)
			return (fail("an overdue read takes, cycles", cycles));
		if (answer != 0)
			return (fail("an overdue read answers", answer));
	}
	let_settle();
	if (read_sensor() != SMLM_TEMPERATURE_NONE)
		return (fail("an overdue temperature", 0));
	smlm_port_test_value(CASE, "most cycles of an overdue read", most);
	let_settle();
	/* What the high input's conversion gives is no answer of the low one's. */
	drive(FIRST + 1, false);
	for (uint32_t i = 0; i < 100; i++) {
		let_settle();
		(void)read(FIRST);
		/* The low input's calls fall anywhere in the conversion. */
		busy_wait_at_least_cycles(i * SLOW_CONVERSION / 100);
		for (uint32_t j = 0; j < 4; j++) {
			answer = read(FIRST + 1);
			if (answer > ABOVE)
				return (fail("another input's answer", answer));
		}
	}
	converter_clock(false);
	answer = read(FIRST);
	if (answer < UINT16_MAX - BELOW)
		return (fail("after an overdue read", answer));
	adc_hw->cs = 0;
	let_settle();
	cycles = cycles_of(FIRST, &answer);
	smlm_port_test_value(CASE, "switched off, cycles", cycles);
	return ((cycles <= CALL_CYCLES && answer == 0) ||
	    fail("switched off, answer", answer));
}

/* No device interrupts here. */
void
smlm_port_test_device_irq(void)
{
}

bool
smlm_port_test_run(void)
{
	uint32_t inputs = 0;

	while (input_of(inputs) != NULL) {
		smlm_analog_configure(SMLM_NUMBER_STATE(inputs), NULL, NULL,
		    NULL, NULL, SMLM_KINDS_END_Analog_input_release);
		inputs++;
	}
	smlm_port_test_value(CASE, "inputs", inputs);
	let_settle();
	return (smlm_port_test_report(CASE, inputs > FIRST + 1 && rails(inputs) &&
	    pulls(inputs) && turns() && times()));
}
