# Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
#
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# samples_input_seeds.rb SOURCE OUT NAME
#
# Writes the driver of a microphone with the fault NAME to OUT, for the test that must
# fail over it.

require_relative "seeded_source"

SEEDS = {
  # The latest run's loudness for the loudest's.
  "latest" => { "if (!input->is_measured || square > input->loudest)" => "if (square > 0)" },
  # The loudest of all time, which an answer does not end.
  "answered_again" => { "input->is_measured = false;\n\tinput->refused = !is_measured;" => "input->refused = !is_measured;" },
  # The level at which the hardware rests taken for a sound.
  "middle_heard" => { "(uint64_t)(sum * sum)" => "(uint64_t)(sum * 0)" },
  # What a supply that comes up sounds like, told as a noise.
  "unsettled" => { "input->settling = input->source->settling_runs;" => "" },
  # A holder that ends and leaves the microphone on.
  "left_on" => { "rest(input);\n\tinput->lent = false;" => "input->lent = false;" },
  # A rest that leaves what was heard for the next one.
  "kept" => { "input->listens = false;\n\tinput->is_measured = false;" => "input->listens = false;" },
  "untold" => { "input->refused = false;\n\t\tsmlm_device_ready(input->ready);" => "input->refused = false;" },
  "always_told" => { "if (input->refused) {" => "{" },
  "told_for_another" => { "forget(input);\n\tinput->refused = false;" => "forget(input);" },
  "begun_again" => { "if (input->listens)\n\t\treturn;\n\tinput->settling" => "input->settling" },
  # An end that stops the hardware alone, and leaves the figure for the next start to drop.
  "left_figure" => { "rest(input);\n\tinput->lent = false;" => "if (input->listens)\n\t\tinput->source->stop(input);\n\tinput->listens = false;\n\tinput->lent = false;",
                     "input->listens = true;" => "input->listens = true;\n\tinput->is_measured = false;" },
  "loudness_unlocked" => { "const uint32_t before = input->source->lock();\n\tconst bool" => "const uint32_t before = 0;\n\tconst bool" },
  "unlocked" => { "before = input->source->lock();\n\tif (what" => "before = 0;\n\tif (what" },
}.freeze

SeededSource.write(SEEDS, ARGV)
