#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# named.rb STRUCTURE_NAMES PAGES
#
# Holds the language reference, the pages in the directory PAGES, to be whole: its contents,
# README.md, lead to every page, the list in libraries.md has every library that ships, and
# the pages name every function that a program can name in a structure of the Basis, of a
# kind of device or of a library that ships.  Those are what STRUCTURE_NAMES
# (compiler/test/structure_names.ml) prints, each with all of its names.
#
# A page names a function where one of its whole names, as List.map, stands in the page's
# text or in a table as code, between backquotes.  It does not where the name is a part of a
# longer one, or stands in a printed program alone, which says nothing of it.  A row of a
# table that holds for several structures (several.rb) names it in each of them.
#
# A seeded fault is a change of a page that must be found, by the words behind it.
#
# Run by `make check-end-to-end`.  Prints a line for each failure and exits 1 if there
# was any.

require "open3"
require_relative "several"

# The pages have letters that are not ASCII, whatever the locale is.
Encoding.default_external = Encoding::UTF_8

CONTENTS = "README.md"
LIBRARIES = "libraries.md"
SHIPPED = Dir.children(File.join(__dir__, "../../../libraries")).sort.freeze
# The page for whoever works on SML/M itself, which the archive has not.
OURS = "locality.md"
BLOCK = /^```.*?^```$/m
CODE = /``.+?``|`[^`]+`/m
SIGN = %r{[-!%&$#+*/:<=>?@\\~^|]}

SEEDS = {
  "a function that no page names" => [LIBRARIES, "`Lsm303agr.g`", "`g`", "no page names Lsm303agr.g"],
  "a part of a longer name" => [LIBRARIES, "`Lsm303agr.g`", "`Lsm303agr.gravity`", "no page names Lsm303agr.g"],
  "a longer name that ends so" => [LIBRARIES, "`Lsm303agr.g`", "`MyLsm303agr.g`", "no page names Lsm303agr.g"],
  "a name in a program alone" => [LIBRARIES, "`Lsm303agr.g`", "\n```sml\nLsm303agr.g\n```\n",
                                  "no page names Lsm303agr.g"],
  "a structure that no head names" => ["numbers.md", ", `U32` or `U64` | It gives", " or `U32` | It gives",
                                       "no page names U64.max"],
  "a library that the list leaves out" => [LIBRARIES, "| `tone` |", "| `tune` |", "libraries.md does not list tone"],
  "a page that is not there" => [CONTENTS, "(chance.md)", "(luck.md)", "README.md leads to luck.md, which is not there"],
  "a page that the contents leave out" => [CONTENTS, "(text.md)", "(numbers.md)", "README.md does not lead to text.md"]
}.freeze

# The code of a page, of which none goes on over an empty line.  What a row for several
# structures writes is there with each of them.
def codes_of(page)
  page.gsub(BLOCK, "").split("\n\n").flat_map do |part|
    several = Several.of(part.delete_prefix("| "))
    part.lines.flat_map do |line|
      written, *rest = line.partition(" | ")
      [*Several.each(written, several), *rest]
    end.join.scan(CODE)
  end
end

def named?(name, codes)
  ends = name.match?(/\w\z/) ? /[\w']/ : SIGN
  codes.match?(/(?<![\w'.])#{Regexp.escape(name)}(?!#{ends})/)
end

# What is wrong with the pages, each a text under its name.
def missing(pages, functions)
  listed = pages[CONTENTS].scan(/\]\(([\w-]+\.md)/).flatten
  codes = pages.slice(*listed).values.flat_map { codes_of(_1) }.join("\n")
  libraries = pages[LIBRARIES][/^\| Library \|.*?\n\n/m].scan(/^\| (`.*?) \|/).join.scan(/\w+/)
  (pages.keys - listed - [CONTENTS, OURS]).map { "#{CONTENTS} does not lead to #{_1}" } +
    (listed - pages.keys).map { "#{CONTENTS} leads to #{_1}, which is not there" } +
    (SHIPPED - libraries).map { "#{LIBRARIES} does not list #{_1}" } +
    functions.reject { |names| names.any? { named?(_1, codes) } }.map { "no page names #{_1.join(" or ")}" }
end

abort "usage: named.rb STRUCTURE_NAMES PAGES" unless ARGV.size == 2
program = File.expand_path(ARGV.first)
printed, status = Open3.capture2([program, program])
abort "named.rb: #{ARGV.first} failed" unless status.success? && !printed.empty?
functions = printed.lines.map(&:split)
pages = Dir.glob(File.join(ARGV.last, "*.md")).to_h { [File.basename(_1), File.read(_1)] }
failures = missing(pages, functions)
if failures.empty?
  failures = SEEDS.filter_map do |what, (name, from, to, words)|
    pages.fetch(name).include?(from) or abort "named.rb: #{name} has no #{from}"
    found = missing(pages.merge(name => pages[name].gsub(from) { to }), functions)
    "#{what}: #{found.empty? ? "not found out" : found.join(", ")}" unless found.include?(words)
  end
end
failures.each { puts "named.rb: #{_1}" }
exit(failures.empty? ? 0 : 1)
