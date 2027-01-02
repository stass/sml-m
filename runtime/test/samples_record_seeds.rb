# Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
#
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# samples_record_seeds.rb SOURCE OUT NAME
#
# Writes the driver of a microphone or the level of a voice with the fault NAME to OUT, for
# the test of recordings that must fail over it.

require_relative "seeded_source"

SEEDS = {
  # A room of one block.
  "one_block" => { "input->kept == SMLM_SAMPLES_HEARD_BLOCKS)" => "input->kept == 1)" },
  # A block that finds room again behind a loss that was not told.
  "loss_passed_over" => { "if (input->lost > 0 || input->kept" => "if (input->kept" },
  "loss_untold" => { "if (input->kept > 0 || input->lost > 0 || input->left == 0)" => "if (input->kept > 0)" },
  "end_untold" => { "input->lost > 0 || input->left == 0)" => "input->lost > 0)" },
  "drop_untold" => { "forget(input);\n\t\ttell_taker(input);" => "forget(input);" },
  "gathered_uncounted" => { "lose(input, input->gathered + count);" => "lose(input, count);" },
  "missed_untold" => { ": INT32_MAX;\n\ttell_taker(input);" => ": INT32_MAX;" },
  # A last block that is not full, left out.
  "end_dropped" => { "if (input->gathered > 0)" => "if (input->gathered == codec_of(input)->frame)" },
  "goes_on" => { "finish_work(input);\n\trest(input);" => "finish_work(input);" },
  # The denser codec: a block that is lost with its second frame, a frame's work in one piece,
  # and a recording that begins with what the one before left.
  "frame_dropped" => { "\tfinish_work(input);\n\tlose(" => "\tinput->made = 0;\n\tlose(" },
  "work_at_once" => { "PARTS_A_RUN = 2" => "PARTS_A_RUN = SMLM_SPEECH_GSM_PARTS" },
  "encoder_goes_on" => { "smlm_speech_gsm_encoder_begin(&input->speech.dense.encoder)" => "(void)0" },
  "work_goes_on" => { "\tinput->made = 0;\n\tinput->parts = 0;\n" => "" },
  "loan_lost" => { "input->kept = input->lent ? 1 : 0;" => "input->kept = 0;" },
  "left_blocks" => { "input->kept = input->lent ? 1 : 0;" => "" },
  # The level at which the hardware rests, recorded with a voice until it is known.
  "voice_middle" => { "voice->rest = heard[0] * PARTS;" => "voice->rest = heard[0] * PARTS / 2;" },
  "voice_too_loud" => { "return (room / most < loudest ? (int32_t)(room / loudest) : most);" => "return (loudest > room ? 0 : most);" },
  "voice_stays_low" => { "voice->loudest -= voice->loudest / FORGOTTEN_PART;" => "" },
  "voice_hums" => { "voice->rest += level / REST_PART;" => "" },
  # The factor of the run that it is measured on, which comes too late for its beginning.
  "voice_behind" => { "made = voice->levels[voice->waiting];" => "made = voice->levels[1 - voice->waiting];" },
  "voice_hisses" => { "smlm_half_band_middle(around, 2)" => "around[SMLM_HALF_BAND_LEVELS] * PARTS" },
}.freeze

SeededSource.write(SEEDS, ARGV)
