/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The radio over macOS's Bluetooth framework (central.h). */

#include <CoreFoundation/CoreFoundation.h>
#include <objc/message.h>
#include <objc/runtime.h>

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "central.h"
#include "smlm_slot.h"

/* The framework's numbers of a radio's states, and of a write without an answer. */
enum {
	STATE_UNSUPPORTED = 2,
	STATE_UNAUTHORIZED = 3,
	STATE_OFF = 4,
	STATE_ON = 5,
	WRITE_WITH_ANSWER = 0,
	WRITE_WITHOUT_ANSWER = 1,
};

/*
 * All that this program has: the link, smlm's side, and the framework's objects,
 * service, to_host and to_board being the identifiers of the console's parts.
 */
static struct {
	watch_link_t	 link;
	int		 to;
	void		 (*end)(watch_end_t end);
	id		 manager;
	id		 delegate;
	id		 service;
	id		 to_host;
	id		 to_board;
	id		 peer;
	/* The characteristic of the present link that takes bytes, held, or nil. */
	id		 taker;
} central;

static int64_t
now_ms(void)
{
	struct timespec t;

	(void)clock_gettime(CLOCK_MONOTONIC, &t);
	return ((int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

/* ---- calls of a method, by the shape of its arguments ----------------------- */

static id
get(id of, const char *name)
{
	return (((id (*)(id, SEL))objc_msgSend)(of, sel_registerName(name)));
}

static void
call(id of, const char *name, id a)
{
	((void (*)(id, SEL, id))objc_msgSend)(of, sel_registerName(name), a);
}

static void
call_two(id of, const char *name, id a, id b)
{
	((void (*)(id, SEL, id, id))objc_msgSend)(of, sel_registerName(name), a,
	    b);
}

static bool
is_equal(id a, id b)
{
	return (((BOOL (*)(id, SEL, id))objc_msgSend)(a,
	    sel_registerName("isEqual:"), b));
}

/* ---- the identifiers -------------------------------------------------------- */

/* The framework's identifier of the 32 digits, which it takes with four hyphens. */
static id
identifier(const char *digits)
{
	char text[37];
	CFStringRef string;
	size_t at = 0;
	id out;

	for (size_t i = 0; digits[i] != '\0' && at < sizeof(text) - 1; i++) {
		if (i == 8 || i == 12 || i == 16 || i == 20)
			text[at++] = '-';
		text[at++] = digits[i];
	}
	text[at] = '\0';
	string = CFStringCreateWithCString(NULL, text, kCFStringEncodingASCII);
	out = ((id (*)(id, SEL, id))objc_msgSend)((id)objc_getClass("CBUUID"),
	    sel_registerName("UUIDWithString:"), (id)string);
	out = get(out, "retain");
	CFRelease(string);
	return (out);
}

/* The one of the objects, services or characteristics, that has it, or nil. */
static id
with_identifier(id objects, id wanted)
{
	const CFArrayRef array = (CFArrayRef)objects;
	const CFIndex count = array != NULL ? CFArrayGetCount(array) : 0;

	for (CFIndex i = 0; i < count; i++) {
		const id object = (id)CFArrayGetValueAtIndex(array, i);

		if (is_equal(get(object, "UUID"), wanted))
			return (object);
	}
	return (nil);
}

static CFArrayRef
array_of(id *objects, CFIndex count)
{
	return (CFArrayCreate(NULL, (const void **)objects, count,
	    &kCFTypeArrayCallBacks));
}

/* ---- what the link has the radio do ------------------------------------------- */

static void
scan(void *context)
{
	const CFArrayRef services = array_of(&central.service, 1);

	(void)context;
	call_two(central.manager, "scanForPeripheralsWithServices:options:",
	    (id)services, nil);
	CFRelease(services);
}

static void
connect(void *context, void *peer)
{
	(void)context;
	central.peer = peer;
	(void)get(central.manager, "stopScan");
	call_two(central.manager, "connectPeripheral:options:", central.peer, nil);
}

static void
write_to_board(void *context, const uint8_t *bytes, size_t count)
{
	const CFDataRef data = CFDataCreate(NULL, bytes, (CFIndex)count);

	(void)context;
	((void (*)(id, SEL, id, id, long))objc_msgSend)(central.peer,
	    sel_registerName("writeValue:forCharacteristic:type:"), (id)data,
	    central.taker, WRITE_WITH_ANSWER);
	CFRelease(data);
}

/* smlm reads all the time; where it is gone, its end is told by its side. */
static void
tell(void *context, const uint8_t *bytes, size_t count)
{
	(void)context;
	while (count > 0) {
		const ssize_t wrote = write(central.to, bytes, count);

		if (wrote == -1 && errno == EINTR)
			continue;
		if (wrote <= 0)
			return;
		bytes += wrote;
		count -= (size_t)wrote;
	}
}

/* Has the link end, whose end is told as any other's. */
static void
part(id peer)
{
	call(central.manager, "cancelPeripheralConnection:", peer);
}

static void
end(void *context, watch_end_t why)
{
	(void)context;
	if (central.peer != nil)
		part(central.peer);
	central.end(why);
}

/* A peer can take a characteristic back at any time, so it is held. */
static void
hold_taker(id taker)
{
	id const before = central.taker;

	central.taker = taker == nil ? nil : get(taker, "retain");
	if (before != nil)
		(void)get(before, "release");
}

/* ---- what the framework tells ---------------------------------------------------- */

static void
did_update_state(id self, SEL name, id manager)
{
	(void)self;
	(void)name;
	switch (((long (*)(id, SEL))objc_msgSend)(manager,
	    sel_registerName("state"))) {
	case STATE_ON:
		watch_link_radio(&central.link, WATCH_RADIO_ON, now_ms());
		break;
	case STATE_OFF:
	case STATE_UNSUPPORTED:
		watch_link_radio(&central.link, WATCH_RADIO_OFF, now_ms());
		break;
	case STATE_UNAUTHORIZED:
		watch_link_radio(&central.link, WATCH_RADIO_REFUSED, now_ms());
		break;
	default:
		watch_link_radio(&central.link, WATCH_RADIO_UNKNOWN, now_ms());
		break;
	}
}

/* The framework has one object for a peer, for as long as somebody holds it. */
static void
did_discover(id self, SEL name, id manager, id peer, id said, id strength)
{
	(void)self;
	(void)name;
	(void)manager;
	(void)said;
	(void)strength;
	watch_link_found(&central.link, get(peer, "retain"), now_ms());
}

static void
did_connect(id self, SEL name, id manager, id peer)
{
	const CFArrayRef services = array_of(&central.service, 1);

	(void)name;
	(void)manager;
	hold_taker(nil);
	call(peer, "setDelegate:", self);
	call(peer, "discoverServices:", (id)services);
	CFRelease(services);
}

static void
did_part(id self, SEL name, id manager, id peer, id error)
{
	(void)self;
	(void)name;
	(void)manager;
	(void)peer;
	(void)error;
	hold_taker(nil);
	watch_link_lost(&central.link, now_ms());
}

static void
did_discover_services(id self, SEL name, id peer, id error)
{
	CFArrayRef wanted;
	id service;

	(void)self;
	(void)name;
	if (error != nil) {
		part(peer);
		return;
	}
	service = with_identifier(get(peer, "services"), central.service);
	if (service == nil) {
		watch_link_unserved(&central.link);
		return;
	}
	wanted = array_of((id[]){ central.to_host, central.to_board }, 2);
	call_two(peer, "discoverCharacteristics:forService:", (id)wanted, service);
	CFRelease(wanted);
}

static void
did_discover_characteristics(id self, SEL name, id peer, id service, id error)
{
	id teller;

	(void)self;
	(void)name;
	if (error != nil) {
		part(peer);
		return;
	}
	teller = with_identifier(get(service, "characteristics"), central.to_host);
	if (teller == nil) {
		watch_link_unserved(&central.link);
		return;
	}
	hold_taker(with_identifier(get(service, "characteristics"),
	    central.to_board));
	((void (*)(id, SEL, BOOL, id))objc_msgSend)(peer,
	    sel_registerName("setNotifyValue:forCharacteristic:"), YES, teller);
}

/* A write is no longer than a packet, whose bound is that of one without answer. */
static void
did_subscribe(id self, SEL name, id peer, id characteristic, id error)
{
	size_t room = 0;

	(void)self;
	(void)name;
	(void)characteristic;
	if (error != nil) {
		part(peer);
		return;
	}
	if (central.taker != nil)
		room = ((unsigned long (*)(id, SEL, long))objc_msgSend)(peer,
		    sel_registerName("maximumWriteValueLengthForType:"),
		    WRITE_WITHOUT_ANSWER);
	watch_link_ready(&central.link, room);
}

static void
did_say(id self, SEL name, id peer, id characteristic, id error)
{
	CFDataRef value;

	(void)self;
	(void)name;
	(void)peer;
	value = (CFDataRef)get(characteristic, "value");
	if (error == nil && value != NULL)
		watch_link_said(&central.link, CFDataGetBytePtr(value),
		    (size_t)CFDataGetLength(value));
}

static void
did_write(id self, SEL name, id peer, id characteristic, id error)
{
	(void)self;
	(void)name;
	(void)peer;
	(void)characteristic;
	watch_link_written(&central.link, error == nil);
}

/* ---- the methods ------------------------------------------------------------------ */

#define	MANAGER	"CBCentralManagerDelegate"
#define	PEER	"CBPeripheralDelegate"

const central_method_t	central_answers[] = {
	{ MANAGER, "centralManagerDidUpdateState:", "v@:@",
	    (IMP)did_update_state },
	{ MANAGER, "centralManager:didDiscoverPeripheral:advertisementData:RSSI:",
	    "v@:@@@@", (IMP)did_discover },
	{ MANAGER, "centralManager:didConnectPeripheral:", "v@:@@",
	    (IMP)did_connect },
	{ MANAGER, "centralManager:didFailToConnectPeripheral:error:", "v@:@@@",
	    (IMP)did_part },
	{ MANAGER, "centralManager:didDisconnectPeripheral:error:", "v@:@@@",
	    (IMP)did_part },
	{ PEER, "peripheral:didDiscoverServices:", "v@:@@",
	    (IMP)did_discover_services },
	{ PEER, "peripheral:didDiscoverCharacteristicsForService:error:",
	    "v@:@@@", (IMP)did_discover_characteristics },
	{ PEER, "peripheral:didUpdateNotificationStateForCharacteristic:error:",
	    "v@:@@@", (IMP)did_subscribe },
	{ PEER, "peripheral:didUpdateValueForCharacteristic:error:", "v@:@@@",
	    (IMP)did_say },
	{ PEER, "peripheral:didWriteValueForCharacteristic:error:", "v@:@@@",
	    (IMP)did_write },
	{ .name = NULL },
};

const central_method_t	central_calls[] = {
	{ .of = "CBCentralManager", .name = "initWithDelegate:queue:" },
	{ .of = "CBCentralManager", .name = "state" },
	{ .of = "CBCentralManager",
	    .name = "scanForPeripheralsWithServices:options:" },
	{ .of = "CBCentralManager", .name = "stopScan" },
	{ .of = "CBCentralManager", .name = "connectPeripheral:options:" },
	{ .of = "CBCentralManager", .name = "cancelPeripheralConnection:" },
	{ .of = "CBPeripheral", .name = "setDelegate:" },
	{ .of = "CBPeripheral", .name = "discoverServices:" },
	{ .of = "CBPeripheral", .name = "services" },
	{ .of = "CBPeripheral", .name = "discoverCharacteristics:forService:" },
	{ .of = "CBPeripheral", .name = "setNotifyValue:forCharacteristic:" },
	{ .of = "CBPeripheral", .name = "maximumWriteValueLengthForType:" },
	{ .of = "CBPeripheral", .name = "writeValue:forCharacteristic:type:" },
	{ .of = "CBService", .name = "characteristics" },
	{ .of = "CBCharacteristic", .name = "value" },
	{ .of = "CBAttribute", .name = "UUID" },
	{ .name = NULL },
};

static id
make_delegate(void)
{
	const Class made = objc_allocateClassPair(objc_getClass("NSObject"),
	    "SmlmWatch", 0);

	for (const central_method_t *m = central_answers; m->name != NULL; m++)
		(void)class_addMethod(made, sel_registerName(m->name), m->code,
		    m->types);
	objc_registerClassPair(made);
	return (class_createInstance(made, 0));
}

void
central_begin(int to, void (*over)(watch_end_t end))
{
	static const watch_radio_t radio = { .scan = scan, .connect = connect,
	    .write = write_to_board, .tell = tell, .end = end };
	const id manager = get((id)objc_getClass("CBCentralManager"), "alloc");

	central.to = to;
	central.end = over;
	central.service = identifier(SMLM_SLOT_CONSOLE_SERVICE);
	central.to_host = identifier(SMLM_SLOT_CONSOLE_TO_HOST);
	central.to_board = identifier(SMLM_SLOT_CONSOLE_TO_BOARD);
	central.delegate = make_delegate();
	watch_link_begin(&central.link, &radio, now_ms());
	/* With no queue named, the framework calls on the main one. */
	central.manager = ((id (*)(id, SEL, id, id))objc_msgSend)(manager,
	    sel_registerName("initWithDelegate:queue:"), central.delegate, nil);
}

void
central_input(const uint8_t *bytes, size_t count)
{
	watch_link_input(&central.link, bytes, count);
}

void
central_tick(void)
{
	watch_link_tick(&central.link, now_ms());
}
