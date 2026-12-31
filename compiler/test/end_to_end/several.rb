# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# A table of the language reference whose rows hold for several structures: its head begins
# with their names, as "With `Int`, `I8` or `U8`", and each row is written with the first.
module Several
  HEAD = /\AWith `\w+`(?:(?:, | or )`\w+`)*(?= \|)/

  module_function

  # The structures that the head names, or none.
  def of(head) = head[HEAD].to_s.scan(/\w+(?=`)/)

  # What a row writes, with each of the structures in the place of the first.  A row that
  # leads to another type, as Int.toU8, is none for the structure of that type.
  def each(written, (first, *others))
    others.reject { |other| written.match?(/\b#{first}\.to#{other}\b/) }
          .map { |other| written.gsub(/\b#{first}\./, "#{other}.") }
          .unshift(written)
  end
end
