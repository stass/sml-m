#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# The judgments of the slowest load's board cases, over reports written here.

require "minitest/autorun"
require "tempfile"
require_relative "rp2040_load_suite"
require_relative "rp2040_slot_header"

class TestRp2040LoadSuite < Minitest::Test
  L = Rp2040Load
  IMAGE = "the image"
  REPORT = ["present #{Digest::SHA256.hexdigest(IMAGE)}", "app running 00000000", Rp2040Ready::LIVE, "end"].freeze

  def cases(board = "pico")
    Tempfile.create("image") do |file|
      File.binwrite(file.path, IMAGE)
      L.cases(L::BOARDS.fetch(board), AppSlot.new(SLOT_HEADER), file.path)
    end
  end

  def wrong(kase, board, lines, sent_for: 2)
    witness = Rp2040Host::Witness.new(starts: 1, progress: 0, sent_for:, value: 0)
    kase.expect.call(lines && ["smlmicro 00000002 0.1-dev #{board}", *lines], witness)
  end

  def test_each_load_ends_in_the_report_of_its_board
    loads = cases.first(3)
    assert_equal ["ready_pico", nil, nil], loads.map(&:firmware)
    loads.each do |load|
      assert_nil wrong(load, "Raspberry Pi Pico W", REPORT)
      assert_nil wrong(load, "Raspberry Pi Pico", REPORT)
      assert_match(/no whole report/, wrong(load, "KB2040", REPORT))
      assert_match(/no whole report/, wrong(load, "Raspberry Pi Pico W", nil))
      assert_match(/it says/, wrong(load, "Raspberry Pi Pico W", [REPORT[0], "refused memory", "end"]))
    end
    assert_nil wrong(cases("kb2040").first, "KB2040", REPORT)
  end

  # The shorter period counts as seen only by a watchdog that ran out, not by a fault.
  def test_the_shorter_period_ends_in_the_loader
    seeded = cases[3, 2]
    assert_equal ["ready_pico_seed_short_period", nil], seeded.map(&:firmware)
    seeded.each do |kase|
      assert kase.alone
      assert_nil wrong(kase, "", nil, sent_for: 1)
      refute_nil wrong(kase, "", nil, sent_for: 2)
      refute_nil wrong(kase, "", nil, sent_for: nil)
    end
    command, said, succeeds = seeded.last.smlm
    refute succeeds
    assert_equal "run", command.first
    assert_match said, "The board went back to its loader instead of starting. If no button was held, SML/M itself failed: please report it.\n"
  end
end
