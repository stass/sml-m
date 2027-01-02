# Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
#
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# microphone_seeds.rb SOURCE OUT NAME
#
# Writes the glue of the T-Deck's microphones, or the set-up of their converter, with the fault
# NAME to OUT, for the test that must fail over it.

require_relative "../../../test/seeded_source"

SEEDS = {
  # A run that the DMA may write while it is read.
  "given_early" => { "\t\tsmlm_zephyr_microphone_full(microphone.filling);\n" =>
                     "\t\tgive_run(microphone.filling);\n\t\tsmlm_zephyr_microphone_full(microphone.filling);\n" },
  # A DMA that halted, and that nobody begins anew.
  "halt_unheard" => { "|| !has_halted)" => "|| has_halted)" },
  # A tail so long that the mark of the next run is looked at half a run early.
  "long_tail" => { "TAIL_BYTES = 16 }" => "TAIL_BYTES = 128 }" },
  # A stop that leaves the DMA its runs and the unit at work.
  "runs_on" => { "\tshow_clocks(false);\n\thalt();\n" => "\tshow_clocks(false);\n" },
  # A converter that has its clocks at rest.
  "clocks_left" => { "\tshow_clocks(false);\n\thalt();\n" => "\thalt();\n" },
  # A DMA that writes into a run whatever its mark says.
  "unchecked" => { "gdma_ll_rx_enable_owner_check(dma, CHANNEL, true);" =>
                   "gdma_ll_rx_enable_owner_check(dma, CHANNEL, false);" },
  # Writes with no stop behind them, which the converter takes for one.
  "no_end" => { "\twait();\n\tset_data(true);\n\twait();\n\treturn (is_taken);" => "\treturn (is_taken);" },
  # A part that holds the data's line, which nobody clocks free.
  "held" => { "i < BITS_OF_A_BYTE &&" => "i < 0 &&" },
  # Lines that the keyboard's controller does not get back.
  "lines_kept" => { "\tsmlm_zephyr_i2c_claim(0, SMLM_TDECK_INTERNAL_DATA, SMLM_TDECK_INTERNAL_CLOCK);\n" => "" }
}.freeze

SeededSource.write(SEEDS, ARGV)
