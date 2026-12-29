# frozen_string_literal: true

# fonts.rb SMLMC RUNNER FONTS PROGRAMS WORK
#
# The fonts of the library spleen, as programs have them:
#
#   - the program of PROGRAMS that shows every cell of every font, run by RUNNER
#     (runtime/test/app_runner.c), shows the characters that each font is to have, each
#     with the rows that its file in FONTS writes for it, but for the signs that a file
#     leaves empty, and one box behind them;
#   - an image has the dots of the fonts that its program uses and of no other, and one
#     whose program uses none is the image of a program without the library; and so with
#     the library screen, whose fonts these are.
#
# A seeded fault is the library copied into the project with one change, which must be
# found out by the same words.
#
# Prints a line for each failure and exits 1 if there was any.

require "fileutils"
require "open3"
require_relative "../../../tools/gen/fonts"

class ShownFonts
  PRINTING = [*32..126, 0xB0, 0xB1, 0xB5, 0xB2, 0xB3].freeze
  DIGITS = [*48..57, *" .,:-+%".bytes, 0xB0].freeze

  # Of each font its file, its characters and the bytes of its dots, a cell for the box
  # among them.
  FONTS = {
    "small" => ["spleen-5x8.bdf", PRINTING, 505],
    "medium" => ["spleen-8x16.bdf", PRINTING, 1616],
    "large" => ["spleen-16x32.bdf", PRINTING, 6464],
    "digits" => ["spleen-32x64.bdf", DIGITS, 4864],
  }.freeze

  # The signs that the file of small leaves empty, as the library draws them.
  SMALL_SIGNS = {
    0xB0 => %w[00 60 90 60 00 00 00 00], 0xB1 => %w[00 00 20 70 20 00 70 00], 0xB5 => %w[00 00 00 90 90 90 E0 80],
    0xB2 => %w[00 C0 20 40 E0 00 00 00], 0xB3 => %w[00 C0 20 40 20 C0 00 00],
  }.freeze

  # The most that a font's value has beside its dots, with the code that reads one of them.
  BESIDE = 140

  attr_reader :failures

  def initialize(smlmc:, runner:, fonts:, programs:, work:)
    @smlmc = smlmc
    @runner = runner
    @fonts = fonts
    @program = File.join(programs, "library_spleen")
    @work = work
    @failures = 0
  end

  # Each fault changes the first place that says what it names.
  FAULTS = {
    "a dot at the bottom" => ["0wx5F", "0wxDF", ["small 33"]],
    "a box that is filled" => ["0wx42, 0wx7E, 0wx00] }", "0wx7E, 0wx7E, 0wx00] }", ["small other"]],
    "two signs exchanged" => ['"\u00B0\u00B1', '"\u00B1\u00B0', ["small 176", "small 177"]],
    "a character less" => ["last = 57", "last = 56", [*DIGITS.drop(9), "other", "whole"].map { "digits #{_1}" }],
  }.freeze

  def every_cell_is_its_file_s
    found = differing(shown)
    wrong("the fonts", found) unless found.empty?
    FAULTS.each do |what, (from, to, cells)|
      found = differing(shown([from, to]))
      wrong(what, ["found in", *found]) unless found == cells
    end
  end

  def an_image_has_the_fonts_that_it_uses
    without = image("fun main () : u32 = 0w7", libraries: "")
    { "names the library" => "", "names a font" => "val font = Spleen.large\n" }.each do |what, line|
      wrong("a program that only #{what}", ["another image"]) if image("#{line}fun main () : u32 = 0w7") != without
    end
    FONTS.each do |name, (_, _, dots)|
      program = "fun main () = case Spleen.#{name} of Spleen.Font {dots, ...} => Bytes.sub (dots, 5)"
      more = image(program).bytesize - without.bytesize
      wrong(name, ["#{more} bytes in an image, of which #{dots} are dots"]) unless more.between?(dots, dots + BESIDE)
    end
  end

  # A program that shows one word: of two that differ in the font alone, the images differ
  # by the fonts' dots, so neither has another's.
  def a_screen_has_the_font_that_it_shows
    part = %(\n[devices]\noled = { at = "I2C", address = 0x3C }\n)
    waits = "fun main {oled : I2c.device} = ignore (I2c.answer (oled, fn _ => ()))"
    named = image(waits, libraries: %(libraries = ["screen"]\n) + part)
    wrong("a program that only names screen", ["another image"]) if named != image(waits, libraries: part)

    shows = lambda do |name|
      image(<<~SML, libraries: %(libraries = ["screen"]\n) + part)
        fun main {oled : I2c.device} =
          case Screen.start (Screen.create oled) of
            Ok screen => ignore (Screen.show (screen, 0, 0, Screen.text (Screen.#{name}, "1")))
          | Err _ => ()
      SML
    end
    sizes = FONTS.keys.to_h { |name| [name, shows.call(name).bytesize - FONTS.fetch(name).last] }
    wrong("screen", ["beside a font's dots an image has #{sizes}"]) if sizes.values.max - sizes.values.min > 16

    prints = image("fun main {oled : I2c.device} = Screen.print (Screen.create oled, \"Hello!\")", libraries: %(libraries = ["screen"]\n) + part)
    large = dots_of("spleen-16x32.bdf", 65)
    wrong("a program that prints", ["dots of large in #{prints.bytesize} bytes"]) if prints.include?(large)
    wrong("the dots of large", ["not found where they are"]) unless shows.call("large").include?(large)
  end

  private

  # The names of the cells that are not as they should be.
  def differing(shown)
    wrong = wanted.each_with_index.reject { |cell, i| shown[i] == cell }.map(&:first)
    (wrong + shown.drop(wanted.size)).map(&:first)
  end

  # Every cell, each as its name and its rows, and behind those of a font that it is whole.
  def wanted
    @wanted ||= FONTS.flat_map do |name, (file, characters, _)|
      rows = rows_of(file)
      rows = rows.merge(SMALL_SIGNS) if name == "small"
      cells = characters.map { |code| ["#{name} #{code}", rows.fetch(code)] }
      [*cells, ["#{name} other", box_of(file)], ["#{name} whole", []]]
    end
  end

  # The rows that a font file writes, by the character's code point.
  def rows_of(file)
    File.read(File.join(@fonts, file)).split(/^STARTCHAR /).drop(1).to_h do |character|
      [character[/^ENCODING (\d+)$/, 1].to_i, character[/^BITMAP\n(.*?)^ENDCHAR$/m, 1].split]
    end
  end

  # The dots of a character as they lie in an image: by rows of eight from the top, in each
  # a byte for each column from the left, the upper dot lowest.
  def dots_of(file, code)
    rows = rows_of(file).fetch(code)
    width = 4 * rows.first.size
    rows.map { _1.to_i(16) }.each_slice(8).flat_map do |eight|
      (0...width).map { |x| eight.each_with_index.sum { |row, bit| row[width - 1 - x] << bit } }
    end.pack("C*")
  end

  # The box in a cell of 5 by 8, and in the larger ones, which are each the double of the
  # one before.
  def box_of(file)
    return %w[00 70 50 50 50 50 70 00] if file == "spleen-5x8.bdf"

    rows = ["........", ".######.", *[".#....#."] * 12, ".######.", "........"]
    { "spleen-8x16.bdf" => 1, "spleen-16x32.bdf" => 2, "spleen-32x64.bdf" => 4 }.fetch(file).then do |times|
      rows.flat_map { |row| [[row.gsub(/./) { _1 * times }.tr(".#", "01")].pack("B*").unpack1("H*").upcase] * times }
    end
  end

  # The cells that the program shows, each with its rows from the top, where CHANGE, of
  # what the library says and what it is to say, is made to a copy of the library.
  def shown(change = nil)
    build(File.read("#{@program}.sml"), File.read("#{@program}.toml"), change:)
    output, status = Open3.capture2("gtimeout", "60", @runner, File.join(@work, "program.img"), "1000000", "0", stdin_data: "")
    raise "#{@runner}: #{output.lines.last}" unless status.success? && output.match?(/^0 0 returned$/)

    lines = output.scan(/^0 0 said (\h+)$/).map { |(said)| [said].pack("H*").split }
    lines.chunk_while { |one, next_one| one.first(2) == next_one.first(2) }
         .map { |cell| [cell.first.first(2).join(" "), cell.flat_map { _1.drop(2) }] }
  end

  def image(program, libraries: %(libraries = ["spleen"]\n))
    build("#{program}\n", libraries)
    File.binread(File.join(@work, "program.img"))
  end

  def build(program, project, change: nil)
    FileUtils.rm_rf(@work)
    FileUtils.mkdir_p(@work)
    copy_with(*change) if change
    toml, sml, image = %w[toml sml img].map { File.join(@work, "program.#{_1}") }
    File.write(toml, project)
    File.write(sml, program)
    said, status = Open3.capture2e(@smlmc, "build", toml, sml, image, stdin_data: "")
    raise "#{sml}: #{said}" unless status.success? && said.empty?
  end

  def copy_with(from, to)
    text = Gen::Fonts.source(@fonts)
    raise "nothing says #{from}" unless text.include?(from)

    FileUtils.mkdir_p(File.join(@work, "spleen"))
    File.write(File.join(@work, "spleen/spleen.sml"), text.sub(from) { to })
  end

  def wrong(name, said)
    @failures += 1
    puts "#{name}: #{said.first(5).join(', ')}"
  end
end

smlmc, runner, fonts, programs, work = ARGV
abort "usage: fonts.rb SMLMC RUNNER FONTS PROGRAMS WORK" if work.nil?
checked = ShownFonts.new(smlmc:, runner:, fonts:, programs:, work:)
checked.every_cell_is_its_file_s
checked.an_image_has_the_fonts_that_it_uses
checked.a_screen_has_the_font_that_it_shows
puts "fonts.rb: the fonts are those of their files, and an image has those that it uses" if checked.failures.zero?
exit(checked.failures.zero? ? 0 : 1)
