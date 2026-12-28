# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require "tmpdir"
require_relative "nrf54l15_ready_suite"

# The reading of the ready-made firmware's console by its board suite, and that a case
# goes by the board's report where smlm says that all is well.
class TestNrf54l15ReadySuite < Minitest::Test
  EMPTY = ["smlmicro 00000002 0.1 nRF54L15-PDK", "none", "silent", "end"].freeze

  # A board that says the same whatever is done to it.
  Stubborn = Data.define(:report, :seconds) do
    def initialize(report:, seconds: 1.0) = super
    def smlm(*) = Nrf54l15Ready::Run.new("Running.", true, seconds)
    def restart = nil
    def reset_by_pin = nil
  end

  def test_reports_are_whole
    lines = ["none", "end", "", *EMPTY, "", "result 0 1 00000002 0.1 nRF54L15-PDK", "none", "", *EMPTY, "", "smlmicro 0"]
    assert_equal [EMPTY, EMPTY], Nrf54l15Ready.reports(lines)
    count = "count 0000000000000000"
    assert_equal [EMPTY], Nrf54l15Ready.reports([*EMPTY.first(2), count.sub(" ", " #{format('%08x', Zlib.crc32(count))} "), *EMPTY.drop(2)])
  end

  def test_what_brought_the_load_mode
    assert_equal "watchdog", Nrf54l15Ready.brought_by("loader 52b4a13c 00000000 watchdog 00000002 0.1 nRF54L15-PDK")
    assert_nil Nrf54l15Ready.brought_by("expects b48cc974 dad91cc5 00001e00")
  end

  def suite_of(report, images, **board) = Nrf54l15Ready::Suite.new(Stubborn.new(report:, **board), { images:, logs: images, loads: 1 })

  def test_a_case_goes_by_the_report
    Dir.mktmpdir do |images|
      %w[blink nothing lamp].each { File.write(File.join(images, "pdk_#{_1}.img"), _1) }
      present = ["result 0 1 00000002 0.1 nRF54L15-PDK", "present #{Digest::SHA256.hexdigest('blink')}", "app running 00000000", "end"]
      assert suite_of(present, images).five_runs
      { EMPTY => "the report names another program", present - ["app running 00000000"] => "the program was not admitted",
        ["smlmicro 00000002 0.1 KB2040", *present.drop(1)] => "the report names another board" }.each do |report, why|
        assert_equal why, assert_raises(Nrf54l15Ready::Failed) { suite_of(report, images).five_runs }.message
      end
      assert_equal "the slot is not empty", assert_raises(Nrf54l15Ready::Failed) { suite_of(present, images).stopped }.message
      assert_equal "the board did not start again", assert_raises(Nrf54l15Ready::Failed) { suite_of(present, images).resets }.message
    end
  end

  def test_a_load_that_was_begun_again_is_late
    Dir.mktmpdir do |images|
      File.write(File.join(images, "sized_1000.img"), "blink")
      present = ["result 0 1 00000002 0.1 nRF54L15-PDK", "present #{Digest::SHA256.hexdigest('blink')}", "app running 00000000", "end"]
      failed = assert_raises(Nrf54l15Ready::Failed) { suite_of(present, images, seconds: 3.1).whole_loads }
      assert_equal "1 of 1 loads of 1000 characters took longer than 2.5 s", failed.message
    end
  end
end
