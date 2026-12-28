#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require_relative "program_text"

# The reading of what a program says from the lines of a board's console.
class TestProgramText < Minitest::Test
  def line(tag, rest) = "#{tag} #{format('%08x', Zlib.crc32("#{tag} #{rest}"))} #{rest}"
  def text(rest) = line("text", "0000000000000102 00000003 #{rest}")

  def test_a_record
    assert_equal ProgramText::Said.new(number: 258, slot: 3, text: "a \\ \n\x1b\xc2\xb0".b, cut: false),
                 ProgramText.read(text("=a \\\\ \\n\\x1b\\xc2\\xb0"))
    assert_equal ["", true], ProgramText.read(text("+")).to_h.values_at(:text, :cut)
  end

  def test_a_count
    assert_equal ProgramText::Said.new(number: 7, slot: nil, text: nil, cut: false), ProgramText.read(line("count", "0000000000000007"))
  end

  def test_what_is_no_line
    [text("a"), text("=\\t"), text("=\\"), text("=\\x41"), text("=\\x0a"), text("=\\x1B"), text("=a").sub("=a", "=b"), line("count", "7"), line("count", "00000000000000AB"), "text", "none"].each { assert_nil ProgramText.read(_1) }
  end

  def test_a_report_without_its_texts
    said = text("=a")
    assert_equal [["app running 00000000", "end"], [ProgramText.read(said)]], ProgramText.split(["app running 00000000", said, "end"])
  end
end
