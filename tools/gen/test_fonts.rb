# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# What tools/gen/fonts.rb makes of a font file: the same text each time, and of a file
# that is not as it should be a refusal with its line and nothing else.  That the dots
# are those of the files is for the programs of compiler/test/end_to_end/fonts.rb.
#
#   ruby tools/gen/test_fonts.rb

require "fileutils"
require "minitest/autorun"
require "stringio"
require "tmpdir"
require_relative "fonts"

class TestFonts < Minitest::Test
  FONTS = File.expand_path("../../libraries/spleen", __dir__)
  FILE = "spleen-5x8.bdf"
  # The first character of FILE, in its lines 41 to 55.
  SPACE = File.readlines(File.join(FONTS, FILE))[40, 15].join

  def setup
    @dir = Dir.mktmpdir
    FileUtils.cp(Dir.glob(File.join(FONTS, "*")), @dir)
  end

  def teardown = FileUtils.remove_entry(@dir)

  def run_on(dir)
    out = StringIO.new
    err = StringIO.new
    [Gen::Fonts.main([dir], out:, err:), out.string, err.string]
  end

  # The refusal of the font whose text is changed.
  def refusal(file = FILE)
    File.write(File.join(@dir, file), yield(File.read(File.join(FONTS, file))))
    status, out, err = run_on(@dir)
    assert_equal [1, ""], [status, out]
    err[/\Afonts\.rb: (.*)\n\z/, 1]
  end

  def test_the_same_text
    status, text, err = run_on(FONTS)
    assert_equal [0, ""], [status, err]
    assert text.ascii_only?
    assert_equal text, run_on(@dir)[1]
  end

  def test_a_file_of_another_form
    assert_equal "#{FILE}:1: not STARTFONT 2.1", refusal { "" }
    assert_equal "#{FILE}:1: not STARTFONT 2.1", refusal { "STARTFONT 2.0\n" }
  end

  def test_a_font_of_another_cell
    assert_equal "#{FILE}:17: not a font of cells of 5 by 8", refusal { _1.sub("BOX 5 8", "BOX 6 8") }
  end

  def test_a_count_that_is_wrong
    assert_match(/:\d+: not STARTCHAR/, refusal { _1.sub("CHARS 472", "CHARS 473") })
    assert_match(/:\d+: not ENDFONT/, refusal { _1.sub("CHARS 472", "CHARS 471") })
  end

  def test_a_character_of_another_form
    { ["ENCODING 32", "ENCODING -1"] => "42: not ENCODING and a code point",
      ["DWIDTH 5 0", "DWIDTH 6 0"] => "44: not DWIDTH of a cell's width",
      ["BBX 5 8 0 -1", "BBX 4 8 0 -1"] => "45: not BBX of the font's cell",
      ["BITMAP\n00\n", "BITMAP\n0000\n"] => "47: not a row of 1 bytes",
      ["BITMAP\n00\n", "BITMAP\n04\n"] => "47: a lit dot outside the cell",
      ["BITMAP\n00\n", "BITMAP\n"] => "54: not a row of 1 bytes",
      ["ENDCHAR", "00\nENDCHAR"] => "55: not ENDCHAR behind 8 rows" }.each do |(from, to), said|
      assert_equal "#{FILE}:#{said}", refusal { |text| text.sub(SPACE) { SPACE.sub(from, to) } }
    end
  end

  def test_a_character_that_stands_twice
    assert_match(/:\d+: a second character 32, which ends here\z/, refusal { _1.sub("ENCODING 33\n", "ENCODING 32\n") })
  end

  def test_a_character_that_is_missing
    assert_equal "#{FILE}: no character U+007E", refusal { _1.sub("ENCODING 126\n", "ENCODING 70000\n") }
  end

  def test_a_character_that_is_empty
    empty = "ENCODING 65\nSWIDTH 625 0\nDWIDTH 5 0\nBBX 5 8 0 -1\nBITMAP\n#{"00\n" * 8}ENDCHAR\n"
    assert_equal "#{FILE}: no dots for U+0041", refusal { _1.sub(/ENCODING 65\n.*?ENDCHAR\n/m) { empty } }
  end

  def test_a_file_that_is_cut_or_goes_on
    assert_match(/:\d+: not ENDCHAR/, refusal { _1.delete_suffix("ENDCHAR\nENDFONT\n") })
    assert_match(/:\d+: lines behind ENDFONT/, refusal { "#{_1}ENDFONT\n" })
  end

  def test_a_license_that_a_comment_cannot_hold
    said = "LICENSE: not a notice that a comment can hold"
    ["*)\n", "(*\n", "\u00A9\n", "\e\n", "#{'=' * 72}\n", "no last line's end"].each do |more|
      assert_equal said, refusal("LICENSE") { "#{_1}#{more}" }
    end
    assert_equal said, refusal("LICENSE") { "" }
  end

  def test_a_file_that_is_not_there
    FileUtils.rm(File.join(@dir, FILE))
    status, out, err = run_on(@dir)
    assert_equal [1, ""], [status, out]
    assert_includes err, FILE
  end
end
