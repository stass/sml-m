# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "zlib"

# The lines in which the ready-made firmware carries what a program says, read apart from
# smlm's reader: a board's suite takes them out of a report, whose other lines are the
# firmware's own.
module ProgramText
  # A record, with the process slot that said it and its bytes; or, with slot and text nil,
  # that the program has said number texts.
  Said = Data.define(:number, :slot, :text, :cut)

  TEXT = /\Atext ([0-9a-f]{8}) ([0-9a-f]{16}) ([0-9a-f]{8}) ([=+])((?:[ -\[\]-~]|\\[\\n]|\\x(?![2-6][0-9a-f]|7[0-9a-e]|0a)[0-9a-f]{2})*)\z/
  COUNT = /\Acount ([0-9a-f]{8}) ([0-9a-f]{16})\z/
  ESCAPES = { "\\\\" => "\\", "\\n" => "\n" }.freeze

  module_function

  # What the line says, or nil for one that is none or whose check does not hold.
  def read(line)
    if (check, number, slot, mark, text = line.match(TEXT)&.captures)
      Said.new(number: number.hex, slot: slot.hex, text: bytes(text), cut: mark == "+") if holds?(line, check)
    elsif (check, number = line.match(COUNT)&.captures)
      Said.new(number: number.hex, slot: nil, text: nil, cut: false) if holds?(line, check)
    end
  end

  # The lines that are the firmware's own, and what the program says in the others.
  def split(lines)
    said, own = lines.map { [_1, read(_1)] }.partition(&:last)
    [own.map(&:first), said.map(&:last)]
  end

  def holds?(line, check) = check == format("%08x", Zlib.crc32(line.sub(" #{check}", "")))
  def bytes(text) = text.b.gsub(/\\(?:x\h\h|.)/n) { |escape| ESCAPES[escape] || escape[2..].hex.chr }
end
