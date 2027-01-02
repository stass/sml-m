# Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
#
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# speaker_seeds.rb SOURCE OUT NAME
#
# Writes a chip's glue of a speaker, or the speaker's driver or player over it, with the
# fault NAME to OUT, for the test that must fail over it.

require_relative "../../../test/seeded_source"

SEEDS = {
  # Marks that stand behind a report: a late handler's runs are played again and again.
  "marks_stand" => { "\t\tring[i2s.first][BODY].dw0.owner = DMA_DESCRIPTOR_BUFFER_OWNER_CPU;\n" => "" },
  # A ring of no more runs than the hardware is given, whose first is still marked behind the last.
  "no_spare" => { "RUNS = SMLM_ZEPHYR_I2S_RUNS + 1" => "RUNS = SMLM_ZEPHYR_I2S_RUNS" },
  # A tail so long that the mark of the run behind a beginning is looked at before it is there.
  "long_tail" => { "TAIL_BYTES = 16," => "TAIL_BYTES = 256,", "QUEUES_BYTES < BODY_BYTES" => "QUEUES_BYTES > 0",
                   "QUEUES_BYTES + TAIL_BYTES < SMLM_ZEPHYR_I2S_RUN_BYTES" => "BODY_BYTES > 0" },
  # A halt that the handler does not look for, whose runs are never told of.
  "halt_unheard" => { "\tif (has_halted())\n\t\thalt();\n\telse\n\t\tcount_sent();" => "\tcount_sent();" },
  # Every run told of at the first one's end, and written while the DMA reads it.
  "all_sent" => { "\t\t\ti2s.sent = i + 1;" => "\t\t\ti2s.sent = i2s.count;" },
  # A beginning that reports nothing of the runs of before.
  "before_forgotten" => { "\ti2s.running = false;\n\ti2s.sent = i2s.count;" => "\ti2s.running = false;" },
  # A stop that leaves the DMA its runs.
  "reads_on" => { "\ti2s_ll_tx_stop(unit);\n\thalt();\n}" => "\ti2s_ll_tx_stop(unit);\n}" },
  # A stop that leaves the data's pad to the unit.
  "data_left" => { "\tsmlm_esp32s3_show(i2s.data, SIG_GPIO_OUT_IDX);\n" => "" },
  # The word clock taken away under the bit clock.
  "word_first" => { "\tsmlm_esp32s3_show(i2s.clock, SIG_GPIO_OUT_IDX);\n\tsmlm_esp32s3_show(i2s.word, SIG_GPIO_OUT_IDX);" =>
                    "\tsmlm_esp32s3_show(i2s.word, SIG_GPIO_OUT_IDX);\n\tsmlm_esp32s3_show(i2s.clock, SIG_GPIO_OUT_IDX);" },
  # An empty unit that sends its last frame over and over.
  "never_still" => { "tx_stop_en = 1;" => "tx_stop_en = 0;" },
  # A beginning over what the unit's queue still holds.
  "stale_queue" => { "\ti2s_ll_tx_reset_fifo(unit);\n" => "" },
  # A list on an nRF52 with no stop behind it, which the unit plays again and again.
  "list_again" => { "\tNRF_PWM_SHORT_SEQEND0_STOP_MASK | NRF_PWM" => "\tNRF_PWM", "\tNRF_PWM_SHORT_SEQEND1_STOP_MASK };" => "\t0 };" },
  # A list given to a unit that is about to stop, as to one that goes on.
  "end_unseen" => { "\tanew = smlm_zephyr_list_stopped();" => "\tanew = lists.given == 0;" },
  # Lists of before a beginning that nobody tells of.
  "end_forgotten" => { "(uint8_t)(lists.before + lists.given)" => "0" },
  # A stop looked at behind the ends of lists, one of which comes between the two looks.
  "stop_last" => { "\tstands = take(NRF_PWM_EVENT_STOPPED);\n" => "", "\tif (stands && lists.waits)" => "\tstands = take(NRF_PWM_EVENT_STOPPED);\n\tif (stands && lists.waits)" },
  # An end from before a beginning, taken for one of its own.
  "stale_end" => { "STOPPED);\n\tnrf_pwm_event_clear(unit, NRF_PWM_EVENT_SEQEND0);\n\tnrf_pwm_event_clear(unit, NRF_PWM_EVENT_SEQEND1);\n" => "STOPPED);\n" },
  # A value for one period.
  "one_period" => { ".repeats = PERIODS - 1" => ".repeats = PERIODS - 2" },
  # A unit that stops as its count of rounds ends.
  "rounds_end" => { " | NRF_PWM_SHORT_LOOPSDONE_SEQSTART0_MASK" => "" },
  # A level that stands for half of what it is.
  "half_scale" => { "* SMLM_ZEPHYR_LIST_COUNTS >> 16" => "* SMLM_ZEPHYR_LIST_COUNTS >> 17" },
  # A program's own full scale for the loudspeaker, up or down.
  "loud" => { "\tif (level > SMLM_ZEPHYR_SPEAKER_MOST)\n\t\tlevel = SMLM_ZEPHYR_SPEAKER_MOST;\n\telse if" => "\tif" },
  "loud_below" => { "\telse if (level < -SMLM_ZEPHYR_SPEAKER_MOST)\n\t\tlevel = -SMLM_ZEPHYR_SPEAKER_MOST;\n" => "" },
  # A port that is quiet while the DMA reads the arena.
  "quiet_at_once" => { "const bool quiet = speaker.output == NULL;" => "const bool quiet = true;" },
  # Hardware that never tells of its run, taken for hardware that works.
  "stands_unseen" => { "speaker.output != NULL && smlm_zephyr_now() - speaker.since >=" =>
                       "speaker.output == NULL && smlm_zephyr_now() - speaker.since >=" },
  # A report that wakes nobody.
  "no_doorbell" => { "\tsmlm_zephyr_doorbell_ring();\n" => "" }
}.freeze

SeededSource.write(SEEDS, ARGV)
