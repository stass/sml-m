/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The desk of the tests of a load over a serial port (serial_desk.h). */

#define	_XOPEN_SOURCE	700

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "checked_line.h"
#include "file_sink.h"
#include "serial_desk.h"
#include "sha256.h"
#include "slot_header.h"
#include "smlmicro.h"
#include "watch_loader.h"

enum {
	/* Ten bits of a byte at the console's rate, in nanoseconds. */
	BYTE_NS = 1000000000 / (SMLM_SLOT_NRF54L15_CONSOLE_BAUD / 10),
	/* A start, from the reset to the first line. */
	START_US = 50000,
	/* A port that goes with its board, until the computer has it again. */
	AWAY_US = 1500000,
	WATCHDOG_US = 8000000,
	INTERVAL_US = SMLM_SLOT_REPORT_INTERVAL_MS * 1000,
	/* From each state of the radio to its next. */
	RADIO_US = 700000,
	NUMBER = 0x5A17C0DE,
	/* The number that the watch drew, and what its helper takes. */
	WATCH_NUMBER = 0x0BADCAFE,
	LINK_US = 2500000,
	SCAN_US = 60000000,
	LINK_ENDS_US = 20000000,
};

desk_t	desk;

/* What a board says that stands where the desk's own was. */
#define	OTHER_IDENTITY	"smlmicro 00000002 0.1.0 Other board\n"

static const serial_bridge_t	bridge = { .port = 1,
	.baud = SMLM_SLOT_NRF54L15_CONSOLE_BAUD, .capacity = BOARD_CAPACITY };
static const serial_bridge_t	own_port = { .port = 0, .leaves = true,
	.baud = SMLM_SLOT_NRF54L15_CONSOLE_BAUD, .capacity = BOARD_CAPACITY };

uint32_t
desk_random(void)
{
	desk.random ^= desk.random << 13;
	desk.random ^= desk.random >> 17;
	desk.random ^= desk.random << 5;
	return (desk.random);
}

/* ---- the wires ------------------------------------------------------------- */

static void	reset_board(smlm_reset_record_t record);

/* The watch's link ends, with what was under way and with the transfer. */
static void
part(void)
{
	if (!desk.unplugged)
		desk.given_up_at = desk.now + LINK_ENDS_US;
	desk.unplugged = true;
	desk.link_at = 0;
	desk.to_board.count = desk.to_host.count = 0;
	if (desk.mode == DESK_LOAD)
		smlm_watch_loader_link_ended(&desk.loader);
}

static void
happen(void)
{
	desk.happened = true;
	desk.happened_at = desk.now;
	switch (desk.event) {
	case DESK_NOTHING:
		break;
	case DESK_RESET:
		reset_board((smlm_reset_record_t){ .pin = true });
		break;
	case DESK_POWER:
		reset_board((smlm_reset_record_t){ .power = true });
		break;
	case DESK_UNPLUG:
		if (desk.watch) {
			part();
			desk.link_at = desk.now + LINK_US;
			break;
		}
		desk.unplugged = true;
		if (desk.leaves)
			desk.back_at = 0;
		break;
	case DESK_HANG:
		desk.mode = DESK_HUNG;
		desk.due = desk.now + WATCHDOG_US;
		break;
	}
}

static void
carry(desk_wire_t *wire, uint8_t byte)
{
	const size_t number = wire->carried++;
	size_t at;

	wire->busy_until = (wire->busy_until > desk.now * 1000 ?
	    wire->busy_until : desk.now * 1000) + BYTE_NS;
	if (number >= wire->lose_at && number - wire->lose_at < wire->lose_count)
		return;
	if (desk.loss != 0 && desk_random() % 1000000 < desk.loss) {
		if (desk_random() % 2 == 0)
			return;
		byte ^= (uint8_t)(1u << desk_random() % 8);
	}
	if (wire->count == DESK_WIRE)
		return;
	at = (wire->first + wire->count++) % DESK_WIRE;
	wire->bytes[at] = byte;
	wire->at[at] = wire->busy_until / 1000;
}

