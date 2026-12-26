# Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
#
# SPDX-License-Identifier: BSD-2-Clause
#
# frozen_string_literal: true

# Runs the test of the Zephyr port's ready-made firmware, and its seeds, of which
# each fails at the check that it is there for.
#
#   ruby test_ready.rb DIRECTORY BLINK NOTHING LAMP ARENA_BYTES

require "minitest/autorun"
require "open3"

PROGRAMS, *ARGUMENTS = ARGV.shift(5)

class TestReady < Minitest::Test
  def run_firmware(name) = Open3.capture2e(File.join(PROGRAMS, name), *ARGUMENTS)

  def assert_refused(name, check)
    text, status = run_firmware(name)
    assert_equal 1, status.exitstatus, text
    assert_match(/^line \d+: #{Regexp.escape(check)}$/, text)
  end

  def test_firmware
    text, status = run_firmware("zephyr_ready")
    assert status.success?, text
    puts text
  end

  # An installation leaves the program of the firmware before it.
  def test_seed_not_installed = assert_refused("zephyr_ready_seed_not_installed", "world->none && world->changes == 0")

  # The firmware takes its own reset for an installation, and clears what a load wrote.
  def test_seed_no_word = assert_refused("zephyr_ready_seed_no_word", "a command without an end")
end
