/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A stranger's advertisements without a pause, of six sorts: whole ones of the older
 * form, short and long; one that is damaged; one of the longer form whose longer packet
 * never comes; one whose longer packet names another that never comes; and a whole one of
 * the longer form.  A digit on the console begins a sort, and one letter begins all of
 * them, a minute each.
 *
 * All of them are announced on one advertising channel, so a listener has them for as
 * long as it is on that one, and nothing while it is on the other two.  The bits are those of
 * Bluetooth's link layer: Core Specification, Vol 6, Part B, 2.1, 2.3 and 3.
 */

#include <hal/nrf_radio.h>
#include <zephyr/device.h>
#include <zephyr/drivers/clock_control/nrf_clock_control.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>

enum {
	CHANNEL = 37,
	CHANNEL_MHZ = 2,		/* above 2,400 */
	LONGER_CHANNEL = 20,
	LONGER_MHZ = 46,
	ADVERTISING_CRC = 0x555555,
	POINTER_UNIT_US = 30,
	LONGER_UNITS = 20,		/* from an announcement's start to the longer packet's, */
	NEXT_UNITS = 50,		/* and from that one's, which takes 1 ms, to the next's */
	TYPE_NOBODY_CONNECTS = 2,
	TYPE_LONGER = 7,
	ADDRESS_IS_RANDOM = 0x40,
	HAS_ADDRESS = 0x01,		/* of the header of the longer form */
	HAS_NUMBER = 0x08,
	HAS_POINTER = 0x10,
	PAUSE_US = 120,			/* where one is asked for */
};

typedef enum sort {
	SILENCE,
	SHORTEST,
	LONG,
	DAMAGED,
	NAMES_NOTHING,
	CUT,
	LONGER,
	SORTS
} sort_t;

static const char *const names[SORTS] = { "silence", "whole, the shortest",
	"whole, 31 bytes of data", "damaged", "its longer packet never comes",
	"cut: the packet behind the longer one never comes", "whole, of the longer form" };

static const struct device *const console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));

/* As the radio sends it: a header of two bytes, the second of which is the length. */
typedef struct packet {
	uint8_t	bytes[2 + 255];
} packet_t;

static void
put(packet_t *p, uint8_t byte)
{
	p->bytes[2 + p->bytes[1]++] = byte;
}

/* Another address each time, of the sort that a device draws. */
static void
put_address(packet_t *p, uint32_t number)
{
	for (uint32_t i = 0; i < 4; i++)
		put(p, (uint8_t)(number >> (8 * i)));
	put(p, 0x5A);
	put(p, 0xC3);
}

/* One field of data, which a firm that is none has. */
static void
put_data(packet_t *p, uint32_t bytes)
{
	put(p, (uint8_t)(bytes - 1));
	put(p, 0xFF);
	put(p, 0xFF);
	put(p, 0xFF);
	for (uint32_t i = 4; i < bytes; i++)
		put(p, (uint8_t)i);
}

static void
put_pointer(packet_t *p, uint8_t units)
{
	put(p, LONGER_CHANNEL);
	put(p, units);
	put(p, 0);			/* and 1 Mbit a second */
}

static void
make_older(packet_t *p, uint32_t number, uint32_t data)
{
	p->bytes[0] = TYPE_NOBODY_CONNECTS | ADDRESS_IS_RANDOM;
	p->bytes[1] = 0;
	put_address(p, number);
	if (data > 0)
		put_data(p, data);
}

/* What announces a longer packet: its set's number and where it will be. */
static void
make_announcement(packet_t *p, uint32_t number)
{
	p->bytes[0] = TYPE_LONGER;
	p->bytes[1] = 0;
	put(p, 1 + 2 + 3);
	put(p, HAS_NUMBER | HAS_POINTER);
	put(p, (uint8_t)number);
	put(p, (uint8_t)(number >> 8 & 0x0F));
	put_pointer(p, LONGER_UNITS);
}

static void
make_longer(packet_t *p, uint32_t number, bool names_another)
{
	p->bytes[0] = TYPE_LONGER | ADDRESS_IS_RANDOM;
	p->bytes[1] = 0;
	put(p, (uint8_t)(1 + 6 + 2 + (names_another ? 3 : 0)));
	put(p, (uint8_t)(HAS_ADDRESS | HAS_NUMBER | (names_another ? HAS_POINTER : 0)));
	put_address(p, number);
	put(p, (uint8_t)number);
	put(p, (uint8_t)(number >> 8 & 0x0F));
	if (names_another)
		put_pointer(p, NEXT_UNITS);
	put_data(p, 100);
}

/* ---- the radio ---- */

static uint32_t ramp;	/* cycles from the order to send to the packet's start */

