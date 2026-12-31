# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "findings"

# The notices that source files bear: those who hold the files, by the license that each
# file names in the form of SPDX, and the comments that state a notice without a name.
class SourceNotices
  COMMENT = %r{/\*.*?\*/|(?:^[ \t]*(?://|[#;@])[^\n]*\n)+}m
  # What begins or ends a line of a comment beside its text.
  DECORATION = %r{\A[ \t]*(?:/\*+[*!<]*|//[/!]*|\*+/|\*+(?!\w)|[#;@]+)?[ \t]?|[ \t]*\**\*/\s*\z|\s+\z}
  IDENTIFIER = /SPDX-License-Identifier:[ \t]*([A-Za-z0-9().+\- ]+)/
  HOLDER = /(?:Copyright|COPYRIGHT|SPDX-FileCopyrightText:)\s+(?!HOLDER|OWNER)(?:\([cC]\)|\u00A9|\d{4}|[A-Z])|
            copyright\s+(?:\([cC]\)|\u00A9|\d{4})|(?:\([cC]\)|\u00A9)\s*\d{4}/x
  # What a comment that names nobody says of terms, its spaces and lines aside.
  TERMS = Regexp.union(/under the terms of|(?:licensed|distributed|released) under|\blicen[cs]e: /i,
                       /\bGPL|\bGNU (?:\w+ )*General Public License|non-?commercial use/i,
                       /permission is hereby granted|permission to use, copy|redistribution and use/i)
  # What ends the lines that name a holder.
  BEHIND_HOLDER = /\A\s*\z|\A(?:[@\\]|SPDX-License|Licensed|Redistribution|Permission)/

  def initialize(paths)
    @found = Hash.new { |all, name| all[name] = [] }
    @texts = {}
    paths.each { |path| add(path) }
  end

  # The names of licenses in the files, each whole as a file states it.
  def names = @found.keys.sort

  # Those who hold the files under the license called name.
  def holders(name) = @found.fetch(name).uniq.sort

  # The notices without such a name, each whole.
  def texts = @texts.values.sort

  private

  def add(path)
    File.binread(path).force_encoding(Encoding::UTF_8).scrub("?").scan(COMMENT)
        .map { plain(_1) }.select { notice?(_1) }.each { |notice| sort(notice) }
  end

  def notice?(text) = text.match?(Regexp.union(IDENTIFIER, HOLDER)) || text.gsub(/\s+/, " ").match?(TERMS)

  def plain(comment) = comment.lines.map { _1.gsub(DECORATION, "") }.join("\n").strip

  # One comment with a notice: under its names where it has any, else as it is.  Two that
  # differ in their spaces alone are the same.
  def sort(notice)
    names = notice.scan(IDENTIFIER).flatten.map(&:strip)
    return @texts[notice.gsub(/\s+/, " ").downcase] ||= notice.gsub(/\n{3,}/, "\n\n") if names.empty?

    names.each { |name| @found[name].concat(held(notice)) }
  end

  # The holders that a notice names, each with the lines that go on from its first.
  def held(notice)
    notice.lines.map(&:strip).slice_before(HOLDER).select { _1.first.match?(HOLDER) }
          .map { |first, *more| [first, *more.take_while { |line| !line.match?(BEHIND_HOLDER) }].join(" ") }
  end
end
