/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Words to a stream (file_sink.h). */

#include "file_sink.h"

static void
write_to(void *context, const char *bytes, size_t count)
{
	(void)fwrite(bytes, 1, count, context);
}

sink_t
file_sink(FILE *stream)
{
	return ((sink_t){ .take = write_to, .context = stream });
}

void
put_untrusted(FILE *stream, untrusted_text_t text)
{
	sink_untrusted(file_sink(stream), text);
}
