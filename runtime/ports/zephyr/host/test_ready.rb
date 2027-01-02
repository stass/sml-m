# Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
#
# SPDX-License-Identifier: BSD-2-Clause
#
# frozen_string_literal: true

# Runs the test of the Zephyr port's ready-made firmware, and its seeds, of which
# each fails at the check that it is there for.
#
#   ruby test_ready.rb DIRECTORY BLINK NOTHING LAMP ARENA_BYTES BLINK NOTHING LAMP ARENA_BYTES \
#       BLINK NOTHING LAMP ARENA_BYTES BLINK NOTHING ARENA_BYTES
#
# Three images for each board, of which the last has a phone's lamp, and the bytes of its
# arena: the nRF52840 Dongle's, the nRF54L15-PDK's and the micro:bit V2's; and two for
# the Bangle.js 2 with its own.  Each board is also given the first image of another one,
# whose LED it has not.

require "minitest/autorun"
require "open3"

PROGRAMS, *BOARDS = ARGV.shift(16)
DONGLE, PDK, MICROBIT, BANGLEJS2 = BOARDS.each_slice(4).to_a

class TestReady < Minitest::Test
  def run_firmware(name, board = DONGLE)
    other = board == DONGLE ? MICROBIT : DONGLE
    Open3.capture2e(File.join(PROGRAMS, name), *board, other.first)
  end

  def assert_refused(name, check, images = DONGLE)
    text, status = run_firmware(name, images)
    assert_equal 1, status.exitstatus, text
    assert_match(/^line \d+: #{Regexp.escape(check)}$/, text)
  end

  def assert_passes(name, board)
    text, status = run_firmware(name, board)
    assert status.success?, text
    puts text
  end

  def test_dongle = assert_passes("zephyr_ready", DONGLE)
  def test_pdk = assert_passes("zephyr_ready_nrf54l15", PDK)
  def test_microbit = assert_passes("zephyr_ready_microbit", MICROBIT)

  # On a console that sees no opening the report is said again.
  def test_seed_no_repeat = assert_refused("zephyr_ready_seed_no_repeat", "world->reports == REPORTS_HEARD", MICROBIT)

  # The Bangle.js 2's, whose own program is here the blink example.
  def run_watch(name) = Open3.capture2e(File.join(PROGRAMS, name), *BANGLEJS2)

  def test_watch
    text, status = run_watch("zephyr_watch")
    assert status.success?, text
  end

  # A whole program that no load put there for this start is run.
  def test_seed_unmarked_slot
    text, status = run_watch("zephyr_watch_seed_unmarked_slot")
    refute status.success?
    assert_includes text, 'FAIL test_starts: line'
    assert_includes text, 'runs_its_own() && "a whole program without the mark"'
  end

  # An installation leaves the program of the firmware before it.
  def test_seed_not_installed = assert_refused("zephyr_ready_seed_not_installed", "world->none && world->changes == 0")

  # The firmware takes its own reset for an installation, and clears what a load wrote.
  def test_seed_no_word = assert_refused("zephyr_ready_seed_no_word", "a command without an end")
end
