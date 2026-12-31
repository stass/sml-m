/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Which board a command is for (board_find.h). */

#include <errno.h>
#include <string.h>

#include "board_find.h"
#include "board_lines.h"
#include "serial_board.h"

/* Waits, in milliseconds. */
enum {
	/* On one port before the next has its turn. */
	TURN_MS = 20,
	/*
	 * A bridge gives at its port's opening what it kept while nobody had the
	 * port, and a line sent to the board in the first moments can be lost.
	 * What it kept is there by then, and no longer than this.
	 */
	KEPT_MS = 50,
#ifdef SMLM_SERIAL_SEED_KEPT_HEARD
	/* Seeded fault: a board's old word is taken for its answer. */
	KEPT_BYTES = 0,
#else
	KEPT_BYTES = 65536,
#endif
	/* The list of ports, while one of them is being attached. */
	SETTLE_MS = 5000,
	POLL_MS = 100,
	/* A chip's report on USB, which it makes as its console is opened. */
	NAME_MS = 1500,
	/*
	 * The watch's first line.  The program that looks for it gives up by itself
	 * before, so this is for one that does not.
	 */
	WATCH_MS = 150000,
};

/* ---- the serial ports ------------------------------------------------------- */

/* A port that is listened to: open as port, or -1; opened says why it is not. */
typedef struct listener {
	int			port;
	board_port_t		opened;
	bool			heard;
	bool			failed;
	smlm_slot_identity_t	identity;
	board_lines_t		lines;
} listener_t;

/*
 * Drops what the bridges kept from before their ports were opened, so that what
 * is heard from here on was said since.  A board's own port keeps nothing, and its
 * report comes at the opening.  The bound is one of bytes, not of time: it holds
 * however long this program is kept from running.
 */
static void
drop_kept(const board_t *b, const serial_ports_t *ports, const listener_t *all)
{
	uint8_t bytes[256];

	if (ports->count > 0)
		b->host->sleep_ms(b->host->context, KEPT_MS);
	for (size_t i = 0; i < ports->count; i++) {
		if (all[i].port == -1 || ports->items[i].bridge->leaves)
			continue;
		for (size_t dropped = 0; dropped < KEPT_BYTES;) {
			const int count = b->host->read_port(b->host->context,
			    all[i].port, bytes, sizeof(bytes), 0);

			/* Listening finds a port that went away. */
			if (count <= 0)
				break;
			dropped += (size_t)count;
		}
	}
}

/* Listens to the port for one turn. */
static void
listen(const board_t *b, listener_t *l)
{
	board_said_t said;
	uint8_t bytes[256];
	const int count = b->host->read_port(b->host->context, l->port, bytes,
	    sizeof(bytes), TURN_MS);

	if (count == BOARD_CONSOLE_LOST) {
		b->host->close_port(b->host->context, l->port);
		l->port = -1;
		return;
	}
	for (int i = 0; i < count && !l->heard; i++)
		if (board_lines_take(&l->lines, bytes[i], &said) &&
		    said.names_board) {
			l->heard = true;
			l->failed = said.by_watchdog;
			l->identity = said.identity;
		}
}

/* Listens to all of them until each was heard or the time ends. */
static bool
listen_to_all(board_t *b, listener_t *all, size_t count)
{
	const int64_t ends = board_now(b) + BOARD_LISTEN_MS;
	bool more = true;

	while (more && board_now(b) < ends) {
		if (b->host->interrupted(b->host->context))
			return (board_fail(b, BOARD_INTERRUPTED));
		more = false;
		for (size_t i = 0; i < count; i++)
			if (all[i].port != -1 && !all[i].heard) {
				listen(b, &all[i]);
				more = true;
			}
	}
	return (true);
}

/*
 * A search under way for the command b: what the lists have, the listeners of the
 * ports, and of each board of the outcome whether it is a port, and its place in its
 * list.
 */
typedef struct search {
	board_t		*b;
	usb_devices_t	devices;
	serial_ports_t	ports;
	listener_t	listeners[SERIAL_PORTS_KEPT];
	struct {
		bool	serial;
		size_t	at;
	}		from[BOARDS_KEPT];
} search_t;

