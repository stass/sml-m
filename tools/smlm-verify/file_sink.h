/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* A stream of the C library as the way of a tool's words.  Hosted C. */

#ifndef SMLM_FILE_SINK_H
#define SMLM_FILE_SINK_H

#include <stdio.h>

#include "sink.h"
#include "untrusted_text.h"

/* The sink that writes to stream. */
sink_t	file_sink(FILE *stream);

/* sink_untrusted() to stream. */
void	put_untrusted(FILE *stream, untrusted_text_t text);

#endif /* !SMLM_FILE_SINK_H */
