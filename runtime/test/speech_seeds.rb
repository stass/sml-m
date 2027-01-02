# Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
#
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# speech_seeds.rb SOURCE OUT NAME
#
# Writes the codec of recorded speech with the fault NAME to OUT, for the test
# that must fail over it.

require_relative "seeded_source"

SEEDS = {
  # A reach that is rounded once and not in each of its parts, as some players do.
  "rounded_once" => { "int32_t reach = size >> 3;" => "int32_t reach = ((int32_t)(2 * (code & LOW) + 1) * size) >> 3;",
                      "? size : 0;" => "? 0 : 0;", "? size >> 1 : 0;" => "? 0 : 0;", "? size >> 2 : 0;" => "? 0 : 0;" },
  # The later code of a byte in its low half.
  "halves_swapped" => { "(uint8_t)(early | late << 4);" => "(uint8_t)(early << 4 | late);",
                        "follow(place, block[at] & 0xfu);" => "follow(place, block[at] >> 4u);",
                        "follow(place, block[at] >> 4);" => "follow(place, block[at] & 0xfu);" },
  # Every block coded from the smallest step on.
  "step_forgotten" => { "place->sample = samples[0];" => "place->sample = samples[0];\n\tplace->step = 0;" },
  # A player that goes on by the step it had.
  "head_step_unread" => { "place->step = (uint8_t)held(block[SMLM_SPEECH_HEAD_STEP], 0,\n\t    SMLM_SPEECH_LAST_STEP);" => "" },
  # A step beyond the table taken for the first one.
  "step_beyond_begins" => { "held(block[SMLM_SPEECH_HEAD_STEP], 0,\n\t    SMLM_SPEECH_LAST_STEP)" =>
                              "(block[2] > SMLM_SPEECH_LAST_STEP ? 0 : block[2])" },
  # A stranger's block of more samples than there is room for.
  "longer_taken" => { " || size > SMLM_SPEECH_BLOCK_BYTES ||" => " ||" },
  # A count that no block has, taken as it came.
  "count_taken" => { "count == 0 || count > SMLM_SPEECH_BLOCK_SAMPLES" => "count == 0" },
  # A last block that ends within a group.
  "group_unfinished" => { "|| at % SMLM_SPEECH_GROUP_BYTES != 0;" => ";" },
  # A sample beyond the scale that comes in at its other end.
  "scale_left" => { "(int16_t)held(place->sample +" => "(int16_t)(place->sample +", "reach), INT16_MIN, INT16_MAX);" => "reach));" }
}.freeze

SeededSource.write(SEEDS, ARGV)