static bool
list_ports(board_t *b, serial_ports_t *out)
{
	const int64_t ends = board_now(b) + SETTLE_MS;

	while (!b->host->ports(b->host->context, out)) {
		if (board_now(b) >= ends)
			return (board_fail(b, BOARD_UNLISTED));
		b->host->sleep_ms(b->host->context, POLL_MS);
		if (b->host->interrupted(b->host->context))
			return (board_fail(b, BOARD_INTERRUPTED));
	}
	return (true);
}

/* Leaves in the lists the ports of the ESP32-S3s alone. */
static void
keep_rom_ports(search_t *s)
{
	size_t kept = 0;

	s->devices.count = 0;
	for (size_t i = 0; i < s->ports.count; i++)
		if (s->ports.items[i].bridge->rom)
			s->ports.items[kept++] = s->ports.items[i];
	s->ports.count = kept;
}

/* Opens every port to listen, or has the reason why it does not open. */
static void
open_ports(board_t *b, search_t *s)
{
	for (size_t i = 0; i < s->ports.count; i++) {
		listener_t *const l = &s->listeners[i];

		*l = (listener_t){ .heard = false, .port = -1 };
		/* Its opening can reset the chip, so only a chosen one is opened. */
		if (s->ports.items[i].bridge->rom)
			continue;
		l->port = b->host->open_port(b->host->context,
		    &s->ports.items[i], &l->opened);
		board_lines_begin(&l->lines);
#ifdef SMLM_SERIAL_SEED_UNHEARD
		/* Seeded fault: a port is a board without a word from it. */
		l->heard = true;
		l->identity.format = SMLM_SLOT_FORMAT;
#endif
	}
}

/* Closes those that no board was taken on. */
static void
close_ports(const board_t *b, search_t *s)
{
	for (size_t i = 0; i < s->ports.count; i++)
		if (s->listeners[i].port != -1)
			b->host->close_port(b->host->context,
			    s->listeners[i].port);
}

/* ---- where a board is ---------------------------------------------------- */

/* Takes digits at *at; false when there are none. */
static bool
take_digits(const char **at)
{
	const char *const start = *at;

	while (**at >= '0' && **at <= '9')
		(*at)++;
	return (*at != start);
}

/* Whether the text has the form of a place, such as 20-2.3. */
static bool
is_place(const char *text)
{
#ifdef SMLM_BOARD_SEED_NAMED_AS_PORT
	/* Seeded fault: a place that no board has is looked for in the names. */
	return (false);
#endif
	if (!take_digits(&text) || *text++ != '-' || !take_digits(&text))
		return (false);
	while (*text == '.') {
		text++;
		if (!take_digits(&text))
			return (false);
	}
	return (*text == '\0');
}

/* Whether the text has the form of a port, of any of the systems. */
static bool
is_port(const char *text)
{
	static const char *const starts[] = { "/dev/", "cu.", "cuaU", "tty" };

	for (size_t i = 0; i < sizeof(starts) / sizeof(starts[0]); i++)
		if (strncmp(text, starts[i], strlen(starts[i])) == 0)
			return (true);
	return (false);
}

/* Whether which is the board's place, or its port, /dev/ or not. */
static bool
is_where(const char *place, const char *port, const char *which)
{
	static const char devices[] = "/dev/";
	const size_t start = sizeof(devices) - 1;

	if (is_place(which))
		return (strcmp(place, which) == 0);
	return (is_port(which) && (strcmp(port, which) == 0 ||
	    (strncmp(port, devices, start) == 0 &&
	    strcmp(port + start, which) == 0)));
}

/* ---- the boards there are ---------------------------------------------------- */

const board_chip_t *
board_chip_of(uint16_t product)
{
	static const board_chip_t chips[] = {
		{ .name = "RP2040", .loader = USB_PRODUCT_LOADER,
		    .running = USB_PRODUCT_RUNNING, .drive = "RPI-RP2",
		    .example = "kb2040" },
		{ .name = "RP2350", .loader = USB_PRODUCT_RP2350_LOADER,
		    .running = USB_PRODUCT_RP2350_RUNNING, .drive = "RP2350",
		    .example = "pico2" },
	};

	for (size_t i = 0; i < sizeof(chips) / sizeof(chips[0]); i++)
		if (product == chips[i].loader || product == chips[i].running)
			return (&chips[i]);
	return (NULL);
}

