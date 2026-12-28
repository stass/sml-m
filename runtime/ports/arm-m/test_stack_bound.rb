# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require_relative "stack_bound"

# The rules of the stack bound that no firmware of a port is sure to meet, since the
# linker's order decides whether it does.
class TestStackBound < Minitest::Test
  # An image that holds one table of words, by a name.
  Image = Data.define(:name, :table) do
    def fetch_symbol(wanted) = wanted == name ? name : raise(ArgumentError, wanted)
    def words(_symbol) = table
  end

  RESET = 0x20002000
  FAULT = 0x20002100
  FIRST = 0x20001000
  SECOND = 0x20002200

  def levels(stack_top)
    entries = StackBound::Entries.new(stack_top:, reset: RESET, exceptions: [FAULT], lines: [FIRST, SECOND, nil, FAULT])
    StackBound.levels(Image.new(name: "priorities", table: [[64, 64, 0, 64].pack("C*").unpack1("V")]), entries, "priorities")
  end

  def test_handlers_of_one_priority_share_a_level
    assert_equal [[FIRST, SECOND]], levels(0x20001800)
  end

  # Code that is copied to RAM can begin where the stack ends.
  def test_a_handler_at_the_top_of_the_stack_is_a_handler
    assert_equal [[FIRST, SECOND]], levels(FIRST)
  end

  Code = Data.define(:name, :start, :finish)

  # A switch over a table of branches, which the compiler takes where it did not
  # shorten the table to offsets.
  SWITCH = {
    0x102 => ["adr.w", "r0, #20"],
    0x106 => ["add.w", "r2, r0, r1, lsl #2"],
    0x10a => ["movs", "r0, #0x4"],
    0x10c => ["mov", "pc, r2"],
    0x118 => ["b.w", "0x120 <f+0x20> @ imm = #0x4"],
    0x11c => ["b.w", "0x122 <f+0x22> @ imm = #0x2"],
    0x120 => ["nop", ""],
    0x122 => ["bx", "lr"]
  }.freeze

  # The ways through a register out of SWITCH, with the instructions at the
  # addresses of changed as given there.
  def ways(changed = {})
    instructions = SWITCH.merge(changed).map { |at, (mnemonic, operands)| StackBound::Instruction.new(address: at, mnemonic:, operands:) }
    function = Code.new(name: "f", start: 0x100, finish: 0x124)
    StackBound::Thumb.reading(function, instructions, ->(_) { function }, derive: false, armv6m: false).register
  end

  def test_a_switch_over_a_table_of_branches_stays_in_its_function
    assert_empty ways
  end

  def test_a_jump_by_no_table_of_branches_is_a_computed_goto
    assert_equal [:goto], ways(0x102 => ["ldr", "r0, [pc, #0x14]"])
    assert_equal [:goto], ways(0x106 => ["ldr.w", "r2, [r0, r1, lsl #2]"])
    assert_equal [:goto], ways(0x10a => ["mov", "r2, r5"])
    assert_equal [:goto], ways(0x10a => ["bl", "0x100 <f> @ imm = #-0xe"])
    assert_equal [:goto], ways(0x118 => ["nop", ""])
    assert_equal [:goto], ways(0x10a => ["pop", "{r1, r2, r3}"])
    assert_equal [:goto], ways(0x10a => ["ldm", "r4!, {r1-r4}"])
    assert_equal [:goto], ways(0x10a => ["ldrd", "r3, r2, [r4]"])
  end
end
