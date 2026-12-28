/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * central.c over a stand-in for the system's framework: classes of the same names,
 * made here, that note what they are told.  This program does not link the
 * framework, so no radio is used.
 */

#include <CoreFoundation/CoreFoundation.h>
#include <objc/message.h>
#include <objc/runtime.h>

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "central.h"
#include "smlm_slot.h"
#include "unit.h"

enum {
	SERVICE,
	TO_HOST,
	TO_BOARD,
	IDENTIFIERS,
};

static struct {
	/* What was told, a word for each call. */
	char		 told[1024];
	id		 manager;
	id		 delegate;
	long		 state;
	/* The identifiers that were made, by what of the console they are. */
	id		 identifiers[IDENTIFIERS];
	id		 peer;
	id		 service;
	id		 characteristics[IDENTIFIERS];
	bool		 takes_bytes;
	CFDataRef	 value;
	int		 held;
	int		 ends;
	watch_end_t	 end;
} model;

static void
note(const char *word)
{
	const size_t used = strlen(model.told);

	(void)snprintf(model.told + used, sizeof(model.told) - used, "%s ", word);
}

/* What was told since the last look is this. */
static bool
was_told(const char *words)
{
	const bool same = strcmp(model.told, words) == 0;

	if (!same)
		fprintf(stderr, "told: %s\n", model.told);
	model.told[0] = '\0';
	return (same);
}

/* The array holds the identifiers of these, and no more. */
static bool
is_of(id array, const int *of, CFIndex count)
{
	if (CFArrayGetCount((CFArrayRef)array) != count)
		return (false);
	for (CFIndex i = 0; i < count; i++)
		if (CFArrayGetValueAtIndex((CFArrayRef)array, i) !=
		    (const void *)model.identifiers[of[i]])
			return (false);
	return (true);
}

/* ---- the stand-in's methods -------------------------------------------------- */

static id
make(const char *name)
{
	return (class_createInstance(objc_getClass(name), 0));
}

static id
identifier_of(id self, SEL name, id string)
{
	static const char *const texts[IDENTIFIERS] = {
		"d31f1672-5e9d-48be-aff0-f1310bc9c494",
		"e4ce624a-4f4d-426a-8632-762efbd317a0",
		"9d502939-c057-4a81-a52b-83e3d839336d",
	};
	char text[64] = "";

	(void)self;
	(void)name;
	(void)CFStringGetCString((CFStringRef)string, text, sizeof(text),
	    kCFStringEncodingASCII);
	for (int i = 0; i < IDENTIFIERS; i++)
		if (strcmp(text, texts[i]) == 0) {
			model.identifiers[i] = make("CBUUID");
			return (model.identifiers[i]);
		}
	note(text);
	return (make("CBUUID"));
}

static id
init(id self, SEL name, id delegate, id queue)
{
	(void)name;
	model.manager = self;
	model.delegate = delegate;
	note(queue == nil ? "init" : "init-queue");
	return (self);
}

static long
state(id self, SEL name)
{
	(void)self;
	(void)name;
	return (model.state);
}

static void
scan(id self, SEL name, id services, id options)
{
	(void)self;
	(void)name;
	note(is_of(services, (const int[]){ SERVICE }, 1) && options == nil ?
	    "scan" : "scan-other");
}

static void
stop_scan(id self, SEL name)
{
	(void)self;
	(void)name;
	note("stop");
}

static void
connect(id self, SEL name, id peer, id options)
{
	(void)self;
	(void)name;
	(void)options;
	note(peer == model.peer ? "connect" : "connect-other");
}

static void
cancel(id self, SEL name, id peer)
{
	(void)self;
	(void)name;
	note(peer == model.peer ? "cancel" : "cancel-other");
}

static void
set_delegate(id self, SEL name, id delegate)
{
	(void)self;
	(void)name;
	note(delegate == model.delegate ? "delegate" : "delegate-other");
}

static void
discover_services(id self, SEL name, id services)
{
	(void)self;
	(void)name;
	note(is_of(services, (const int[]){ SERVICE }, 1) ? "services" :
	    "services-other");
}

static id
array_of(id *objects, CFIndex count)
{
	return ((id)CFArrayCreate(NULL, (const void **)objects, count,
	    NULL));
}

static id
services(id self, SEL name)
{
	(void)self;
	(void)name;
	return (model.service == nil ? nil : array_of(&model.service, 1));
}

static void
discover_characteristics(id self, SEL name, id wanted, id service)
{
	(void)self;
	(void)name;
	note(service == model.service &&
	    is_of(wanted, (const int[]){ TO_HOST, TO_BOARD }, 2) ?
	    "characteristics" : "characteristics-other");
}