static bool
arrived(const desk_wire_t *wire)
{
	return (wire->count > 0 && wire->at[wire->first] <= desk.now);
}

/* The next byte that has arrived; the event takes its turn with it. */
static uint8_t
take_byte(desk_wire_t *wire)
{
	const uint8_t byte = wire->bytes[wire->first];

	wire->first = (wire->first + 1) % DESK_WIRE;
	wire->count--;
	if (desk.event != DESK_NOTHING && !desk.happened &&
	    desk.event_at-- == 0)
		happen();
	return (byte);
}

static void
say(const char *text)
{
	for (; *text != '\0'; text++)
		carry(&desk.to_host, (uint8_t)*text);
}

/* ---- the board --------------------------------------------------------------- */

static void
reset_board(smlm_reset_record_t record)
{
	desk.board.resets = 0;
	desk.record = record;
	desk.mode = DESK_OFF;
	desk.due = desk.now + START_US;
	if (desk.watch)
		part();
	if (!desk.leaves)
		return;
	/* What was under way is lost with the port. */
	desk.unplugged = true;
	desk.back_at = desk.now + AWAY_US;
	desk.to_board.count = desk.to_host.count = 0;
}

/* What the loader or the reader of a request has asked for and said. */
static void
settle(void)
{
	for (size_t i = 0; i < desk.board.out_count; i++)
		carry(&desk.to_host, desk.board.out[i]);
	desk.board.out_count = 0;
	if (desk.board.resets != 0)
		reset_board((smlm_reset_record_t){ .software = true });
}

static void
pass(const uint8_t *bytes, size_t count)
{
	uint64_t next;

	desk.board.now = (uint64_t)desk.now / 1000;
	desk.board.in = bytes;
	desk.board.in_count = count;
	do
		next = desk.watch ? smlm_watch_loader_pass(&desk.loader) :
		    smlm_loader_pass(&desk.loader);
	while (next == desk.board.now && desk.board.resets == 0);
	desk.due = next == SMLM_NEVER ? INT64_MAX : (int64_t)next * 1000;
	settle();
}

/* The program that the slot's header states, if it is whole. */
static bool
whole_program(smlm_slot_program_t *out)
{
	uint8_t digest[SMLM_SHA256_BYTES];

	if (smlm_slot_read_header(desk.board.slot, BOARD_UNIT, BOARD_CAPACITY,
	    out) != SMLM_SLOT_SLOT_STATE_PRESENT)
		return (false);
	smlm_sha256(desk.board.slot + BOARD_UNIT, out->length, digest);
	return (memcmp(digest, out->digest, sizeof(digest)) == 0);
}

static void
start_board(void)
{
	/* The watch goes by the mark alone, which a loss of power clears. */
	const smlm_reset_record_t record = !desk.watch || desk.record.power ?
	    desk.record : (smlm_reset_record_t){ .software = true };
	smlm_start_choice_t choice = smlm_restart_choose(
	    &desk.board.port.restart, record);
	smlm_slot_program_t program;

	if (desk.watch)
		desk.board.port.identity = desk.identity;
	if (desk.watch && desk.pressed) {
		choice = (smlm_start_choice_t){ .mode = SMLM_SLOT_START_MODE_LOAD,
		    .number = WATCH_NUMBER + (uint32_t)desk.loads };
		desk.pressed = false;
	}
	if (desk.watch && (desk.forged ||
	    choice.number != SMLM_SLOT_NO_NUMBER))
		desk.link_at = desk.now + LINK_US;
	desk.number = choice.number;
	if (choice.mode == SMLM_SLOT_START_MODE_LOAD) {
		desk.mode = DESK_LOAD;
		desk.loads++;
		desk.board.now = (uint64_t)desk.now / 1000;
		if (!(desk.watch ? smlm_watch_loader_begin : smlm_loader_begin)(
		    &desk.loader, &desk.board.port, choice))
			abort();
		pass(NULL, 0);
	} else if (desk.fails && whole_program(&program)) {
		desk.mode = DESK_HUNG;
		desk.due = desk.now + WATCHDOG_US;
	} else {
		desk.mode = DESK_NORMAL;
		desk.started_at = desk.now;
		smlm_request_reader_begin(&desk.reader,
		    &desk.board.port.restart, choice.number);
		desk.due = desk.report_at = desk.now;
		desk.speech.said = desk.speech.told = 0;
		desk.speech.kept_count = 0;
	}
}

