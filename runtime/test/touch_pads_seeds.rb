# Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
#
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# touch_pads_seeds.rb SOURCE OUT NAME
#
# Writes the driver of pads that feel a finger with the fault NAME to OUT, for the test that
# must fail over it.

require_relative "seeded_source"

SEEDS = {
  # A finger wherever one look of three says so.
  "longest" => { ": shortest >= felt_from" => ": longest >= felt_from" },
  # One that is gone as soon as one look says so.
  "gone_at_once" => { "longest >= free_below" => "shortest >= free_below" },
  # An own time that stays what it was where the air grows damp.
  "never_longer" => { "touch->own++;\n" => "" },
  "told_each_look" => { "if (is_down == touch->is_down)\n\t\treturn (false);\n" => "" },
  "untold" => { "smlm_device_ready(touch->ready);\n" => "" },
  # An end that leaves the pad as its turn had it.
  "left_low" => { "asked_for[touch->turn] = NULL;\n\tsmlm_touch_rest(pin_of(touch));" => "asked_for[touch->turn] = NULL;" },
  # A next holder that is told what the one before it was.
  "remembered" => { "touch->is_down = false;\n" => "" },
  "turns_go_on" => { "if (none_is_asked_for())\n\t\tsmlm_touch_take_turns(false);" => "" },
  "begun_at_configure" => { "touch->ready = ready;\n" => "touch->ready = ready;\n\tbegin(touch);\n" },
  # A pad that goes on being timed in the next one's turn.
  "two_at_once" => { "touch->stage = SMLM_TOUCH_RESTS;\n\tsmlm_touch_rest(pin_of(touch));\n" => "touch->stage = SMLM_TOUCH_RESTS;\n" },
  "stale" => { "\t\tasked_for[turn] = NULL;\n" => "" },
  # An own time of a whole turn taken for one that is known.
  "unknown_touched" => { "touch->own = SMLM_TOUCH_TURN;" => "touch->own = SMLM_TOUCH_TURN / 2;" },
  # One limit for a finger that comes and for one that goes.
  "one_limit" => { "APART_STEPS = 2" => "APART_STEPS = 0" },
  # A pad that is not up yet taken for one that is.
  "cut_short" => { "if (!is_up && time < felt_from(touch) && time < WHOLE_TURN)\n\t\treturn (false);\n" => "(void)is_up;\n" },
  # A pad that never comes up, whose looks are ignored once its own time is long.
  "never_whole" => { " && time < WHOLE_TURN" => "" },
  # A finger that became the pad's by crossing the limits slowly.
  "crosses_slowly" => { "touch->own = (uint8_t)longest;\n\t\ttouch->longer = 0;\n\t}\n\tsmlm_device_ready" => "}\n\tsmlm_device_ready" },
  # A pad that is let go while the last one's edge is on its way.
  "not_ready" => { "if (!smlm_touch_is_ready())\n\t\t\treturn (signaled);\n" => "" },
  # One look that is enough to keep an own time for good.
  "held_down" => { "touch->longer -= touch->longer < AGAINST ? touch->longer : AGAINST;" => "touch->longer = 0;" },
  "left_by_the_last" => { "\t\tif (asked_for[turn] != NULL)\n\t\t\tsmlm_touch_rest(smlm_touch_pins[turn]);\n" => "" },
}.freeze

SeededSource.write(SEEDS, ARGV)
