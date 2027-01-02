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
  "another_rested" => { "if (timed.pin != pin)\n\t\treturn;\n" => "" },
  "clock_left_on" => { "\t\tnrf_rtc_task_trigger(counter, NRF_RTC_TASK_STOP);\n" => "" },
  # The watcher's own beginning taken for the pad's edge.
  "told_by_the_watcher" => { "\tnrf_gpiote_event_clear(watchers, nrf_gpiote_in_event_get(watcher));\n" => "" },
  # A start that the stop before it may undo.
  "always_ready" => { "!edge_came() || k_cycle_get_32() - timed.since - steps > BEHIND" => "steps + 1 > 0" },
}.freeze

SeededSource.write(SEEDS, ARGV)