static const char *
identity(void)
{
	return (desk.identity != NULL ? desk.identity : BOARD_IDENTITY);
}

/* The radio's lines now, and in *next when they change, or never. */
static const char *
radio_lines(int64_t *next)
{
	const char *const *lines = desk.radio;

	*next = INT64_MAX;
	if (lines == NULL)
		return ("");
	for (int64_t at = desk.started_at + RADIO_US; lines[1] != NULL;
	    at += RADIO_US, lines++) {
		if (desk.now < at) {
			*next = at;
			break;
		}
	}
	return (*lines);
}

/* The program says what it does by now. */
static void
speak(void)
{
	desk_speech_t *const s = &desk.speech;

	while (s->said < s->count && desk.started_at + (int64_t)s->said *
	    s->every_us <= desk.now) {
		if (s->kept_count < DESK_QUEUE)
			s->kept[s->kept_count++] = s->said;
		s->said++;
	}
}

/* When it says the next thing, or never. */
static int64_t
speaks_at(void)
{
	const desk_speech_t *const s = &desk.speech;

	return (s->said < s->count ? desk.started_at + (int64_t)s->said *
	    s->every_us : INT64_MAX);
}

/* One line of a tag with a check, a number and the rest. */
static void
say_checked(const char *tag, uint64_t number, const char *rest)
{
	char line[SMLM_SLOT_ANSWER_LINE_BYTES], check[9];
	const int count = snprintf(line, sizeof(line), "%s 00000000 %016" PRIx64
	    "%s\n", tag, number, rest);

	/* The texts of a desk fit in a line: it cuts none as a board does. */
	if (count < 0 || (size_t)count >= sizeof(line))
		abort();
	snprintf(check, sizeof(check), "%08" PRIx32, smlm_line_check(
	    (const uint8_t *)line, (size_t)count - 1, strlen(tag)));
	memcpy(line + strlen(tag) + 1, check, SMLM_CHECK_DIGITS);
	say(line);
}

/* The firmware says what the queue holds, and the count where it is told or due. */
static void
say_speech(bool in_report)
{
	desk_speech_t *const s = &desk.speech;
	char rest[SMLM_SLOT_ANSWER_LINE_BYTES];

	for (size_t i = 0; i < s->kept_count; i++) {
		if (s->texts != NULL)
			snprintf(rest, sizeof(rest), " %08" PRIx32 " =%s",
			    s->texts[s->kept[i]].process,
			    s->texts[s->kept[i]].spelled);
		else
			snprintf(rest, sizeof(rest), " %08x =line %" PRIu64,
			    (unsigned)(s->kept[i] % 2), s->kept[i]);
		say_checked("text", s->kept[i], rest);
		s->told = s->kept[i] + 1;
	}
	s->kept_count = 0;
	if (in_report || s->told < s->said)
		say_checked("count", s->said, "");
	s->told = s->said;
}

/* The app's line, what the program says, and what there is of its processes. */
static void
say_app(const char *app)
{
	const size_t first = strcspn(app, "\n") + 1;
	char line[64];

	if (desk.speech.count == 0) {
		say(app);
		return;
	}
	snprintf(line, sizeof(line), "%.*s", (int)first, app);
	say(line);
	say_speech(true);
	say(app + first);
}

/* A board that sees its console closed says nothing there. */
static bool
is_heard(void)
{
	if (desk.watch || (desk.leaves && desk.unplugged))
		return (!desk.unplugged);
	for (size_t i = 0; i < desk.port_count; i++)
		if (desk.open[i] && desk.ports[i] == DESK_BOARD)
			return (true);
	return (!desk.leaves);
}

