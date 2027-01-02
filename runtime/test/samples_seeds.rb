# Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
#
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# samples_seeds.rb SOURCE OUT NAME
#
# Writes the driver of sound with the fault NAME to OUT, for the test that must
# fail over it.

require_relative "seeded_source"

SEEDS = {
  # A run handed to the hardware again, which has it still.
  "run_repeated" => { "o->next_run = (o->next_run + 1) % SMLM_SAMPLES_RUNS;" => "" },
  # A sound that begins and ends at once, at whatever level it has.
  "no_fade" => { "if (goal - o->level > SMLM_SAMPLES_FADE_STEP)" => "if (made < SMLM_SAMPLES_RUN)\n\t\t\tbreak;\n\t\tif (goal > o->level)" },
  # A cut that puts the output at rest at once.
  "cut_to_rest" => { "\tcount_anew(o);\n\tleave_sound(o);" => "\tcount_anew(o);\n\to->level = 0;" },
  # The sound behind a cut taken for the one before it, with no way between them.
  "cut_goes_on" => { "\tcount_anew(o);\n\tleave_sound(o);" => "\tcount_anew(o);" },
  # A cut that takes the hardware's runs back before their reports.
  "cut_frees_runs" => { "\tcount_anew(o);\n\tleave_sound(o);" => "\tcount_anew(o);\n\to->playing = 0;\n\tleave_sound(o);" },
  # A cut that begins the room anew, under a block that is lent.
  "cut_moves_the_loan" => { "o->first = (o->first + o->accepted) % SMLM_SAMPLES_BLOCKS;\n" => "o->first = 0;\n" },
  # A cut that says it was done, while the last holder's sound goes on.
  "cut_through" => { "answer(o, o->ended,\n\t    SMLM_KINDS_ERROR_Samples_output_cut_Busy)" => "0" },
  # A short block played to its room's end, with what an earlier sound left there.
  "stale_samples" => { "(uint16_t)samples;" => "SMLM_SAMPLES_BLOCK;\n\t\t(void)samples;" },
  # A lent block that is lent again.
  "lent_twice" => { "const bool busy = o->lent || o->ended ||" => "const bool busy = o->ended ||" },
  # An end whose finish is a cut, and one whose cut is a finish.
  "finish_cuts" => { "if (end == SMLM_KINDS_END_Samples_output_cut)" => "if (end > 0)" },
  "cut_finishes" => { "if (end == SMLM_KINDS_END_Samples_output_cut)" => "if (end == 0)" },
  # An end that is over for the next holder before it is carried out.
  "end_at_once" => { "o->ended = o->playing > 0;" => "o->ended = false;" },
  # An end that waits for a report where nothing plays.
  "end_unplayed_waits" => { "o->ended = o->playing > 0;" => "o->ended = true;" },
  # A sound that is over with its last sample accepted into a run.
  "over_early" => { "o->playing > 0,\n\t    SMLM_KINDS_ERROR" => "o->accepted > 0,\n\t    SMLM_KINDS_ERROR" },
  # Hardware that stops right behind the way to rest.
  "no_zeros_behind" => { "(o->accepted > 0 || o->owes_rest))" => "(o->accepted > 0 || o->level != o->port->rest))" },
  # A way that ends in the middle, whatever the port says of its rest.
  "rest_in_the_middle" => { "made = fade(o, levels, made, o->port->rest);" => "made = fade(o, levels, made, 0);" },
  # An amplifier that wakes in the sound, at the first one or behind every stop.
  "no_zeros_before" => { "o->silent = o->port->silent_runs;" => "o->silent = 0;" },
  # Hardware that stopped by itself, before a report and before a close, taken for one that plays on.
  "stop_unnoticed" => { "if (o->port->stopped(o))\n" => "if (o->playing == 0)\n" },
  "close_on_a_stop" => { "if (o->port->stopped(o))\n" => "if (o->playing == 0)\n" },
  # A place that the driver writes when the port has forgotten it.
  "touched_last" => { "\t\to->ended = false;\n\t\ttell(o);\n\t\tport->stop(o);" => "\t\tport->stop(o);\n\t\to->ended = false;\n\t\ttell(o);" },
  # One run at a time, so that the output waits for the handler between two.
  "one_run" => { "while (o->playing < SMLM_SAMPLES_RUNS &&" => "while (o->playing < 1 &&" },
  # A program that was refused and never hears of it, and one that always does.
  "untold" => { "o->refused = false;\n\tsmlm_device_ready(o->ready);" => "o->refused = false;" },
  "always_told" => { "if (!o->refused)\n\t\treturn;\n" => "" },
  # A start and a cut that another context can come between.
  "unlocked" => {
    "const uint32_t before = o->port->lock();\n\n\to->lent = false;\n\tif (samples > 0) {" =>
      "const uint32_t before = 0;\n\n\to->lent = false;\n\tif (samples > 0) {"
  },
  "cut_unlocked" => { "const uint32_t before = o->port->lock();\n\tconst uint64_t status = answer(o, o->ended," => "const uint32_t before = 0;\n\tconst uint64_t status = answer(o, o->ended," },
  # Speech that is played in half its time, with each sample twice, or with no way to it.
  "speech_hurried" => { "accept(o, 2 * decode(o, block, count), true);" => "accept(o, decode(o, block, count), true);" },
  "speech_in_steps" => { "return (held(smlm_half_band_middle(spoken, 1) / SMLM_HALF_BAND_PARTS));" => "return (held(spoken[SMLM_HALF_BAND_LEVELS / 2]));" },
  "speech_at_once" => { "softened(o, speech_level(spoken, samples, o->used)) :" => "speech_level(spoken, samples, o->used) * 0 + o->level :" },
  "speech_goes_on" => { "\tif (!is_speech)\n\t\tend_speech(o);\n" => "" },
  # The denser codec: a recording that goes on over a cut, over samples or over bytes that are
  # no block, and one that begins with each block.
  "dense_over_a_cut" => { "\to->speaks = false;\n\tcount_anew(o);" => "\tcount_anew(o);" },
  "dense_over_samples" => { "\to->speaks = false;\n\taccept(o, count, false);" => "\taccept(o, count, false);" },
  "dense_over_nothing" => { "o->speaks = smlm_speech_gsm_samples(size) != 0;" => "o->speaks = o->speaks || smlm_speech_gsm_samples(size) != 0;",
                            "if (!o->speaks) {" => "if (smlm_speech_gsm_samples(size) == 0) {" },
  "dense_alone" => { "if (!goes_on)" => "(void)goes_on;" },
  # Levels of the second frame over the samples of the first.
  "dense_overwritten" => { "&block->levels[count / 2]" => "&block->levels[count / 4]" },
  "gap_unseen" => { "\t\tend_gap(o);\n\t\ttop_up(o);" => "\t\ttop_up(o);" },
  "gap_kept" => { "\to->gaps = 0;\n" => "" },
  "gap_passed_on" => { "\t\tif (o->ended)\n\t\t\tcount_anew(o);\n" => "" },
  # Speech as loud as it was made, over a loudspeaker that does not bear it.
  "never_softer" => { "return (level - level * o->port->softer / 256);" => "(void)o;\n\treturn (level);" },
  # A way that ends above the first level of softer speech.
  "way_too_high" => { "\t    softened(o, speech_level(spoken, samples, o->used)) :" => "\t    speech_level(spoken, samples, o->used) :" },
  # A block of speech taken for samples.
  "speech_as_samples" => { "o->is_speech[next_block(o)] = is_speech;" => "o->is_speech[next_block(o)] = false;\n\t\t(void)is_speech;" },
}.freeze

SeededSource.write(SEEDS, ARGV)
