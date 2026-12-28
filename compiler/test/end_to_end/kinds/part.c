/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of a kind with pads: a pad's row names the kind of an output pin and
 * the end that the pad is left at, that of a pad which is read the kind of an input
 * pin and the pull as well, that of a pad which a line may leave out says so, a
 * number's row none of them, and the engine takes the table.
 */

#include <stdio.h>

#include "smlm_kind_Part_device.h"
#include "smlm_kind_Pin_input.h"
#include "smlm_kind_Pin_output.h"
#include "smlm_kinds.h"

#define	REQUIRE(condition) do {						\
	if (!(condition)) {						\
		fprintf(stderr, "part.c:%d: %s\n", __LINE__, #condition); \
		return (1);						\
	}								\
} while (0)

int
main(void)
{
	const smlm_kind_t *part = &smlm_kinds_table[SMLM_KINDS_KIND_Part_device];
	const smlm_parameter_t *select =
	    &part->parameters[SMLM_KINDS_PARAMETER_Part_device_select];
	const smlm_parameter_t *echo =
	    &part->parameters[SMLM_KINDS_PARAMETER_Part_device_echo];
	const smlm_parameter_t *trigger =
	    &part->parameters[SMLM_KINDS_PARAMETER_Part_device_trigger];
	const smlm_parameter_t *mode =
	    &part->parameters[SMLM_KINDS_PARAMETER_Part_device_mode];
	const smlm_config_t cfg = { .apps = 1, .kinds = smlm_kinds_table,
	    .kind_count = SMLM_KINDS_COUNT };
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };

	REQUIRE(select->sort == SMLM_SORT_PAD && select->identity == 1);
	REQUIRE(select->least == 0 && select->greatest == UINT32_MAX);
	REQUIRE(SMLM_KINDS_GREATEST_Part_device_select == UINT32_MAX);
	REQUIRE(select->pad == &smlm_kinds_table[SMLM_KINDS_KIND_Pin_output]);
	REQUIRE(select->pad_end == SMLM_KINDS_END_Pin_output_high);
	REQUIRE(select->input == NULL && select->pull == 0);
	REQUIRE(echo->sort == SMLM_SORT_PAD && echo->identity == 0);
	REQUIRE(echo->pad == &smlm_kinds_table[SMLM_KINDS_KIND_Pin_output]);
	REQUIRE(echo->pad_end == SMLM_KINDS_END_Pin_output_low);
	REQUIRE(echo->input == &smlm_kinds_table[SMLM_KINDS_KIND_Pin_input]);
	REQUIRE(echo->pull == SMLM_KINDS_WORD_Pin_input_pull_up);
	REQUIRE(select->optional == 0 && echo->optional == 0);
	REQUIRE(trigger->sort == SMLM_SORT_PAD && trigger->optional == 1);
	REQUIRE(trigger->input == NULL && trigger->pull == 0);
	REQUIRE(mode->sort == SMLM_SORT_NUMBER && mode->pad == NULL &&
	    mode->pad_end == 0 && mode->input == NULL && mode->pull == 0 &&
	    mode->optional == 0);
	REQUIRE(smlm_size_arenas(&arena, 1, &cfg) == SMLM_OK);
	return (0);
}
