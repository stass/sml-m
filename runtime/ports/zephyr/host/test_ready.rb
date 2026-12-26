# Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
#
# SPDX-License-Identifier: BSD-2-Clause
#
# frozen_string_literal: true

# Runs the test of the Zephyr port's ready-made firmware, and its seeds, of which
# each fails at the check that it is there for.
#
#   ruby test_ready.rb DIRECTORY ARENA_BYTES BLINK NOTHING LAMP BLINK NOTHING LAMP
#
# The first three images are the nRF52840 Dongle's, and the others the nRF54L15-PDK's.

require "minitest/autorun"
require "open3"

PROGRAMS, ARENA_BYTES, *IMAGES = ARGV.shift(8)
DONGLE, PDK = IMAGES.each_slice(3).to_a

class TestReady < Minitest::Test
  def run_firmware(name, images = DONGLE) = Open3.capture2e(File.join(PROGRAMS, name), *images, ARENA_BYTES)

  def assert_refused(name, check)
    text, status = run_firmware(name)
    assert_equal 1, status.exitstatus, text
    assert_match(/^line \d+: #{Regexp.escape(check)}$/, text)
  end

  def assert_passes(name, images)
    text, status = run_firmware(name, images)
    assert status.success?, text
    puts text
  end

  def test_dongle = assert_passes("zephyr_ready", DONGLE)
  def test_pdk = assert_passes("zephyr_ready_nrf54l15", PDK)

  # An installation leaves the program of the firmware before it.
  def test_seed_not_installed = assert_refused("zephyr_ready_seed_not_installed", "world->none && world->changes == 0")

  # The firmware takes its own reset for an installation, and clears what a load wrote.
  def test_seed_no_word = assert_refused("zephyr_ready_seed_no_word", "a command without an end")
end
