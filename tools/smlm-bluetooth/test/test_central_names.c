/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The methods that central.c calls are in this system's framework, and those that it
 * has the framework call are too, with those arguments.  The framework is loaded and
 * asked for its classes; none of them is used, so no radio is, and the system asks
 * nobody for leave.
 */

#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#include "central.h"
#include "unit.h"

#define	FRAMEWORK	"/System/Library/Frameworks/CoreBluetooth.framework/"	\
			"CoreBluetooth"

/* The types of the encoding without the offsets between them. */
static void
without_offsets(const char *types, char *out, size_t room)
{
	size_t count = 0;

	for (; *types != '\0' && count < room - 1; types++)
		if (*types < '0' || *types > '9')
			out[count++] = *types;
	out[count] = '\0';
}

static void
test_names(smlm_unit_t *unit)
{
	struct objc_method_description there;
	char types[64];

	SMLM_CHECK(unit, dlopen(FRAMEWORK, RTLD_NOW) != NULL);
	for (const central_method_t *m = central_calls; m->name != NULL; m++) {
		const Class class = objc_getClass(m->of);
		const bool known = class != Nil && class_getInstanceMethod(class,
		    sel_registerName(m->name)) != NULL;

		if (!known)
			fprintf(stderr, "%s has no %s\n", m->of, m->name);
		SMLM_CHECK(unit, known);
	}
	SMLM_CHECK(unit, class_getClassMethod(objc_getClass("CBUUID"),
	    sel_registerName("UUIDWithString:")) != NULL);
	for (const central_method_t *m = central_answers; m->name != NULL; m++) {
		Protocol *const protocol = objc_getProtocol(m->of);

		SMLM_CHECK(unit, protocol != NULL);
		there = protocol_getMethodDescription(protocol,
		    sel_registerName(m->name), NO, YES);
		if (there.name == NULL)
			there = protocol_getMethodDescription(protocol,
			    sel_registerName(m->name), YES, YES);
		SMLM_CHECK(unit, there.name != NULL);
		without_offsets(there.types, types, sizeof(types));
		if (strcmp(types, m->types) != 0)
			fprintf(stderr, "%s: %s\n", m->name, types);
		SMLM_CHECK(unit, strcmp(types, m->types) == 0);
	}
}

static const smlm_unit_case_t	cases[] = {
	SMLM_UNIT_CASE(test_names),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
