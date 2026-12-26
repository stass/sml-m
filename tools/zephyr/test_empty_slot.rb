# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require_relative "empty_slot"

# The file that installs a firmware beside an empty slot, over a slot of 64 bytes.
class TestEmptySlot < Minitest::Test
  HEADER = "#define\tSMLM_SLOT_ERASED_BYTE\t\t0xFF\n#define\tSMLM_SLOT_CHIP_HEADER_ADDRESS\t0x1FFE0\n" \
           "#define\tSMLM_SLOT_CHIP_ERASE_BYTES\t0x40\n"
  UNIT = EmptySlot::Unit.new(first: 0x1ffe0, bytes: 0x40, erased: 0xff)
  FINISH = ":00000001FF\n"

  def firmware(address) = EmptySlot.line(0, 4, [0, 1]) + EmptySlot.line(address, 0, [1, 2]) + FINISH

  def test_the_unit_is_the_formats
    assert_equal UNIT, EmptySlot.unit(HEADER, "CHIP")
    assert_match(/has no OTHER_HEADER_ADDRESS/, assert_raises(HexRange::Refused) { EmptySlot.unit(HEADER, "OTHER") }.message)
  end

  # The unit lies over a boundary of 64 KB.
  def test_the_unit_is_erased_behind_the_firmware
    text = EmptySlot.with(firmware(0xffd0), UNIT)
    assert text.start_with?(firmware(0xffd0).delete_suffix(FINISH))
    assert_equal [0x1ffd0, 0x2001f], HexRange.written(text, 0...0x20020)
    assert_equal [0x1ffe0, 0x2001f], HexRange.written(EmptySlot.records(UNIT) + FINISH, 0x1ffe0...0x20020)
    assert_equal 0x40, EmptySlot.records(UNIT).scan(/^:20....00(\h{64})/).flatten.join.scan("FF").size
  end

  def test_a_firmware_in_the_slot_is_refused
    assert_raises(HexRange::Refused) { EmptySlot.with(firmware(0xffdf), UNIT) }
  end
end
