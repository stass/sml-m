/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The locks on boards (board_lock.h). */

#define	_XOPEN_SOURCE	700
#if defined(__APPLE__)
#define	_DARWIN_C_SOURCE	/* flock */
#elif defined(__FreeBSD__)
#define	__BSD_VISIBLE	1	/* flock */
#else
#define	_DEFAULT_SOURCE		/* flock */
#endif

#include <sys/file.h>
#include <sys/stat.h>

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "board_lock.h"

#define	PATH_ROOM	900

/* Whether the place can stand in a file's name. */
static bool
is_name(const char *place)
{
	static const char fit[] = "abcdefghijklmnopqrstuvwxyz"
	    "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-";
	const size_t length = strlen(place);

	return (length > 0 && length < USB_PLACE &&
	    strspn(place, fit) == length);
}

/* The open file of the place's lock, or -1 with errno set. */
static int
open_lock(const char *home, const char *place)
{
	char path[PATH_ROOM];
	int length;

#ifdef SMLM_BOARD_SEED_ONE_LOCK
	/* Seeded fault: all the boards of a computer have one. */
	place = "any";
#endif
	length = snprintf(path, sizeof(path), "%s/" BOARD_LOCK_DIRECTORY, home);
	if (length <= 0 || (size_t)length >= sizeof(path)) {
		errno = ENAMETOOLONG;
		return (-1);
	}
	if (mkdir(path, 0700) == -1 && errno != EEXIST)
		return (-1);
	length = snprintf(path, sizeof(path), "%s/" BOARD_LOCK_DIRECTORY
	    "/board-%s", home, place);
	if (length <= 0 || (size_t)length >= sizeof(path)) {
		errno = ENAMETOOLONG;
		return (-1);
	}
	/* Without O_CLOEXEC, so a tool that outlives this program keeps it. */
	return (open(path, O_RDWR | O_CREAT | O_NOFOLLOW, 0600));
}

int
board_locks_take(board_locks_t *l, const char *home, const char *place)
{
	int error, file;

	if (!is_name(place))
		return (EINVAL);
	/* Another opening of the file would find this program's own lock. */
	for (size_t i = 0; i < l->count; i++)
		if (strcmp(l->items[i].place, place) == 0)
			return (0);
	if (l->count == BOARDS_KEPT)
		return (EMFILE);
	file = open_lock(home, place);
	if (file == -1)
		return (errno);
	if (flock(file, LOCK_EX | LOCK_NB) == -1) {
		error = errno;
		(void)close(file);
		return (error);
	}
	memcpy(l->items[l->count].place, place, strlen(place) + 1);
	l->items[l->count++].file = file;
	return (0);
}

void
board_locks_keep(board_locks_t *l, const char *place)
{
	size_t kept = 0;

	for (size_t i = 0; i < l->count; i++)
		if (place != NULL && strcmp(l->items[i].place, place) == 0)
			l->items[kept++] = l->items[i];
		else
			(void)close(l->items[i].file);
	l->count = kept;
}