static void
radio_ready(void)
{
	NRF_RADIO->MODECNF0 = RADIO_MODECNF0_RU_Fast << RADIO_MODECNF0_RU_Pos |
	    RADIO_MODECNF0_DTX_Center << RADIO_MODECNF0_DTX_Pos;
	nrf_radio_mode_set(NRF_RADIO, NRF_RADIO_MODE_BLE_1MBIT);
	nrf_radio_txpower_set(NRF_RADIO, NRF_RADIO_TXPOWER_0DBM);
	NRF_RADIO->PCNF0 = 8 << RADIO_PCNF0_LFLEN_Pos | 1 << RADIO_PCNF0_S0LEN_Pos;
	NRF_RADIO->PCNF1 = 255 << RADIO_PCNF1_MAXLEN_Pos | 3 << RADIO_PCNF1_BALEN_Pos |
	    1 << RADIO_PCNF1_WHITEEN_Pos;
	NRF_RADIO->BASE0 = 0x89BED600;
	NRF_RADIO->PREFIX0 = 0x8E;
	NRF_RADIO->TXADDRESS = 0;
	NRF_RADIO->CRCCNF = 3 << RADIO_CRCCNF_LEN_Pos | 1 << RADIO_CRCCNF_SKIPADDR_Pos;
	NRF_RADIO->CRCPOLY = 0x00065B;
	nrf_radio_shorts_set(NRF_RADIO, NRF_RADIO_SHORT_READY_START_MASK |
	    NRF_RADIO_SHORT_END_DISABLE_MASK);
	CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

/* Sends a packet and answers the cycle in which it began. */
static uint32_t
send(const packet_t *p, uint32_t channel, uint32_t mhz, uint32_t crc)
{
	uint32_t ordered, began;

	NRF_RADIO->PACKETPTR = (uint32_t)p;
	NRF_RADIO->FREQUENCY = mhz;
	NRF_RADIO->DATAWHITEIV = channel;
	NRF_RADIO->CRCINIT = crc;
	nrf_radio_event_clear(NRF_RADIO, NRF_RADIO_EVENT_READY);
	nrf_radio_event_clear(NRF_RADIO, NRF_RADIO_EVENT_DISABLED);
	ordered = DWT->CYCCNT;
	nrf_radio_task_trigger(NRF_RADIO, NRF_RADIO_TASK_TXEN);
	while (!nrf_radio_event_check(NRF_RADIO, NRF_RADIO_EVENT_READY))
		;
	began = DWT->CYCCNT;
	ramp = began - ordered;
	while (!nrf_radio_event_check(NRF_RADIO, NRF_RADIO_EVENT_DISABLED))
		;
	return (began);
}

/* The next of a sort.  No handler comes between the two packets of a pair. */
static void
send_next(sort_t sort, uint32_t number)
{
	static packet_t first, second;
	const uint32_t named = LONGER_UNITS * POINTER_UNIT_US * (SystemCoreClock / 1000000);
	unsigned int key;
	uint32_t began;

	if (sort == SHORTEST || sort == DAMAGED)
		make_older(&first, number, 0);
	else if (sort == LONG)
		make_older(&first, number, 31);
	else
		make_announcement(&first, number);
	if (sort == CUT || sort == LONGER)
		make_longer(&second, number, sort == CUT);
	key = irq_lock();
	began = send(&first, CHANNEL, CHANNEL_MHZ, sort == DAMAGED ?
	    ADVERTISING_CRC ^ 1 : ADVERTISING_CRC);
	if (sort == CUT || sort == LONGER) {
		while (DWT->CYCCNT - began < named - ramp)
			;
		(void)send(&second, LONGER_CHANNEL, LONGER_MHZ, ADVERTISING_CRC);
	}
	irq_unlock(key);
}

/* ---- the console ---- */

static void
say(const char *text)
{
	while (*text != '\0')
		uart_poll_out(console, (unsigned char)*text++);
}

static void
say_number(uint32_t number)
{
	if (number >= 10)
		say_number(number / 10);
	uart_poll_out(console, (unsigned char)('0' + number % 10));
}

static sort_t now = SILENCE;
static bool all, pauses;
static uint32_t seconds;	/* of this sort */

static void
begin(sort_t sort)
{
	now = sort;
	seconds = 0;
	say("FLOOD: ");
	say(names[sort]);
	say(pauses ? ", with a pause\r\n" : "\r\n");
}

static void
obey(unsigned char typed)
{
	if (typed >= '0' && typed < '0' + SORTS) {
		all = false;
		begin((sort_t)(typed - '0'));
	} else if (typed == 'm') {
		all = true;
		begin(SILENCE);
	} else if (typed == 'g') {
		pauses = !pauses;
		begin(now);
	} else {
		for (uint32_t i = 0; i < SORTS; i++) {
			say_number(i);
			say(" ");
			say(names[i]);
			say("\r\n");
		}
		say("m each of them for a minute  g a pause behind each packet, or none\r\n");
	}
}

static void
end_second(uint32_t sent)
{
	say("flood=");
	say_number(now);
	say(" s=");
	say_number(++seconds);
	say(" sent=");
	say_number(sent);
	say("\r\n");
	if (!all || seconds < 60)
		return;
	if (now + 1 < SORTS) {
		begin((sort_t)(now + 1));
	} else {
		all = false;
		begin(SILENCE);
	}
}

int
main(void)
{
	static struct onoff_client request;
	int result;
	uint32_t number = 0, sent = 0;
	int64_t ends = k_uptime_get() + 1000;

	/* The radio needs the crystal, which is asked for here for good. */
	sys_notify_init_spinwait(&request.notify);
	(void)nrf_clock_control_request(DEVICE_DT_GET_ONE(nordic_nrf_clock_hfclk), NULL,
	    &request);
	while (sys_notify_fetch_result(&request.notify, &result) != 0)
		k_msleep(1);
	radio_ready();
	for (;;) {
		unsigned char typed;

		if (uart_poll_in(console, &typed) == 0)
			obey(typed);
		if (k_uptime_get() >= ends) {
			end_second(sent);
			sent = 0;
			ends += 1000;
		}
		if (now == SILENCE) {
			k_msleep(1);
			continue;
		}
		send_next(now, number++);
		sent++;
		if (pauses)
			k_busy_wait(PAUSE_US);
	}
}