static void
say_report(void)
{
	char line[SMLM_SLOT_ANSWER_LINE_BYTES], digits[3];
	smlm_slot_program_t program;
	int64_t next;

	say("\n");
	if (desk.number != SMLM_SLOT_NO_NUMBER) {
		if (!smlm_loader_result_line(identity(), desk.number, line))
			abort();
		say(line);
	} else {
		say(identity());
	}
	switch (smlm_slot_read_header(desk.board.slot, BOARD_UNIT,
	    BOARD_CAPACITY, &program)) {
	case SMLM_SLOT_SLOT_STATE_NONE:
		say("none\n");
		break;
	case SMLM_SLOT_SLOT_STATE_FOREIGN:
		say("foreign\n");
		break;
	case SMLM_SLOT_SLOT_STATE_PRESENT:
		say("present ");
		for (int i = 0; i < SMLM_SHA256_BYTES; i++) {
			snprintf(digits, sizeof(digits), "%02x",
			    program.digest[i]);
			say(digits);
		}
		say("\n");
		if (!whole_program(&program)) {
			say("damaged\n");
			break;
		}
		say_app(desk.app == NULL ? "app running 00000000\n" :
		    desk.app_later != NULL && desk.now >= desk.started_at +
		    RADIO_US ? desk.app_later : desk.app);
		break;
	}
	say(radio_lines(&next));
	say("end\n");
	if (desk.prints != NULL && whole_program(&program))
		say(desk.prints);
}

/* The next of the board's own works is due. */
static void
work(void)
{
	int64_t next;

	switch (desk.mode) {
	case DESK_OFF:
		start_board();
		break;
	case DESK_NORMAL:
		if (desk.watch && (desk.unplugged || (!desk.forged &&
		    desk.number == SMLM_SLOT_NO_NUMBER))) {
			desk.due = INT64_MAX;
			break;
		}
		if (desk.speech.count != 0 && !is_heard()) {
			desk.due = INT64_MAX;
			break;
		}
		speak();
		if (desk.now < desk.report_at) {
			say_speech(false);
			desk.due = speaks_at() < desk.report_at ? speaks_at() :
			    desk.report_at;
			break;
		}
		say_report();
		/*
		 * A board that sees its port opened says no more until then or
		 * until a change.
		 */
		(void)radio_lines(&next);
		desk.report_at = desk.leaves || (desk.watch && !desk.forged) ?
		    next : desk.to_host.busy_until / 1000 + INTERVAL_US;
		desk.due = speaks_at() < desk.report_at ? speaks_at() :
		    desk.report_at;
		break;
	case DESK_LOAD:
		pass(NULL, 0);
		break;
	case DESK_HUNG:
		reset_board((smlm_reset_record_t){ .watchdog = true });
		break;
	}
}

static void
hear(uint8_t byte)
{
	if (desk.line_begins && byte != '\n' && (desk.watch ?
	    desk.mode != DESK_LOAD || byte == SMLM_SLOT_REQUEST_BYTE :
	    desk.mode != DESK_LOAD && byte != SMLM_SLOT_REQUEST_BYTE))
		desk.astray++;
	desk.line_begins = byte == '\n';
	if (desk.mode == DESK_LOAD) {
		pass(&byte, 1);
	} else if (desk.mode == DESK_NORMAL && !desk.deaf) {
		smlm_request_reader_take(&desk.reader, &byte, 1);
		settle();
	}
}

