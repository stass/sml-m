# frozen_string_literal: true

# SPDX-License-Identifier: BSD-2-Clause
#
# The parts of the drivers' row (driver_code.rb) from links as their maps would have them:
# where shared code lies, what is in no part, the script that places them, and the links
# that are refused.

require "minitest/autorun"
require_relative "driver_code"

class TestDriverCode < Minitest::Test
  # What refers to what, in every link that has both.
  REFERS = { "begin" => %w[run], "run" => %w[pin], "a" => %w[turn], "b" => %w[turn], "irq_a" => %w[a turn] }.freeze

  def link(inputs, kinds, refers = REFERS)
    all = inputs + ["begin"]
    DriverCode::Link.new(inputs: inputs.to_set, kinds:, refers: all.to_h { [_1, refers.fetch(_1, []).to_set & all] })
  end

  # A pin alone; then a part on a bus; then one on another bus, with the turn of the first.
  # The start's stand-in for the interrupt of each bus goes with the driver's coming.
  LINKS = [[%w[run pin stand_in_a stand_in_b], { 0 => 9 }], [%w[run pin turn a irq_a stand_in_b], { 0 => 9, 32 => 2 }],
           [%w[run pin turn a irq_a b irq_b], { 0 => 9, 32 => 2, 64 => 1 }]].freeze

  def links(refers = REFERS) = LINKS.map { |inputs, kinds| link(inputs, kinds, refers) }

  def refused(links) = assert_raises(StackBound::Error) { DriverCode.parts(links) }.message

  def test_shared_code_lies_nearest_the_end
    assert_equal [[%w[a irq_a turn], [32]], [%w[b irq_b], [64]]], DriverCode.parts(links).map { [_1.inputs.sort, _1.kinds] }
  end

  def test_code_that_another_part_of_the_firmware_reaches_is_in_no_part
    reached = links.map { _1.with(inputs: _1.inputs | ["turn"], refers: { "turn" => Set.new }.merge(_1.refers)) }
    assert_equal %w[a irq_a], DriverCode.parts(reached).first.inputs.sort
  end

  def test_the_first_part_is_the_last_of_the_row
    parts = DriverCode.parts(links)
    assert_equal <<~ROW, DriverCode.row(parts)
      smlm_rp2_driver_part_2 = .;
      b
      irq_b
      . = ALIGN(8);
      smlm_rp2_driver_part_1 = .;
      a
      irq_a
      turn
      . = ALIGN(8);
    ROW
    assert_equal <<~TABLE, DriverCode.table(parts)
      LONG(smlm_kinds_table + 32) LONG(smlm_rp2_driver_part_1)
      LONG(smlm_kinds_table + 64) LONG(smlm_rp2_driver_part_2)
    TABLE
  end

  # As where a driver stands in for a weak function that every program calls.
  def test_a_function_that_every_program_has_may_not_reach_a_part
    assert_match(/\Areaches_row: run is there .* part has irq_a/, refused(links(REFERS.merge("run" => %w[irq_a]))))
    assert_match(/\Areaches_row: begin is there .* part has b/, refused(links(REFERS.merge("begin" => %w[b]))))
    assert_match(/\Areaches_row: a is there .* part has b/, refused(links(REFERS.merge("a" => %w[b]))))
  end

  def test_each_link_adds_a_kind_and_no_entry_of_another
    assert_match(/\Aone_more_kind/, refused(links.reverse))
    first, second, third = links
    assert_match(/\Aone_more_kind/, refused([first, second, third.with(kinds: { 0 => 9, 32 => 3, 64 => 1 })]))
  end
end