static void
add_board(board_t *b, search_t *s, bool serial, size_t at,
    const board_seen_t *seen)
{
	board_outcome_t *const o = b->out;

	s->from[o->board_count].serial = serial;
	s->from[o->board_count].at = at;
	o->boards[o->board_count++] = *seen;
}

static void
add_device(board_t *b, search_t *s, size_t at)
{
	const usb_device_t *const device = &s->devices.items[at];
	board_seen_t seen = { .kind = BOARD_KIND_UNNAMED,
	    .chip = board_chip_of(device->product) };

	if (seen.chip == NULL)
		return;
	if (device->product == seen.chip->loader)
		seen.kind = BOARD_KIND_LOADER;
	memcpy(seen.place, device->place, USB_PLACE);
	add_board(b, s, false, at, &seen);
}

/* A port on which a board was heard is one; of any other the outcome has why. */
static void
add_port(board_t *b, search_t *s, size_t at)
{
	const serial_port_t *const port = &s->ports.items[at];
	const listener_t *const l = &s->listeners[at];
	board_seen_t seen = { .kind = BOARD_KIND_NAMED,
	    .identity = l->identity, .failed = l->failed };
	board_port_t *silent;

	if (port->bridge->rom) {
		seen.kind = BOARD_KIND_FAMILY;
	} else if (!l->heard) {
		silent = &b->out->ports[b->out->port_count++];
		*silent = l->opened;
		memcpy(silent->path_untrusted, port->path_untrusted,
		    SERIAL_PORT_PATH);
		silent->baud = port->bridge->baud;
		return;
	}
	memcpy(seen.place, port->place, USB_PLACE);
	memcpy(seen.port.path_untrusted, port->path_untrusted, SERIAL_PORT_PATH);
	add_board(b, s, true, at, &seen);
}

/* A board that smlm cannot load. */
static void
add_other(board_outcome_t *o, const usb_device_t *device)
{
	board_seen_t *const seen = &o->others[o->other_count];

	if (board_chip_of(device->product) != NULL)
		return;
	switch (device->product) {
	case USB_PRODUCT_PICOPROBE:
	case USB_PRODUCT_PROBE:
	case USB_PRODUCT_HUB:
	case USB_PRODUCT_HUB_3:
		return;
	}
	*seen = (board_seen_t){ .kind = BOARD_KIND_OTHER };
	memcpy(seen->place, device->place, USB_PLACE);
	o->other_count++;
}

static void
gather(board_t *b, search_t *s)
{
	for (size_t i = 0; i < s->devices.count; i++)
		add_device(b, s, i);
	for (size_t i = 0; i < s->ports.count; i++)
		add_port(b, s, i);
	for (size_t i = 0; i < s->devices.count; i++)
		add_other(b->out, &s->devices.items[i]);
}

/* ---- the boards that other commands have --------------------------------- */

/* The chip on USB, not asked; fits: --board gives its place or its port. */
static board_seen_t
held_device(const board_t *b, const usb_device_t *device)
{
	board_seen_t seen = { .kind = BOARD_KIND_HELD,
	    .chip = board_chip_of(device->product) };
	char path[USB_CONSOLE_PATH] = "";

	if (b->host->console_path(b->host->context, device, path))
		memcpy(seen.port.path_untrusted, path, sizeof(path));
	memcpy(seen.place, device->place, USB_PLACE);
	seen.fits = b->out->which != NULL &&
	    is_where(seen.place, seen.port.path_untrusted, b->out->which);
	return (seen);
}

/* The same of a serial port. */
static board_seen_t
held_port(const board_t *b, const serial_port_t *port)
{
	board_seen_t seen = { .kind = port->bridge->rom ? BOARD_KIND_FAMILY :
	    BOARD_KIND_HELD };

	memcpy(seen.port.path_untrusted, port->path_untrusted,
	    SERIAL_PORT_PATH);
	memcpy(seen.place, port->place, USB_PLACE);
	seen.fits = b->out->which != NULL &&
	    is_where(seen.place, seen.port.path_untrusted, b->out->which);
	return (seen);
}

/*
 * Takes the board for this command, and has in *ours whether that was done.  One
 * that another command has joins the outcome's held ones.  False, with the end
 * set, when its lock cannot be taken for another reason.
 */