/* Lets the desk go on until then, or until a byte is there for the computer. */
static void
go_on(int64_t until)
{
	while (!arrived(&desk.to_host) || desk.unplugged) {
		int64_t next = until;

		if (desk.due < next)
			next = desk.due;
		if (desk.to_board.count > 0 &&
		    desk.to_board.at[desk.to_board.first] < next)
			next = desk.to_board.at[desk.to_board.first];
		if (desk.press_at != 0 && desk.press_at < next)
			next = desk.press_at;
		if (desk.away_at != 0 && desk.away_at < next)
			next = desk.away_at;
		if (desk.power_at != 0 && desk.power_at < next)
			next = desk.power_at;
		if (desk.to_host.count > 0 && !desk.unplugged &&
		    desk.to_host.at[desk.to_host.first] < next)
			next = desk.to_host.at[desk.to_host.first];
		if (next > desk.now)
			desk.now = next;
		if (desk.away_at != 0 && desk.now >= desk.away_at) {
			desk.away_at = 0;
			part();
		} else if (desk.power_at != 0 && desk.now >= desk.power_at) {
			desk.power_at = 0;
			reset_board((smlm_reset_record_t){ .power = true });
		} else if (desk.press_at != 0 && desk.now >= desk.press_at) {
			desk.press_at = desk.press_again_at;
			desk.press_again_at = 0;
			desk.pressed = true;
			reset_board((smlm_reset_record_t){ .software = true });
		} else if (arrived(&desk.to_board))
			hear(take_byte(&desk.to_board));
		else if (desk.due <= desk.now)
			work();
		else if (desk.now >= until)
			return;
	}
}

/* ---- the computer --------------------------------------------------------------- */

static bool
list_devices(void *context, usb_devices_t *out)
{
	(void)context;
	*out = (usb_devices_t){ .count = 0 };
	for (size_t i = 0; i < desk.rp2040s; i++) {
		usb_device_t device = { .attachment = 50 + i,
		    .product = USB_PRODUCT_RUNNING };

		snprintf(device.place, USB_PLACE, "3-%zu", i);
		usb_devices_add(out, device);
	}
	return (true);
}

/* An RP2040 of the desk has no console, so it says no name. */
static bool
console_path(void *context, const usb_device_t *device,
    char path[static USB_CONSOLE_PATH])
{
	(void)context;
	(void)device;
	(void)path;
	return (false);
}

static int
choose(void *context, const board_outcome_t *outcome, board_watch_t *watch,
    void *watched)
{
	(void)context;
	(void)outcome;
	if (desk.exchanged)
		desk.returns++;
	if (!watch(watched))
		return (BOARD_LEFT_MEANWHILE);
	return (desk.answer);
}

/* No RP2040 of the desk can be loaded: picotool is asked for and missing. */
static tool_end_t
run_tool(void *context, char *const argv[], unsigned seconds,
    tool_output_t *out)
{
	(void)context;
	(void)argv;
	(void)seconds;
	out->length = 0;
	desk.tools++;
	return (TOOL_MISSING);
}

static bool
list_ports(void *context, serial_ports_t *out)
{
	(void)context;
	*out = (serial_ports_t){ .count = 0 };
	if (desk.watch)
		return (true);
	if (desk.unplugged && (desk.back_at == 0 || desk.now < desk.back_at))
		return (true);
	if (desk.unplugged) {
		desk.returns++;
		if (desk.renamed) {
			desk.identity = OTHER_IDENTITY;
			reset_board((smlm_reset_record_t){ .power = true });
		}
	}
	desk.unplugged = false;
	out->count = desk.port_count;
	for (size_t i = 0; i < desk.port_count; i++) {
		out->items[i].attachment = 70 + i + 10 * (size_t)desk.returns;
		out->items[i].bridge = desk.leaves ? &own_port : &bridge;
		snprintf(out->items[i].path_untrusted, SERIAL_PORT_PATH,
		    "/dev/cu.port%zu", i);
		snprintf(out->items[i].place, USB_PLACE, "%s.%zu",
		    desk.moved && desk.returns != 0 ? "0-9" : "0-1", i);
	}
	return (true);
}