static id
characteristics(id self, SEL name)
{
	(void)self;
	(void)name;
	return (array_of(&model.characteristics[TO_HOST],
	    model.takes_bytes ? 2 : 1));
}

static void
subscribe(id self, SEL name, BOOL on, id characteristic)
{
	(void)self;
	(void)name;
	note(on && characteristic == model.characteristics[TO_HOST] ? "subscribe" :
	    "subscribe-other");
}

static unsigned long
longest_write(id self, SEL name, long type)
{
	(void)self;
	(void)name;
	return (type == 1 ? 6 : 512);
}

static void
write_value(id self, SEL name, id data, id characteristic, long type)
{
	char text[64];

	(void)self;
	(void)name;
	(void)snprintf(text, sizeof(text), "%s%ld:%.*s",
	    characteristic == model.characteristics[TO_BOARD] ? "write" : "other",
	    type, (int)CFDataGetLength((CFDataRef)data),
	    (const char *)CFDataGetBytePtr((CFDataRef)data));
	note(text);
}

/* The identifier of a service or a characteristic. */
static id
identity(id self, SEL name)
{
	(void)name;
	for (int i = TO_HOST; i < IDENTIFIERS; i++)
		if (self == model.characteristics[i])
			return (model.identifiers[i]);
	return (model.identifiers[SERVICE]);
}

static id
value(id self, SEL name)
{
	(void)self;
	(void)name;
	return ((id)model.value);
}

/* How often a characteristic is held, which nothing else here asks for. */
static id
retain(id self, SEL name)
{
	(void)name;
	model.held += self == model.characteristics[TO_BOARD];
	return (self);
}

static void
release(id self, SEL name)
{
	(void)name;
	model.held -= self == model.characteristics[TO_BOARD];
}

static void
make_classes(void)
{
	static const struct {
		const char	*of;
		const char	*name;
		IMP		 code;
	} methods[] = {
		{ "CBCentralManager", "initWithDelegate:queue:", (IMP)init },
		{ "CBCentralManager", "state", (IMP)state },
		{ "CBCentralManager", "scanForPeripheralsWithServices:options:",
		    (IMP)scan },
		{ "CBCentralManager", "stopScan", (IMP)stop_scan },
		{ "CBCentralManager", "connectPeripheral:options:", (IMP)connect },
		{ "CBCentralManager", "cancelPeripheralConnection:", (IMP)cancel },
		{ "CBPeripheral", "setDelegate:", (IMP)set_delegate },
		{ "CBPeripheral", "discoverServices:", (IMP)discover_services },
		{ "CBPeripheral", "services", (IMP)services },
		{ "CBPeripheral", "discoverCharacteristics:forService:",
		    (IMP)discover_characteristics },
		{ "CBPeripheral", "setNotifyValue:forCharacteristic:",
		    (IMP)subscribe },
		{ "CBPeripheral", "maximumWriteValueLengthForType:",
		    (IMP)longest_write },
		{ "CBPeripheral", "writeValue:forCharacteristic:type:",
		    (IMP)write_value },
		{ "CBAttribute", "characteristics", (IMP)characteristics },
		{ "CBAttribute", "UUID", (IMP)identity },
		{ "CBAttribute", "value", (IMP)value },
		{ "CBAttribute", "retain", (IMP)retain },
		{ "CBAttribute", "release", (IMP)release },
	};
	static const char *const names[] = { "CBUUID", "CBCentralManager",
	    "CBPeripheral", "CBAttribute" };

	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
		objc_registerClassPair(objc_allocateClassPair(
		    objc_getClass("NSObject"), names[i], 0));
	for (size_t i = 0; i < sizeof(methods) / sizeof(methods[0]); i++)
		(void)class_addMethod(objc_getClass(methods[i].of),
		    sel_registerName(methods[i].name), methods[i].code, "@@:");
	(void)class_addMethod(object_getClass((id)objc_getClass("CBUUID")),
	    sel_registerName("UUIDWithString:"), (IMP)identifier_of, "@@:@");
}

/* ---- the framework's calls ------------------------------------------------------- */

#define	TELL(name, ...)	tell_with(name, (id[4]){ __VA_ARGS__ })

/* Every method of the delegate has at most four arguments, all objects. */
static void
tell_with(const char *name, id a[4])
{
	const SEL selector = sel_registerName(name);
	id const to = model.delegate;

	if (!class_respondsToSelector(object_getClass(to), selector)) {
		note(name);
		return;
	}
	((void (*)(id, SEL, id, id, id, id))objc_msgSend)(to, selector, a[0], a[1],
	    a[2], a[3]);
}

static void
on_end(watch_end_t end)
{
	model.ends++;
	model.end = end;
}

