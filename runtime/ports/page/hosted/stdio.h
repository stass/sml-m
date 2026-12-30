/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the verdict on an image takes of a C library's header of this name: how it
 * writes its words.  Nothing here calls the functions that do, so they write nowhere.
 */

#ifndef SMLM_PAGE_STDIO_H
#define	SMLM_PAGE_STDIO_H

typedef struct smlm_page_no_stream FILE;

static inline int
fputs(const char *text, FILE *stream)
{
	(void)text;
	(void)stream;
	return (0);
}

static inline int
fprintf(FILE *stream, const char *format, ...)
{
	(void)stream;
	(void)format;
	return (0);
}

#endif /* !SMLM_PAGE_STDIO_H */