static int
open_port(void *context, const serial_port_t *port, board_port_t *out)
{
	const size_t number = (size_t)(port->attachment % 10);

	(void)context;
	*out = (board_port_t){ .error = 0 };
	if (desk.ports[number] == DESK_HELD) {
		out->error = EBUSY;
		return (-1);
	}
	if (desk.ports[number] == DESK_FORBIDDEN) {
		out->error = EACCES;
		snprintf(out->group_untrusted, sizeof(out->group_untrusted),
		    "dialout");
		return (-1);
	}
	if (desk.ports[number] == DESK_RATELESS) {
		out->error = EINVAL;
		return (-1);
	}
	desk.open[number] = true;
	desk.gave[number] = false;
	desk.opens++;
	/* Nobody read what the board said before its port was open. */
	if (desk.leaves)
		desk.to_host.count = 0;
	if (desk.leaves && desk.mode == DESK_NORMAL)
		desk.due = desk.report_at = desk.now;
	return ((int)number);
}

static int
open_watch(void *context)
{
	(void)context;
	if (desk.no_helper)
		return (-1);
	desk.open[0] = true;
	desk.given_up_at = desk.now + SCAN_US;
	return (0);
}

static watch_end_t
watch_end(void *context)
{
	(void)context;
	if (desk.open[0])
		abort();
	return (desk.helper_end);
}

/* Lets the watch go on until then; false once its helper has ended. */
static bool
go_on_unlinked(int64_t until)
{
	if (desk.off_at != 0 && desk.now >= desk.off_at)
		desk.helper_end = WATCH_END_OFF;
	if (desk.helper_end != WATCH_END_CLOSED)
		return (false);
	while (desk.unplugged && desk.now < until) {
		go_on(desk.link_at > desk.now && desk.link_at < until ?
		    desk.link_at : until);
		if (desk.link_at != 0 && desk.now >= desk.link_at) {
			desk.unplugged = false;
			desk.was_linked = true;
			desk.to_host.count = 0;
			/* It sees its console opened. */
			if (desk.mode == DESK_NORMAL)
				desk.due = desk.report_at = desk.now;
		} else if (desk.now >= desk.given_up_at) {
			desk.helper_end = desk.was_linked ? WATCH_END_GONE :
			    WATCH_END_NONE;
			return (false);
		}
	}
	return (true);
}

static int
read_port(void *context, int port, uint8_t *bytes, size_t room, int wait_ms)
{
	const int64_t until = desk.now + (int64_t)wait_ms * 1000;
	const char *text = desk.ports[port] == DESK_TEXT ?
	    "uart:~$ smlmicro\nresult 1\n" : desk.ports[port] == DESK_ANOTHER ?
	    "\n" BOARD_IDENTITY : "";
	size_t count = 0;

	(void)context;
	if (!desk.open[port])
		abort();
	if (desk.swapped && desk.returns != 0) {
		desk.now = until;
		return (0);
	}
	if (desk.watch) {
		if (!go_on_unlinked(until))
			return (BOARD_CONSOLE_LOST);
		if (desk.unplugged)
			return (0);
	}
	if (desk.ports[port] == DESK_KEPT && !desk.gave[port]) {
		desk.gave[port] = true;
		memcpy(bytes, "\n" BOARD_IDENTITY, sizeof(BOARD_IDENTITY));
		return ((int)sizeof(BOARD_IDENTITY));
	}
	if (desk.ports[port] != DESK_BOARD) {
		desk.now = until;
		memcpy(bytes, text, strlen(text));
		return ((int)strlen(text));
	}
	if (!desk.unplugged)
		go_on(until);
	if (desk.unplugged)
		return (desk.watch ? 0 : BOARD_CONSOLE_LOST);
	while (count < room && arrived(&desk.to_host) && !desk.unplugged) {
		bytes[count] = take_byte(&desk.to_host);
		if (desk.echo == DESK_ECHO_BOARD)
			carry(&desk.to_board, bytes[count]);
		count++;
	}
	return ((int)count);
}

