# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# The texts whose cut text.dl decides, as rows of its cases: for its test, and for
# the generator that gives the firmware's writer the same texts.
module SaidTexts
  # The text, the bytes of it that a record and a line show, and the mark.
  TEXTS = {
    empty: ["", 0, 0, :whole],
    at_the_bound: ["a" * 100, 100, 100, :whole],
    one_over: ["a" * 101, 100, 100, :cut],
    two_at_99: ["#{'a' * 99}\u00b0", 99, 99, :cut],
    starts_at_the_bound: ["#{'a' * 100}\u00b0", 100, 100, :cut],
    three_at_98: ["#{'a' * 98}\u20ac and more", 98, 98, :cut],
    four_at_97: ["#{'a' * 97}\u{1f600}", 97, 97, :cut],
    ends_at_the_bound: ["#{'a' * 98}\u00b0", 100, 100, :whole],
    newlines: ["\n" * 58, 58, 58, :whole],
    controls: ["\e" * 30, 30, 29, :cut],
    accents: ["\u00b0" * 50, 100, 28, :cut],
    backslashes: ["\\" * 100, 100, 58, :cut],
    # No characters: neither cut looks further back than three bytes.
    no_character: ["\x80" * 120, 97, 26, :cut],
    four_that_begin_none: ["#{'a' * 97}#{"\x80" * 4}", 97, 97, :cut],
    ends_in_none: ["#{'a' * 99}\x80\x80", 98, 98, :cut]
  }.freeze

  module_function

  # A byte as the line spells it, written apart from the rules.
  def spell(byte)
    return "\\n" if byte == 10
    return "\\\\" if byte == 92

    byte.between?(32, 126) ? byte.chr : format("\\x%02x", byte)
  end

  def rows
    TEXTS.map do |id, (text, record, line, mark)|
      rows = text.bytes.each_with_index.map do |byte, at|
        "said_byte(text: :#{id}, at: #{at}, begins: #{byte.between?(0x80, 0xbf) ? 0 : 1}, spelled: #{spell(byte).size})."
      end
      ["said_text(id: :#{id}, bytes: #{text.bytesize}).", *rows,
       "expected_line(text: :#{id}, record: #{record}, line: #{line}, mark: :#{mark})."].join("\n")
    end.join("\n")
  end
end