static bool
claim(board_t *b, const board_seen_t *there, bool *ours)
{
	board_outcome_t *const o = b->out;
#ifdef SMLM_BOARD_SEED_LOCKS_PORT
	/* Seeded fault: a lock by the port, gone while the loader is in charge. */
	const char *const path = there->port.path_untrusted;
	const int error = path[0] == '\0' ? 0 : b->host->hold(b->host->context,
	    path + sizeof("/dev/") - 1);
#else
	const int error = b->host->hold(b->host->context, there->place);
#endif

	*ours = error == 0;
	if (error == EWOULDBLOCK) {
		o->held[o->held_count++] = *there;
		return (true);
	}
	o->lock_error = error;
	return (error == 0 || board_fail(b, BOARD_NO_LOCK));
}

/*
 * Takes every board of the lists, or where --board gives the port or the place of
 * one, that one alone.  The lists then have what was taken, and the devices that
 * are no board to load.
 */
static bool
claim_all(board_t *b, search_t *s)
{
	board_seen_t boards[USB_DEVICES_KEPT], ports[SERIAL_PORTS_KEPT];
	size_t kept = 0;
	bool by_place = false, ours;

	for (size_t i = 0; i < s->devices.count; i++) {
		boards[i] = held_device(b, &s->devices.items[i]);
		by_place = by_place || (boards[i].chip != NULL && boards[i].fits);
	}
	for (size_t i = 0; i < s->ports.count; i++) {
		ports[i] = held_port(b, &s->ports.items[i]);
		by_place = by_place || ports[i].fits;
	}
	for (size_t i = 0; i < s->devices.count; i++) {
		ours = boards[i].chip == NULL;
		if (!ours && (!by_place || boards[i].fits) &&
		    !claim(b, &boards[i], &ours))
			return (false);
		if (ours)
			s->devices.items[kept++] = s->devices.items[i];
	}
	s->devices.count = kept;
	kept = 0;
	for (size_t i = 0; i < s->ports.count; i++) {
		ours = false;
		if ((!by_place || ports[i].fits) && !claim(b, &ports[i], &ours))
			return (false);
		if (ours)
			s->ports.items[kept++] = s->ports.items[i];
	}
	s->ports.count = kept;
	return (true);
}

/*
 * Whether another command has the board that is meant: that at the place or the
 * port that --board gives, or where it gives nothing, any.
 */
static bool
is_in_use(const board_outcome_t *o)
{
	for (size_t i = 0; i < o->held_count; i++)
		if (o->which == NULL || o->held[i].fits)
			return (true);
	return (false);
}

/* ---- their names --------------------------------------------------------------- */

/* Reads the open console until a line names the board or the time ends. */
static bool
read_name(board_t *b, board_seen_t *seen)
{
	const int64_t ends = board_now(b) + NAME_MS;
	board_lines_t lines;
	board_said_t said;
	uint8_t bytes[256];
	int count = 0;

	board_lines_begin(&lines);
	while (count != BOARD_CONSOLE_LOST && board_now(b) < ends) {
		if (b->host->interrupted(b->host->context))
			return (board_fail(b, BOARD_INTERRUPTED));
		count = b->host->read_console(b->host->context, bytes,
		    sizeof(bytes), TURN_MS);
		for (int i = 0; i < count; i++)
			if (board_lines_take(&lines, bytes[i], &said) &&
			    said.names_board) {
				seen->kind = BOARD_KIND_NAMED;
				seen->identity = said.identity;
				return (true);
			}
	}
	return (true);
}

/*
 * Has each chip on USB that runs say its name, which SML/M's firmware does as its
 * console is opened.  Nothing is sent, and one that says nothing stays unnamed.
 * False when the person interrupted.
 */
static bool
hear_names(board_t *b, const search_t *s)
{
	const board_host_t *const host = b->host;
	bool goes_on = true;

	for (size_t i = 0; i < b->out->board_count && goes_on; i++) {
		board_seen_t *const seen = &b->out->boards[i];
		const usb_device_t *device;
		char path[USB_CONSOLE_PATH] = "";

		if (seen->kind != BOARD_KIND_UNNAMED)
			continue;
		device = &s->devices.items[s->from[i].at];
		if (!host->console_path(host->context, device, path))
			continue;
		if (host->open_console(host->context, device, &seen->port)) {
			goes_on = read_name(b, seen);
			host->close_console(host->context);
		}
		memcpy(seen->port.path_untrusted, path, sizeof(path));
	}
	return (goes_on);
}

