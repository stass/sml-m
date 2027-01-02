#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# games.rb EXAMPLES DESIGN PAGE WORK
#
# Holds the games to one list, that of the design DESIGN: the programs which its section "The
# six" names as examples/NAME.
#
# - Each is a directory of EXAMPLES, and each example that is a game is on the list: it calls
#   Screen.frame, the function for moving things, and leaves something to chance by Random.
# - The list of PAGE has a row for each, and for no other.  The row calls the game by its
#   directory's name, up to a _, so that it has one name everywhere.
# - The row shows the picture that the desk's play of the game leaves (pictures.rb, desk.rb), as
#   drawn.rb draws it, in the file pictures/games/NAME.svg beside PAGE.  Where that file is another
#   one, WORK gets the right one, for whoever has looked at it and keeps it.
#
# A seeded fault is one change of two games that are right, which must be found, by the words
# behind it.
#
# Run by `make check-end-to-end`.  Prints a line for each failure and exits 1 if there was any.

require "fileutils"
require_relative "drawn"
require_relative "pictures"

# The pages have letters that are not ASCII, whatever the locale is.
Encoding.default_external = Encoding::UTF_8

SECTION = /^## The six\n.*?(?=^## )/m
LIST = /^\| \| Game \|.*?(?=\n\n)/m
MOVES = /\bScreen\.frame\b/
BY_CHANCE = /\bRandom\./

# What is held: the list of the design, the examples with the text of each, the rows of the
# page's list, and by their names the kept pictures, as drawn, and the files beside the page.
Held = Data.define(:listed, :examples, :rows, :kept, :files)

# A row of the page's list: the word for the game, its example and its picture.
Row = Data.define(:word, :example, :picture)

WORD = /\*\*(.+?)\*\*/
EXAMPLE = %r{\]\([./]*examples/(\w+)/\1\.sml\)}
PICTURE = %r{!\[[^\]]+\]\(pictures/games/(\w+)\.svg\)}

def row_of(line) = Row.new(line[WORD, 1], line[EXAMPLE, 1], line[PICTURE, 1])

# What is wrong, each a line.
def wrong(held)
  shown = held.rows.map(&:example)
  games = held.examples.select { |_, program| program.match?(MOVES) && program.match?(BY_CHANCE) }.keys
  [
    *(held.listed - held.examples.keys).map { "the design lists #{_1}, and there is no such example" },
    *(games - held.listed).map { "the example #{_1} is a game, and the design does not list it" },
    *(held.listed - shown).map { "the page does not list #{_1}" },
    *(shown - held.listed).map { "the page lists #{_1.inspect}, and the design does not" },
    *shown.tally.select { |_, times| times > 1 }.keys.map { "the page lists #{_1.inspect} twice" },
    *held.rows.flat_map { wrong_in(_1) },
    *held.listed.filter_map { wrong_picture(_1, held.kept[_1], held.files[_1]) },
    *(held.files.keys - held.listed).map { "#{_1}.svg is the picture of no game" }
  ]
end

def wrong_in(row)
  example = row.example.to_s
  [
    ("the page calls #{example} #{row.word}" if row.word.to_s.downcase != example[/\A[^_]*/]),
    ("the page shows the picture #{row.picture.inspect} for #{example}" if row.picture != example)
  ].compact
end

# What is wrong with the picture of a game, whose play leaves the one that is kept, as drawn.
def wrong_picture(name, kept, file)
  return "no picture of #{name} is kept" unless kept

  "the page's picture of #{name} is not what the desk's play leaves" if file != kept
end

# The words by which an example is a game.
GAME = "Screen.frame (screen, things (Random.below 6))"

# Two games as they have to be, beside a program that only moves a thing, of which each seed changes one thing.
RIGHT = Held.new(
  listed: %w[gaps wall],
  examples: { "blink" => "Pin.set (led, true)", "dot" => "Screen.frame (screen, things)", "gaps" => GAME, "wall" => GAME },
  rows: [Row.new("Gaps", "gaps", "gaps"), Row.new("Wall", "wall", "wall")],
  kept: { "gaps" => "a picture", "wall" => "another" },
  files: { "gaps" => "a picture", "wall" => "another" }
)
GAPS, WALL = RIGHT.rows
SEEDS = {
  "an example that the list lacks" =>
    [{ examples: { **RIGHT.examples, "hop" => GAME } },
     "the example hop is a game, and the design does not list it"],
  "a name in the list that has no example" =>
    [{ examples: RIGHT.examples.except("gaps") }, "the design lists gaps, and there is no such example"],
  "a game that the page leaves out" => [{ rows: [WALL] }, "the page does not list gaps"],
  "a game that is on the page alone" =>
    [{ rows: [GAPS, WALL, Row.new("Hop", "hop", "hop")] }, 'the page lists "hop", and the design does not'],
  "a game that is on the page twice" => [{ rows: [GAPS, WALL, WALL] }, 'the page lists "wall" twice'],
  "a game under another name" => [{ rows: [GAPS.with(word: "Flier"), WALL] }, "the page calls gaps Flier"],
  "the picture of another game" =>
    [{ rows: [GAPS.with(picture: "wall"), WALL] }, 'the page shows the picture "wall" for gaps'],
  "a picture that the game does not draw" =>
    [{ files: { **RIGHT.files, "gaps" => "another" } }, "the page's picture of gaps is not what the desk's play leaves"],
  "a picture that is nowhere" =>
    [{ kept: RIGHT.kept.except("gaps"), files: RIGHT.files.except("gaps") }, "no picture of gaps is kept"],
  "a picture of no game" => [{ files: { **RIGHT.files, "hop" => "" } }, "hop.svg is the picture of no game"]
}.freeze

abort "usage: games.rb EXAMPLES DESIGN PAGE WORK" unless ARGV.size == 4
examples, design, page, work = ARGV
pictures = File.join(File.dirname(page), "pictures", "games")
section = File.read(design)[SECTION] or abort "games.rb: #{design} has no section \"The six\""
list = File.read(page)[LIST] or abort "games.rb: #{page} has no list of the games"
listed = section.scan(%r{`examples/(\w+)`}).flatten.uniq
programs = Dir.glob("*/*.sml", base: examples).select { |path| File.basename(path, ".sml") == File.dirname(path) }
held = Held.new(
  listed:,
  examples: programs.sort.to_h { |path| [File.dirname(path), File.read(File.join(examples, path))] },
  rows: list.lines.drop(2).map { row_of(_1) },
  kept: listed.to_h { |name| [name, Pictures.kept(name)] }.reject { |_, rows| rows.empty? }.transform_values { Drawn.svg(_1) },
  files: Dir.glob("*.svg", base: pictures).sort.to_h { |name| [File.basename(name, ".svg"), File.read(File.join(pictures, name))] }
)

failures = SEEDS.filter_map do |what, (change, words)|
  found = wrong(RIGHT.with(**change))
  "#{what}: #{found.empty? ? "not found out" : found.join(", ")}" unless found.include?(words)
end
failures += wrong(RIGHT).map { "two games as they have to be: #{_1}" } + wrong(held)

FileUtils.rm_rf(work)
right = held.kept.reject { |name, text| held.files[name] == text }
unless right.empty?
  FileUtils.mkdir_p(work)
  right.each { |name, text| File.write(File.join(work, "#{name}.svg"), text) }
  failures << "the right pictures are in #{work}: #{right.keys.join(", ")}"
end
failures.each { puts "games.rb: #{_1}" }
exit(failures.empty? ? 0 : 1)
