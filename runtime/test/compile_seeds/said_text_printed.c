/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A program's text, as a board's line gave it, printed past the tools' escaping
 * funnel: whole with SMLM_WHOLE_TEXT, else by its bytes.  Neither compiles; with
 * SMLM_FUNNEL the text goes the way that there is, and that does.
 */

#include <stdio.h>

#include "slot_report.h"
#include "untrusted_text.h"

void	show(FILE *to, const smlm_slot_said_t *said);

void
show(FILE *to, const smlm_slot_said_t *said)
{
#if defined(SMLM_FUNNEL)
	put_untrusted(to, (untrusted_text_t){
	    (const char *)said->text.untrusted, said->text.count });
#elif defined(SMLM_WHOLE_TEXT)
	fputs(said->text, to);
#else
	fputs(said->text.untrusted, to);
#endif
}