/* ---- the choice ------------------------------------------------------------------ */

static char
lower(char c)
{
	return (c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c);
}

/* Whether part stands in text, letters of either case being one. */
static bool
has_part(const char *text, const char *part)
{
	const size_t length = strlen(text), wanted = strlen(part);
	size_t same;

	for (size_t at = 0; at + wanted <= length; at++) {
		for (same = 0; same < wanted &&
		    lower(text[at + same]) == lower(part[same]);)
			same++;
		if (same == wanted)
			return (true);
	}
	return (false);
}

/*
 * Whether --board names this one: by its port, its place or a part of its name.
 * What has the form of a port or a place is no part of a name, or a board could
 * stand in for another by calling itself after that one's port.  For an installation
 * a name says too little: here it is the chip's, and another command can have the
 * board that is meant.
 */
static bool
is_named(const board_seen_t *seen, const char *which, bool installs)
{
	if (installs || is_place(which) || is_port(which))
		return (is_where(seen->place, seen->port.path_untrusted,
		    which));
	switch (seen->kind) {
	case BOARD_KIND_NAMED:
		return (has_part(seen->identity.board.untrusted, which));
	case BOARD_KIND_LOADER:
		return (has_part(seen->chip->name, which));
	case BOARD_KIND_FAMILY:
		return (has_part("ESP32-S3", which));
	case BOARD_KIND_UNNAMED:
	case BOARD_KIND_HELD:
	case BOARD_KIND_OTHER:
		break;
	}
	return (false);
}

static bool
choose_named(board_t *b, size_t *chosen)
{
	board_outcome_t *const o = b->out;
	size_t fitting = 0;

	for (size_t i = 0; i < o->board_count; i++) {
		o->boards[i].fits = is_named(&o->boards[i], o->which,
		    o->installs);
		if (o->boards[i].fits) {
			fitting++;
			*chosen = i;
		}
	}
	return (fitting == 1 || board_fail(b, BOARD_NOT_FIT));
}

/*
 * Whether each board that was found is at its place under the attachment that it
 * had then.
 */
static bool
are_there(const search_t *s, const usb_devices_t *devices,
    const serial_ports_t *ports)
{
	for (size_t i = 0; i < s->b->out->board_count; i++) {
		const size_t at = s->from[i].at;
		bool there = false;

		if (s->from[i].serial)
			for (size_t j = 0; j < ports->count &&
			    j < SERIAL_PORTS_KEPT; j++)
				there = there || (ports->items[j].attachment ==
				    s->ports.items[at].attachment &&
				    strcmp(ports->items[j].place,
				    s->ports.items[at].place) == 0);
		else
			for (size_t j = 0; j < devices->count &&
			    j < USB_DEVICES_KEPT; j++)
				there = there || (devices->items[j].attachment ==
				    s->devices.items[at].attachment &&
				    devices->items[j].product ==
				    s->devices.items[at].product &&
				    strcmp(devices->items[j].place,
				    s->devices.items[at].place) == 0);
		if (!there)
			return (false);
	}
	return (true);
}

/* board_watch_t of a search: lists that are not settled say nothing yet. */
static bool
watch(void *watched)
{
	const search_t *const s = watched;
	const board_host_t *const host = s->b->host;
	usb_devices_t devices;
	serial_ports_t ports;

	return (!host->list(host->context, &devices) ||
	    !host->ports(host->context, &ports) ||
	    are_there(s, &devices, &ports));
}

/*
 * A person can take long to answer, and unplug boards meanwhile to see which is
 * which.  A number is then no longer the board that it was, whatever stands at its
 * place, so the command ends.
 */