static bool
write_port(void *context, int port, const uint8_t *bytes, size_t count)
{
	char place[USB_PLACE] = BOARD_PLACE_OF_WATCH;

	(void)context;
	if (!desk.watch)
		snprintf(place, sizeof(place), "0-1.%d", port);
	if (!desk.open[port])
		abort();
	desk.unguarded = desk.unguarded || strcmp(desk.owns, place) != 0;
	desk.wrote[port] += (int)count;
	if ((desk.swapped || desk.renamed) && desk.returns != 0)
		desk.wrote_unheard += (int)count;
	if (desk.interrupt_at != 0 && desk.now >= desk.interrupt_at)
		desk.sent_late = true;
	/* What is sent to the watch while it is not linked is dropped. */
	if (desk.unplugged)
		return (desk.watch);
	for (size_t i = 0; i < count && desk.ports[port] == DESK_BOARD; i++) {
		carry(&desk.to_board, bytes[i]);
		if (desk.echo == DESK_ECHO_SMLM)
			carry(&desk.to_host, bytes[i]);
	}
	return (true);
}

static void
close_port(void *context, int port)
{
	(void)context;
	if (!desk.open[port])
		abort();
	desk.open[port] = false;
}

static uint32_t
draw(void *context)
{
	(void)context;
	return (NUMBER + desk.drawn++);
}

static int64_t
now_ms(void *context)
{
	(void)context;
	return (desk.now / 1000);
}

static void
sleep_ms(void *context, int ms)
{
	(void)context;
	desk.now += (int64_t)ms * 1000;
}

static bool
interrupted(void *context)
{
	(void)context;
	return (desk.interrupt_at != 0 && desk.now >= desk.interrupt_at);
}

static bool
is_read(void *context)
{
	(void)context;
	return (desk.unread_at == 0 || desk.now < desk.unread_at);
}

/*
 * A file for words, in memory: a test opens tens of thousands of them, and in a
 * directory for temporary files each would wait for all that others do there.
 */
static FILE *
words_open(void)
{
	return (fmemopen(NULL, sizeof(desk.said), "w+"));
}

/* Adds to what the desk's person was told what the words say. */
static void
words_close(FILE *f, char *out, size_t room)
{
	const size_t used = strlen(out);
	size_t count;

	rewind(f);
	count = fread(out + used, 1, room - used - 1, f);
	out[used + count] = '\0';
	fclose(f);
}

static void
found(void *context, const smlm_slot_identity_t *identity, bool failed)
{
	FILE *const f = words_open();

	(void)context;
	if (f == NULL)
		return;
	board_say_found(f, identity, failed);
	words_close(f, desk.said, sizeof(desk.said));
}

static void
runs(void *context, const board_program_t *program)
{
	FILE *const f = words_open();

	(void)context;
	if (f == NULL)
		return;
	board_say_running(f, program);
	words_close(f, desk.said, sizeof(desk.said));
}

static void
says(void *context, const board_program_t *program, const smlm_slot_said_t *said,
    text_news_t news)
{
	FILE *const f = words_open();

	(void)context;
	if (f == NULL)
		return;
	board_say_said(f, program, said, news);
	words_close(f, desk.said, sizeof(desk.said));
}

static void
fares(void *context, const board_program_t *program,
    const smlm_slot_report_t *was, const smlm_slot_report_t *report)
{
	FILE *const f = words_open();

	(void)context;
	if (f == NULL)
		return;
	board_say_changes(file_sink(f), &program->faults, program->project,
	    was, report);
	words_close(f, desk.said, sizeof(desk.said));
}

static void
radio(void *context, const board_program_t *program,
    const smlm_slot_radio_t *heard, bool ended)
{
	FILE *const f = words_open();

	(void)context;
	if (f == NULL)
		return;
	bluetooth_say(f, &program->bluetooth, heard, ended);
	if (desk.is_over)
		words_close(f, desk.last, sizeof(desk.last));
	else
		words_close(f, desk.said, sizeof(desk.said));
}

static void
ended(void *context, const board_outcome_t *outcome)
{
	(void)context;
	(void)outcome;
	desk.is_over = true;
	desk.over_at = desk.now;
}

static int
hold(void *context, const char *place)
{
	(void)context;
	if (desk.taken != NULL && strcmp(desk.taken, place) == 0)
		return (EWOULDBLOCK);
	if (strcmp(place, BOARD_PLACE_OF_WATCH) == 0)
		snprintf(desk.owns, sizeof(desk.owns), "%s", place);
	return (0);
}

