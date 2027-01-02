# Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
#
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# touch_seeds.rb SOURCE OUT NAME
#
# Writes the glue of pads that feel a finger with the fault NAME to OUT, for the test that
# must fail over it.

require_relative "../../../test/seeded_source"

SEEDS = {
  # A wire that is on while the watcher gets its pad, and stops the counter for no edge.
  "wired_early" => { "\ttimed.pin = pin;\n" => "\ttimed.pin = pin;\n\tnrfx_gppi_conn_enable(wire);\n" },
  # A pad that is high at once, whose edge comes before the counter starts.
  "high_unseen" => { "timed.was_high = nrf_gpio_pin_read(pin) != 0;" => "timed.was_high = false;" },
  # An end of one pad that ends the time of another.
  "another_rested" => { "if (smlm_rise_is_of(pin))" => "if (true)" },
  "clock_left_on" => { "\t\t\tsmlm_rise_stop();\n" => "\t\t\t(void)0;\n" },
  # The watcher's own beginning taken for the pad's edge.
  "told_by_the_watcher" => { "\tnrf_gpiote_event_clear(watchers, nrf_gpiote_in_event_get(watcher));\n" => "" },
  # A start that the stop before it may undo.
  "always_ready" => { "return (smlm_rise_is_settled());" => "return (true);" },
  # A row in bright light that is high before the counter runs.
  "row_let_go_first" => { "\tsmlm_rise_count();\n\tk_busy_wait(TASK_US);\n" => "\tsmlm_rise_count();\n" },
  # Light that starts the counter beside the stop of a pad before it.
  "started_at_once" => { "\tk_busy_wait(TASK_US);\n\tsmlm_rise_count();\n" => "\tsmlm_rise_count();\n" },
  # A pad that feels a finger and takes the timer from light.
  "row_cut_short" => { "if (smlm_rise_is_free()) {" => "if (true) {" },
  # The end of the pads that feel a finger, which stops the counter of light.
  "counter_stopped" => { "\t\tif (smlm_rise_is_free())\n" => "" },
  # A level that is never asked for, and keeps the timer from every pad.
  "never_given_back" => { "\tlook_at_light();\n\treturn (!light.has_timer" => "\treturn (!light.has_timer" },
  # The time of the one who asks in the place of the row's own.
  "late_is_dark" => { "light.time = is_up && steps" => "steps = k_cycle_get_32() - timed.since;\n\tlight.time = is_up && steps" },
  # A row that a handler finds half let go of, or half given up.
  "begun_unlocked" => { "\tkey = irq_lock();\n\tsmlm_rise_begin(pin);" => "\tsmlm_rise_begin(pin);" },
  "forgotten_unlocked" => { "\tconst unsigned int key = irq_lock();\n\n\tif (light.has_timer)" => "\tconst unsigned int key = 0;\n\n\tif (light.has_timer)" },
  # An answer that is given twice.
  "kept_level" => { "\t\tgive_back();\n\tlight.is_known = false;\n" => "\t\tgive_back();\n" },
}.freeze

SeededSource.write(SEEDS, ARGV)