static bool
choose_asked(board_t *b, search_t *s, size_t *chosen)
{
	const int answer = b->host->choose(b->host->context, b->out, watch, s);
	usb_devices_t devices;
	serial_ports_t ports;

	if (b->host->interrupted(b->host->context))
		return (board_fail(b, BOARD_INTERRUPTED));
	if (answer == BOARD_NOBODY_ASKED)
		return (board_fail(b, BOARD_SEVERAL));
	if (answer == BOARD_LEFT_MEANWHILE)
		return (board_fail(b, BOARD_CHANGED));
	if (answer < 0 || (size_t)answer >= b->out->board_count)
		return (board_fail(b, BOARD_NOT_CHOSEN));
	if (!board_list(b, &devices) || !list_ports(b, &ports))
		return (false);
	*chosen = (size_t)answer;
	return (are_there(s, &devices, &ports) ||
	    board_fail(b, BOARD_CHANGED));
}

/* What the command ends with that found no board to load. */
static board_end_t
none(const board_outcome_t *o)
{
	if (is_in_use(o))
		return (BOARD_IN_USE);
	if (o->which != NULL &&
	    o->other_count + o->port_count + o->held_count > 0)
		return (BOARD_NOT_FIT);
	return (o->port_count == 0 && o->other_count == 1 &&
	    o->others[0].kind == BOARD_KIND_OTHER ? BOARD_FOREIGN : BOARD_NONE);
}

/*
 * Whether the one board could be another than the person means: another command
 * has a board; or its port says only which family its chip is of, and another
 * port, that could be the board's, is busy or silent.
 */
static bool
is_doubtful(const board_outcome_t *o)
{
	return (o->held_count > 0 ||
	    (o->boards[0].kind == BOARD_KIND_FAMILY && o->port_count > 0));
}

static bool
choose(board_t *b, search_t *s, size_t *chosen)
{
	const board_outcome_t *const o = b->out;

	*chosen = 0;
	if (o->board_count == 0)
		return (board_fail(b, none(o)));
	b->choice = BOARD_BY_PLACE;
	if (o->board_count == 1 && o->which == NULL && !is_doubtful(o) &&
	    !o->installs)
		return (true);
	if (o->which == NULL)
		b->choice = BOARD_BY_LIST;
	else if (!is_place(o->which) && !is_port(o->which))
		b->choice = BOARD_BY_NAME;
	return (hear_names(b, s) && (o->which != NULL ?
	    choose_named(b, chosen) : choose_asked(b, s, chosen)));
}

/* Takes the board for the command: a port's stays open. */
static void
take(board_t *b, search_t *s, size_t chosen)
{
	board_outcome_t *const o = b->out;
	const size_t at = s->from[chosen].at;

	b->chosen = &o->boards[chosen];
	o->chip = b->chosen->chip;
	if (!s->from[chosen].serial) {
		b->device = s->devices.items[at];
		b->ran = b->device.product != o->chip->loader;
		return;
	}
	b->serial = o->serial = true;
	b->where = s->ports.items[at];
	b->port = s->listeners[at].port;
	s->listeners[at].port = -1;
	o->identity = b->chosen->identity;
	o->capacity = b->where.bridge->capacity;
	o->loader_waits = b->chosen->failed;
}

/* ---- the watch ---------------------------------------------------------------- */

/* Whether the command, which fits no board that is attached, asks for the watch. */
static bool
is_for_watch(const board_outcome_t *o)
{
	size_t fitting = 0;

	if (o->installs || o->which == NULL || o->which[0] == '\0' ||
	    is_place(o->which) ||
	    is_port(o->which) || !has_part(SMLM_SLOT_RAM_BOARD, o->which))
		return (false);
	for (size_t i = 0; i < o->board_count; i++)
		if (o->boards[i].fits)
			fitting++;
	return (fitting == 0);
}

/* Listens to the open port until a line names the watch. */
static bool
hear_watch(board_t *b, board_seen_t *seen)
{
	const int64_t ends = board_now(b) + WATCH_MS;
	board_lines_t lines;
	board_said_t said;
	uint8_t bytes[256];

	board_lines_begin(&lines);
	while (board_now(b) < ends) {
		const int count = b->host->interrupted(b->host->context) ? 0 :
		    b->host->read_port(b->host->context, b->port, bytes,
		    sizeof(bytes), POLL_MS);

		if (b->host->interrupted(b->host->context))
			return (board_fail(b, BOARD_INTERRUPTED));
		if (count == BOARD_CONSOLE_LOST)
			return (board_fail(b, serial_board_lost(b)));
		for (int i = 0; i < count; i++)
			if (board_lines_take(&lines, bytes[i], &said) &&
			    said.names_board) {
				seen->identity = said.identity;
				return (true);
			}
	}
	return (board_fail(b, BOARD_WATCH_GONE));
}

