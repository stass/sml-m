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
  Stubborn = Data.define(:report, :seconds, :draws) do
    def initialize(report:, seconds: 1.0, draws: []) = super
    def smlm(*) = Nrf54l15Ready::Run.new("Running.", true, seconds)
    def restart = nil
    def reset_by_pin = nil
    # What each start says it drew, the last of draws again and again.
    def hear(_seconds) = yield(["smlmicro 00000002 0.1 nRF54L15-PDK", TestNrf54l15ReadySuite.said("drew #{draws.size > 1 ? draws.shift : draws.first}")])
  end

  def self.said(text)
    line = "text 0000000000000000 00000000 =#{text}"
    line.sub(" ", " #{format('%08x', Zlib.crc32(line))} ")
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
      File.write(File.join(images, "built_sized_1000.img"), "blink")
      present = ["result 0 1 00000002 0.1 nRF54L15-PDK", "present #{Digest::SHA256.hexdigest('blink')}", "app running 00000000", "end"]
      failed = assert_raises(Nrf54l15Ready::Failed) { suite_of(present, images, seconds: 3.1).whole_loads }
      assert_equal "1 of 1 loads of 1000 characters took longer than 2.5 s", failed.message
    end
  end

  def test_a_draw_ahead_of_the_starts_first_report_is_an_earlier_ones
    said = ->(n) { TestNrf54l15ReadySuite.said("drew #{n}") }
    assert_equal "2", Nrf54l15Ready.drawn([said.(1), EMPTY.first, said.(2)])
    assert_nil Nrf54l15Ready.drawn([said.(1), "result 0 1 00000002 0.1 nRF54L15-PDK", said.(1)])
  end

  # A board whose program advertises, and which only the reset named starts again.
  class Resets
    def initialize(works, digest)
      @works = works
      @digest = digest
    end

    def smlm(*)
      @opening = "result 0 1 00000002 0.1"
      Nrf54l15Ready::Run.new("Running.", true, 1.0)
    end

    def restart = reset(:restart)
    def reset_by_pin = reset(:reset_by_pin)
    def report = ["#{@opening} nRF54L15-PDK", "present #{@digest}", "app running 00000000", "started 0000 00000000", "advertises", "end"]
    def hear(_seconds) = yield(report)

    private

    def reset(how) = @works.include?(how) && @opening = "smlmicro 00000002 0.1"
  end

  def test_each_reset_on_air_has_to_start_the_board
    Dir.mktmpdir do |images|
      File.write(File.join(images, "pdk_lamp.img"), "lamp")
      outcome = lambda do |works|
        board = Resets.new(works, Digest::SHA256.hexdigest("lamp"))
        assert_raises(Nrf54l15Ready::Failed) { Nrf54l15Ready::Suite.new(board, { images:, logs: images, loads: 1 }).resets_on_air }.message
      end
      assert_equal "the board did not start again", outcome.([:reset_by_pin])
      assert_equal "the board did not start again", outcome.([:restart])
      # With both it goes on to its stop, whose report here has a program.
      assert_equal "the slot is not empty", outcome.(%i[restart reset_by_pin])
    end
  end

  def test_starts_that_all_draw_alike_are_refused
    Dir.mktmpdir do |images|
      File.write(File.join(images, "built_draws.img"), "draws")
      present = ["result 0 1 00000002 0.1 nRF54L15-PDK", "present #{Digest::SHA256.hexdigest('draws')}", "app running 00000000", "end"]
      failed = assert_raises(Nrf54l15Ready::Failed) { suite_of(present, images, draws: [7]).chance }
      assert_equal "each of 10 starts drew 7", failed.message
      # Two draws differ, so the case goes on to its stop, whose report here has a program.
      failed = assert_raises(Nrf54l15Ready::Failed) { suite_of(present, images, draws: [7, 8]).chance }
      assert_equal "the slot is not empty", failed.message
      assert_equal "no draw was heard", assert_raises(Nrf54l15Ready::Failed) { suite_of(present, images, draws: ["none"]).chance }.message
    end
  end
end