static void
keep(void *context, const char *place)
{
	(void)context;
	snprintf(desk.owns, sizeof(desk.owns), "%s", place == NULL ? "" : place);
}

static void
leaves(void *context, const board_outcome_t *outcome)
{
	FILE *const f = words_open();

	(void)context;
	if (f == NULL)
		return;
	board_say_held(f, outcome);
	words_close(f, desk.said, sizeof(desk.said));
}

const board_host_t	desk_host = {
	.directory = "/nonexistent",
	.list = list_devices,
	.tool = run_tool,
	.console_path = console_path,
	.hold = hold,
	.keep = keep,
	.leaves = leaves,
	.ports = list_ports,
	.open_port = open_port,
	.read_port = read_port,
	.write_port = write_port,
	.close_port = close_port,
	.open_watch = open_watch,
	.watch_end = watch_end,
	.draw = draw,
	.now_ms = now_ms,
	.sleep_ms = sleep_ms,
	.interrupted = interrupted,
	.is_read = is_read,
	.choose = choose,
	.found = found,
	.runs = runs,
	.says = says,
	.fares = fares,
	.radio = radio,
	.ended = ended,
};

/* ---- the desk's own steps --------------------------------------------------------- */

void
desk_lay(const uint8_t *earlier, size_t size)
{
	smlm_slot_header_fields_t header = { .magic = SMLM_SLOT_MAGIC,
	    .format = SMLM_SLOT_FORMAT, .length = (uint32_t)size };

	desk = (desk_t){ .now = 1000000, .random = 1, .port_count = 1,
	    .answer = BOARD_NOBODY_ASKED,
	    .to_board = { .lose_at = SIZE_MAX },
	    .to_host = { .lose_at = SIZE_MAX } };
	board_begin(&desk.board, false);
	if (size > 0) {
		smlm_sha256(earlier, size, header.digest);
		smlm_slot_put_header(desk.board.slot, &header);
		memcpy(desk.board.slot + BOARD_UNIT, earlier, size);
	}
	reset_board((smlm_reset_record_t){ .power = true });
}

void
desk_lay_watch(const uint8_t *earlier, size_t size, int press_in_ms)
{
	desk_lay(earlier, size);
	desk.watch = desk.unplugged = true;
	desk.identity = "smlmicro 00000002 0.1.0 " SMLM_SLOT_RAM_BOARD "\n";
	desk.which = "bangle";
	desk.press_at = press_in_ms < 0 ? 0 :
	    desk.now + (int64_t)press_in_ms * 1000;
}

void
desk_clear(void)
{
	board_end(&desk.board);
}

board_end_t
desk_command(const uint8_t *image, size_t size, const project_t *project,
    char *out, size_t room)
{
	const board_program_t program = { .image = image, .size = size,
	    .project = project, .bluetooth = desk.bluetooth,
	    .faults = desk.classes != NULL ? *desk.classes :
	    (fault_image_t){ .heap = desk.heap } };
	FILE *f;

	desk.said[0] = desk.last[0] = '\0';
	desk.is_over = false;
	board_write_slot(&desk_host, image != NULL ? &program : NULL,
	    desk.which, &desk.outcome);
	for (size_t i = 0; i < DESK_PORTS; i++)
		if (desk.open[i])
			abort();
	if (out != NULL && (f = words_open()) != NULL) {
		out[0] = '\0';
		board_say(f, &desk.outcome, "0.2");
		words_close(f, out, room);
	}
	return (desk.unguarded ? BOARD_NO_LOCK : desk.outcome.end);
}

bool
desk_holds(const uint8_t *image, size_t size)
{
	smlm_slot_program_t program;

	if (size == 0)
		return (smlm_slot_read_header(desk.board.slot, BOARD_UNIT,
		    BOARD_CAPACITY, &program) == SMLM_SLOT_SLOT_STATE_NONE);
	return (whole_program(&program) && program.length == size &&
	    memcmp(desk.board.slot + BOARD_UNIT, image, size) == 0);
}
