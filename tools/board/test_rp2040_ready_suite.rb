#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# The judgments of the ready-made firmware's board cases, over reports written
# here, and the bytes that the suite puts into a slot.

require "minitest/autorun"
require "tmpdir"
require_relative "rp2040_ready_suite"
require_relative "rp2040_slot_header"

class TestRp2040ReadySuite < Minitest::Test
  R = Rp2040Ready
  IDENTITY = "smlmicro 00000002 0.1-dev KB2040"

  def cases
    @cases ||= Dir.mktmpdir do |dir|
      %w[lamp spin fault crowd blink_D77_none_main numbers words event].each { File.binwrite(File.join(dir, "#{_1}.img"), "the image #{_1}") }
      R.cases(AppSlot.new(SLOT_HEADER), dir, "the file")
    end
  end

  def wrong(name, lines, changes: 0)
    witness = Rp2040Host::Witness.new(starts: 1, progress: 135_000, sent_for: nil, value: changes)
    cases.find { _1.name == name }.expect.call(lines && [IDENTITY, *lines], witness)
  end

  # The lines of a program that has stopped, with a heap that a board gave.
  def stopped(faults) = ["app stopped 000159a0", R.stopped(faults).last]

  def digest(name) = "present #{Digest::SHA256.hexdigest("the image #{name}")}"

  def test_the_header_that_a_writer_puts_there
    (at, image), (header_at, header) = AppSlot.new(SLOT_HEADER).holding("abc")
    assert_equal [0x10101000, "abc", 0x10100000, 4096], [at, image, header_at, header.bytesize]
    assert_equal ["smLt", 2, 3, Digest::SHA256.digest("abc")], header.unpack("a4VVa32")
    assert_equal "\xff".b * (4096 - 44), header[44..]
  end

  def test_a_report_is_these_lines_and_whole
    assert_nil wrong("no program", %w[none end])
    assert_match(/foreign/, wrong("no program", %w[foreign end]))
    assert_match(/no whole report/, wrong("no program", %w[none]))
    assert_match(/no whole report/, wrong("no program", nil))
  end

  def test_a_lamp_reports_and_changes_its_pin
    lines = [digest("lamp"), "app running 000159a0", R::LIVE, "end"]
    assert_nil wrong("a lamp", lines, changes: 90)
    assert_match(/changed 0 times/, wrong("a lamp", lines))
    assert_match(/it says/, wrong("a lamp", [digest("spin"), *lines[1..]], changes: 90))
  end

  def test_a_program_that_needs_the_share_ends_without_a_fault
    name = "smlm run, words in a shared heap"
    assert_nil wrong(name, [digest("words"), *stopped(0), "returned", "end"])
    refute_nil wrong(name, [digest("words"), *stopped(1), "faulted heap_limit 00000008", "end"])
  end

  def test_a_fault_has_its_name_and_a_place
    lines = [digest("fault"), *stopped(1), "faulted divide_by_zero 00000008", "end"]
    assert_nil wrong("a program that faults at every start", lines)
    assert_match(/it says/, wrong("a program that faults at every start", lines - [lines[3]]))
  end

  def test_a_missing_pin_is_answered_with_the_boards
    names = %w[D0 D7 7 A3 TX].map { "name #{_1}" }
    lines = [digest("blink_D77_none_main"), "refused request_finds_no_entry", "need 00000000", *names, "end"]
    assert_nil wrong("a pin that the board lacks", lines)
    assert_match(/it says/, wrong("a pin that the board lacks", lines - ["name D7"]))
    assert_match(/it says/, wrong("a pin that the board lacks", lines.dup.insert(4, "name D77")))
  end

  def test_the_slot_is_empty_first_and_last
    empty = [[0x10100000, "\xff".b * 4096]]
    assert_equal [empty, empty], [cases.first.slot, cases.last.slot]
  end
end
