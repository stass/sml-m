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
end
