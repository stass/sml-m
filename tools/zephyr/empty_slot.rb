# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Makes the file that installs the ready-made firmware on a board without a loader of
# its own, from the firmware's file in Intel's HEX form:
#
#   ruby empty_slot.rb CHIP HEADER FILE OUT
#
# OUT is FILE with erased bytes over the header's unit of the app slot behind it, so a
# program that an earlier firmware was given is not started by this one. CHIP is the
# name by which HEADER, the generated header of the slot's format, has the unit's
# place and size. A firmware that writes the slot itself is refused.
require_relative "hex_range"

module EmptySlot
  LINE_BYTES = 32
  Unit = Data.define(:first, :bytes, :erased)

  module_function

  def unit(header, chip)
    numbers = header.scan(/^#define\s+SMLM_SLOT_(\w+)\s+(0x\h+|\d+)$/).to_h { |name, value| [name, Integer(value)] }
    Unit.new(*["#{chip}_HEADER_ADDRESS", "#{chip}_ERASE_BYTES", "ERASED_BYTE"].map do |name|
      numbers.fetch(name) { raise HexRange::Refused, "the slot's format has no #{name}" }
    end)
  end

  def line(address, type, data)
    bytes = [data.size, address >> 8 & 0xff, address & 0xff, type, *data]
    ":#{[*bytes, -bytes.sum & 0xff].pack('C*').unpack1('H*').upcase}\n"
  end

  # The unit's records. Each has its base before it, so none rests on the one before.
  def records(unit)
    unit.first.step(unit.first + unit.bytes - 1, LINE_BYTES).map do |address|
      line(0, HexRange::LINEAR, [address >> 24, address >> 16 & 0xff]) +
        line(address & 0xffff, HexRange::DATA, [unit.erased] * LINE_BYTES)
    end.join
  end

  # The text of the firmware's file, whose last record is its end, with the unit.
  def with(text, unit)
    HexRange.written(text, 0...unit.first)
    *lines, finish = text.lines
    lines.join + records(unit) + finish
  end

  def main(argv)
    abort "usage: empty_slot.rb CHIP HEADER FILE OUT" unless argv.size == 4
    chip, header, file, out = argv
    File.write(out, with(File.binread(file), unit(File.read(header), chip)))
    0
  rescue HexRange::Refused, SystemCallError => e
    warn "empty_slot: #{e.message}"
    1
  end
end

exit EmptySlot.main(ARGV) if $PROGRAM_NAME == __FILE__
