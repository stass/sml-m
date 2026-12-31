/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Where a project file states what its image holds of it, as smlmc writes it for the
 * tools: one line for each need, process class and size.  Every text of it is a
 * person's, untrusted, and reaches a terminal only escaped.  Freestanding.
 */

#ifndef SMLM_PLACES_H
#define SMLM_PLACES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define	PROJECT_NAME_BYTES	256

/* The memory keys of a process class. */
typedef enum project_size_key {
	PROJECT_STACK,
	PROJECT_HEAP,
	PROJECT_SCRATCH,
	PROJECT_MAILBOX,
	PROJECT_SIZES,
} project_size_key_t;

/*
 * What a program's image holds of the project file, with the line that states
 * it, or line 0 where the file does not: each need, by its number, with the name
 * of its kind, its field, the device it asks for and the value of each parameter
 * of the kind, stated or a default; and each process class, by its number, with its
 * memory, 0 bytes where the image has none of a key.  The values are texts
 * KEY=VALUE, each behind the zero byte of the one before it.
 */
typedef struct project_need {
	uint32_t	line;
	const char	*kind_untrusted;
	const char	*field_untrusted;
	const char	*asked_untrusted;
	const char	*values_untrusted;	/* the first, if any */
	size_t		 value_count;
} project_need_t;

typedef struct project_size {
	uint32_t	line;
	uint32_t	bytes;
} project_size_t;

typedef struct project_class {
	uint32_t	line;
	uint32_t	slots;
	const char	*name_untrusted;
	project_size_t	sizes[PROJECT_SIZES];
} project_class_t;

/* The names of the memory keys, as a project file writes them. */
extern const char *const	project_size_names[PROJECT_SIZES];

/*
 * A project: its name, its two files, and once it is built its places.  text, where
 * the project has it as its own, holds the words that the places point into.  It is to
 * begin all zero.
 */
typedef struct project {
	char		name_untrusted[PROJECT_NAME_BYTES];
	char		file_untrusted[PROJECT_NAME_BYTES];
	char		program_untrusted[PROJECT_NAME_BYTES];

	char		*text;
	project_need_t	*needs;
	size_t		need_count;
	project_class_t	*classes;
	size_t		class_count;
} project_t;

/*
 * Reads the places from the length bytes at text, which the project points into from
 * then on; they are cut into words in place.  needs and classes of the project are the
 * caller's room for most of each.  False when they are not places, or are more.
 */
bool	places_read(project_t *project, char *text, size_t length, size_t most);

/*
 * The value of the need's parameter of this name; false where the need has none, or one
 * that is not a number from 0 to UINT32_MAX.
 */
bool	project_value(const project_need_t *need, const char *key,
	    uint32_t *value);

/* The text of that value, or NULL where the need has none. */
const char *project_text(const project_need_t *need, const char *key);

#endif /* !SMLM_PLACES_H */
