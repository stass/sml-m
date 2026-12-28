# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# hub75_seeds.rb SOURCE OUT NAME
#
# Writes the driver of a HUB75 panel with the fault NAME to OUT, for the test that
# must fail over it.

require_relative "seeded_source"

SEEDS = {
  # A new list that still leads to the frame that the program gets.
  "left_open" => { "smlm_hub75_block_link(&frame->list, &frame->list);\n" => "\n" },
  # The old list pointed at the new one while that still leads back.
  "stores_exchanged" => {
    "smlm_hub75_block_link(&frame->list, &frame->list);\n" => "\n",
    "smlm_hub75_block_link(&shown_frame(panel)->list, &frame->list);" =>
      "smlm_hub75_block_link(&shown_frame(panel)->list, &frame->list);\n\t" \
      "smlm_hub75_block_link(&frame->list, &frame->list);"
  },
  # The proof taken from the first end after a show.
  "first_end" => { "if (end == SMLM_HUB75_END_IN)" => "if (atomic_load(&panel->generator->out) != NULL)" },
  # Two lines that carry each other's colors.
  "exchanged" => {
    "16 >> plane & 1) * SMLM_HUB75_GREEN" => "8 >> plane & 1) * SMLM_HUB75_GREEN",
    "8 >> plane & 1) * SMLM_HUB75_BLUE" => "16 >> plane & 1) * SMLM_HUB75_BLUE"
  },
  "copied_twice" => {
    "memcpy(shown->words, drawn_frame(panel)->words, sizeof(shown->words));" =>
      "for (int i = 0; i < 2; i++)\n\t\tmemcpy(shown->words, drawn_frame(panel)->words, sizeof(shown->words));"
  },
  # An engine's end that leaves the show without a proof out for ever.
  "left_out" => {
    "if (panel->generator != NULL)\n\t\tsmlm_color_led_ended(panel->generator);" => ""
  },
  # A list that stops while its rows are lit.
  "stopped_lit" => {
    "smlm_hub75_block_dark();\n\t(void)smlm_hub75_block_stop();" =>
      "(void)smlm_hub75_block_stop();\n\tsmlm_hub75_block_dark();"
  },
  # Ends that still interrupt while the panel is stopped.
  "stopped_reporting" => {
    "smlm_hub75_block_report(false);\n\tsmlm_hub75_block_dark();" => "smlm_hub75_block_dark();"
  },
  # A look that finds every list well.
  "no_look" => { "return (atomic_exchange(&panel->alive, 0) != 0);" => "return (true);" },
  "judged_at_once" => { "atomic_store(&panel->alive, 1);\n\t\tatomic_store(&panel->running, 1);" =>
    "atomic_store(&panel->running, 1);" },
  # The line given to the words while the panel holds rows of an earlier holder.
  "lit_at_once" => { "smlm_hub75_block_report(true);" => "smlm_hub75_block_report(true);\n\tsmlm_hub75_block_light();" },
  # A plane's first row lit as if it were of that plane.
  "row_of_its_plane" => { "latched = plane_at((place + SMLM_HUB75_TRANSFERS - 1) %\n\t\t    SMLM_HUB75_TRANSFERS);" => "(void)0;" }
}.freeze

SeededSource.write(SEEDS, ARGV)
