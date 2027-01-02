# Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
#
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# speech_gsm_seeds.rb SOURCE OUT NAME
#
# Writes the denser codec of recorded speech with the fault NAME to OUT, for the test that
# must fail over it.

require_relative "seeded_source"

SEEDS = {
  # The last lag left out of the search.
  "lag_left_out" => { "l <= LONGEST_LAG; l++" => "l < LONGEST_LAG; l++" },
  # A frame filtered with its own ratios from its first sample on.
  "ratios_at_once" => { "return ((last >> 2) + (now >> 2) + (last >> 1));" => "return (now);" },
  # A level beyond the scale that comes in at its other end.
  "scale_left" => { "if (value > INT16_MAX)\n\t\treturn (INT16_MAX);" => "" },
  # A stranger's lag taken for the nearest that is one, and not for the one before.
  "lag_moved" => { "if (coded->lag >= SHORTEST_LAG && coded->lag <= LONGEST_LAG)\n\t\tdecoder->lag = coded->lag;" =>
                     "decoder->lag = coded->lag < SHORTEST_LAG ? SHORTEST_LAG : coded->lag > LONGEST_LAG ? LONGEST_LAG : coded->lag;" },
  # A first lag that is another than the standard's.
  "first_lag_longest" => { ".lag = SHORTEST_LAG" => ".lag = LONGEST_LAG" },
  # A residual beyond the scale that comes in at its other end.
  "residual_wraps" => { "*to = held(*to +" => "*to = (int16_t)(*to +" },
  # The second frame over the first one's last bits.
  "half_byte_lost" => { "(uint8_t)(at % 8 == 0 ? value : *to | value)" => "(uint8_t)value" },
  # A last frame that is silent behind its samples.
  "end_unfilled" => { "samples[i] = samples[count - 1];" => "samples[i] = 0;" },
  # A count that no frame has, taken as it came.
  "count_taken" => { "count > FRAME ||" => "false ||" },
  # A block of any length taken for one frame.
  "length_taken" => { "size == SMLM_SPEECH_GSM_FRAME_BYTES ? FRAME : 0" => "FRAME" }
}.freeze

SeededSource.write(SEEDS, ARGV)
