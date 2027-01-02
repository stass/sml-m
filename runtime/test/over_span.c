/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The engine on a memory that answers no read for a while, as a flash does while the chip
 * erases or writes it.  This file stands between a suite and the functions of the engine
 * that may look at an image: it has their names, and calls the engine's own by others.  An
 * image that is loaded is copied to pages of this file's, which refuse every read but
 * within those functions.  So whatever else a suite calls between two runs, and whatever
 * its programs were at, is shown to read no image.
 *
 * The seed runs the engine while the memory refuses.
 */

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "smlmicro.h"

/* More than the images of a suite take together. */
#define	PAGES_BYTES	((size_t)1 << 30)

smlm_err	smlm_engine_own_load(smlm_engine_t *e, const smlm_image_t *image,
		    const smlm_policy_t *policy, smlm_app_id_t *out);
smlm_result_t	smlm_engine_own_run(smlm_engine_t *e, uint32_t fuel,
		    uint64_t deadline);
bool		smlm_engine_own_health_device(const smlm_engine_t *e,
		    smlm_app_id_t app, uint32_t device,
		    smlm_device_health_t *out);
size_t		smlm_engine_own_snapshot(const smlm_engine_t *e, void *buffer,
		    size_t bytes);

static uint8_t *pages;		/* or null before the first image */
static size_t used;

static void
fail(const char *what)
{
	perror(what);
	exit(2);
}

/* Only what a handler may call: the process ends with the sentence. */
static void
refused(int signal)
{
	static const char said[] =
	    "an image was read while an operation was out\n";

	(void)signal;
	(void)!write(STDOUT_FILENO, said, sizeof(said) - 1);
	_exit(1);
}

static void
begin(void)
{
	struct sigaction action = { .sa_handler = refused };

	pages = mmap(NULL, PAGES_BYTES, PROT_READ | PROT_WRITE,
	    MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
	if (pages == MAP_FAILED)
		fail("mmap");
	/* What a page that refuses a read raises is the one or the other. */
	if (sigaction(SIGSEGV, &action, NULL) != 0 ||
	    sigaction(SIGBUS, &action, NULL) != 0)
		fail("sigaction");
}

/* The copy lies as the image does against a boundary of 64 bytes, and a page behind it. */
static const void *
copy_of(const smlm_image_t *image)
{
	const size_t page = (size_t)getpagesize();
	const size_t begins = used + (uintptr_t)image->bytes % 64;
	const size_t ends = (begins + image->size + page - 1) / page * page;

	if (ends > PAGES_BYTES) {
		fputs("the images of the suite do not fit\n", stderr);
		exit(2);
	}
	memcpy(pages + begins, image->bytes, image->size);
	used = ends;
	return (pages + begins);
}

static void
answer_reads(bool answers)
{
	if (used != 0 && mprotect(pages, used,
	    answers ? PROT_READ | PROT_WRITE : PROT_NONE) != 0)
		fail("mprotect");
}

smlm_err
smlm_load(smlm_engine_t *e, const smlm_image_t *image,
    const smlm_policy_t *policy, smlm_app_id_t *out)
{
	smlm_image_t lent = *image;
	smlm_err err;

	if (pages == NULL)
		begin();
	answer_reads(true);
	if (image->bytes != NULL)
		lent.bytes = copy_of(image);
	err = smlm_engine_own_load(e, &lent, policy, out);
	answer_reads(false);
	return (err);
}

smlm_result_t
smlm_run(smlm_engine_t *e, uint32_t fuel, uint64_t deadline)
{
	smlm_result_t result;

#ifndef SMLM_OVER_SPAN_SEED_RUN_INSIDE
	/* Left out by a seeded fault: the engine is called while the operation is out. */
	answer_reads(true);
#endif
	result = smlm_engine_own_run(e, fuel, deadline);
	answer_reads(false);
	return (result);
}

/* The names of a device are the image's. */
bool
smlm_health_device(const smlm_engine_t *e, smlm_app_id_t app, uint32_t device,
    smlm_device_health_t *out)
{
	bool there;

	answer_reads(true);
	there = smlm_engine_own_health_device(e, app, device, out);
	answer_reads(false);
	return (there);
}

size_t
smlm_snapshot(const smlm_engine_t *e, void *buffer, size_t bytes)
{
	size_t size;

	answer_reads(true);
	size = smlm_engine_own_snapshot(e, buffer, bytes);
	answer_reads(false);
	return (size);
}