/* Looks for the watch and takes it for the command. */
static bool
find_watch(board_t *b)
{
	board_outcome_t *const o = b->out;
	board_seen_t *const seen = &o->boards[o->board_count++];
	int error;

	*seen = (board_seen_t){ .kind = BOARD_KIND_NAMED, .fits = true };
	b->chosen = seen;
	b->choice = BOARD_BY_NAME;
	b->serial = o->serial = o->watch = true;
	o->program.one_start = true;
	b->where = (serial_port_t){ .bridge = &serial_bridge_of_watch };
	o->capacity = b->where.bridge->capacity;
	error = b->host->hold(b->host->context, BOARD_PLACE_OF_WATCH);
	if (error != 0) {
		o->lock_error = error;
		return (board_fail(b, error == EWOULDBLOCK ? BOARD_IN_USE :
		    BOARD_NO_LOCK));
	}
	b->port = b->host->open_watch(b->host->context);
	if (b->port == -1)
		return (board_fail(b, BOARD_WATCH_NO_HELPER));
	if (!hear_watch(b, seen))
		return (false);
	o->identity = seen->identity;
	return (true);
}

/* A board that is attached to this computer. */
static bool
find_attached(board_t *b)
{
	search_t s;
	size_t chosen;
	bool found;

	s.b = b;
	if (!board_list(b, &s.devices) || !list_ports(b, &s.ports))
		return (false);
	/* Of more than are kept, some would go unseen. */
	if (s.devices.count > USB_DEVICES_KEPT ||
	    s.ports.count > SERIAL_PORTS_KEPT)
		return (board_fail(b, BOARD_TOO_MANY));
	if (b->out->installs)
		keep_rom_ports(&s);
	if (!claim_all(b, &s))
		return (false);
	open_ports(b, &s);
	drop_kept(b, &s.ports, s.listeners);
	found = listen_to_all(b, s.listeners, s.ports.count);
	if (found) {
		gather(b, &s);
		found = choose(b, &s, &chosen);
	}
	if (found)
		take(b, &s, chosen);
	close_ports(b, &s);
	return (found);
}

bool
board_find(board_t *b)
{
	const board_outcome_t *const o = b->out;

	const bool found = find_attached(b);

	b->host->keep(b->host->context, found ? b->chosen->place : NULL);
	if (!found)
		return ((o->end == BOARD_NONE || o->end == BOARD_NOT_FIT) &&
		    is_for_watch(o) && find_watch(b));
	/* Without --board the person has it from the list. */
	if (o->which != NULL && o->held_count > 0)
		b->host->leaves(b->host->context, o);
	return (true);
}

/* ---- the confirmation ------------------------------------------------------------ */

/* Whether the board gave that name when it was found, if it gave one. */
static bool
is_name_heard(const board_t *b, const char *name)
{
	const char *const heard = b->chosen->identity.board.untrusted;
	const size_t length = strlen(name);

	if (b->chosen->kind != BOARD_KIND_NAMED)
		return (true);
	if (strncmp(heard, name, length) != 0)
		return (false);
	/* The flash of a firmware for two boards has the words of both names. */
	return (heard[length] == '\0' || (!b->serial && heard[length] == ' '));
}

bool
board_is_confirmed(const board_t *b, const smlm_slot_identity_t *identity)
{
	const char *const name = identity->board.untrusted;

#ifdef SMLM_BOARD_SEED_ANY_NAME
	/* Seeded fault: whatever board answers is the chosen one. */
	return (true);
#endif
	/* USB checks what it carries, and a reset can bring another board. */
	if (!b->serial || b->where.bridge->leaves)
		return (is_name_heard(b, name));
	switch (b->choice) {
	case BOARD_BY_PLACE:
		return (true);
	case BOARD_BY_NAME:
		return (has_part(name, b->out->which));
	case BOARD_BY_LIST:
		return (is_name_heard(b, name));
	}
	return (false);
}