/* From a connection to a subscription. */
static void
subscribe_all(smlm_unit_t *unit)
{
	TELL("centralManager:didConnectPeripheral:", model.manager, model.peer);
	SMLM_CHECK(unit, was_told("delegate services "));
	TELL("peripheral:didDiscoverServices:", model.peer, nil);
	SMLM_CHECK(unit, was_told("characteristics "));
	TELL("peripheral:didDiscoverCharacteristicsForService:error:", model.peer,
	    model.service, nil);
	SMLM_CHECK(unit, was_told("subscribe "));
	TELL("peripheral:didUpdateNotificationStateForCharacteristic:error:",
	    model.peer, model.characteristics[TO_HOST], nil);
}

/* The whole way: a search, a link, a load start's console, and a start after it. */
static void
test_way(smlm_unit_t *unit)
{
	const struct timespec tick = { .tv_nsec = 50000000 };
	const id error = make("CBAttribute");
	char heard[16];
	int ends[2];

	SMLM_CHECK(unit, pipe(ends) == 0);
	model.peer = make("CBPeripheral");
	model.service = make("CBAttribute");
	model.characteristics[TO_HOST] = make("CBAttribute");
	model.characteristics[TO_BOARD] = make("CBAttribute");
	model.takes_bytes = true;
	central_begin(ends[1], on_end);
	SMLM_CHECK(unit, was_told("init "));
	/* It does not know its state yet. */
	TELL("centralManagerDidUpdateState:", model.manager);
	SMLM_CHECK(unit, was_told(""));
	model.state = 5;
	TELL("centralManagerDidUpdateState:", model.manager);
	SMLM_CHECK(unit, was_told("scan "));
	TELL("centralManager:didDiscoverPeripheral:advertisementData:RSSI:",
	    model.manager, model.peer);
	for (int i = 0; i < 100 && model.told[0] == '\0'; i++) {
		(void)nanosleep(&tick, NULL);
		central_tick();
	}
	SMLM_CHECK(unit, was_told("stop connect "));
	/* A search for the services that failed ends the link, which is made anew. */
	TELL("centralManager:didConnectPeripheral:", model.manager, model.peer);
	TELL("peripheral:didDiscoverServices:", model.peer, error);
	SMLM_CHECK(unit, was_told("delegate services cancel "));
	TELL("centralManager:didDisconnectPeripheral:error:", model.manager,
	    model.peer, nil);
	central_tick();
	SMLM_CHECK(unit, was_told("stop connect "));
	TELL("centralManager:didFailToConnectPeripheral:error:", model.manager,
	    model.peer,
	    error);
	central_tick();
	SMLM_CHECK(unit, was_told("stop connect "));
	subscribe_all(unit);
	central_input((const uint8_t *)"loader 1\n", 9);
	SMLM_CHECK(unit, was_told("write0:loader ") && model.held > 0);
	TELL("peripheral:didWriteValueForCharacteristic:error:", model.peer,
	    model.characteristics[TO_BOARD], nil);
	SMLM_CHECK(unit, was_told("write0: 1\n "));
	model.value = CFDataCreate(NULL, (const uint8_t *)"expects\n", 8);
	TELL("peripheral:didUpdateValueForCharacteristic:error:", model.peer,
	    model.characteristics[TO_HOST], nil);
	SMLM_CHECK(unit, read(ends[0], heard, sizeof(heard)) == 8 &&
	    memcmp(heard, "expects\n", 8) == 0);
	/* The start after a load has the one characteristic alone. */
	TELL("centralManager:didDisconnectPeripheral:error:", model.manager,
	    model.peer,
	    error);
	central_tick();
	SMLM_CHECK(unit, was_told("stop connect "));
	model.takes_bytes = false;
	subscribe_all(unit);
	central_input((const uint8_t *)"a\n", 2);
	SMLM_CHECK(unit, was_told("") && model.ends == 0);
	/* No taker is held behind its link. */
	SMLM_CHECK_EQ(unit, model.held, 0);
	/* And any other start has no console. */
	TELL("centralManager:didDisconnectPeripheral:error:", model.manager,
	    model.peer, nil);
	central_tick();
	model.service = nil;
	TELL("centralManager:didConnectPeripheral:", model.manager, model.peer);
	TELL("peripheral:didDiscoverServices:", model.peer, nil);
	SMLM_CHECK(unit, was_told("stop connect delegate services cancel "));
	SMLM_CHECK(unit, model.ends == 1 && model.end == WATCH_END_GONE);
}

static const smlm_unit_case_t	cases[] = {
	SMLM_UNIT_CASE(test_way),
};

int
main(int argc, char **argv)
{
	make_classes();
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
