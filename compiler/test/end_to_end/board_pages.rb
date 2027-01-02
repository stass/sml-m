#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# board_pages.rb SMLMC TAKES EXAMPLES WORK PAGE...
#
# Builds each program that a page offers to a Pico, a Pico 2, a micro:bit or a T-Deck, with the project file that
# the page prints for it, and loads it over that board's table (TAKES,
# runtime/test/board_takes.c), and with them an output on each GP0, GP1 and so on, and on each
# LED, that its text names in a code span, a table or a block.  So none of these is a contact
# that the board has not: smlmc alone takes any pin.
#
# A page offers a program that it prints whole (page_programs.rb), and an example of EXAMPLES
# that it has the reader copy, with the project file printed behind that under the same heading,
# or else the example's own.  Left out is what needs a radio, which none of these tables has,
# and what is kept without power, for a board other than the Pico, which alone keeps it.
#
# A seeded fault is a program with one contact changed, and it must be refused for that.
#
# Run by `make check-end-to-end`.  Prints a line for each failure and exits 1 if there was any.

require "open3"
require_relative "page_programs"

abort "usage: board_pages.rb SMLMC TAKES EXAMPLES WORK PAGE..." unless ARGV.size >= 5
SMLMC, TAKES, EXAMPLES, WORK, *PAGES = ARGV
BOARD = File.basename(TAKES).delete_prefix("board_takes_")

LEFT_OUT = BOARD == "pico" ? /^\[bluetooth/ : /^\[(?:bluetooth|store)/
COPIED = %r{^cp -R examples/(\w+) }
COPY = %r{^cp .*examples/}
# A contact of a project file, and one that no board has.
CONTACT = /"(?:G?P\d+|A\d|LED|ROW\d|INTERNAL|TRACKBALL_\w+|SCREEN_\w+|BACKLIGHT|SPEAKER|TEMPERATURE|PULSES|I2C|SPI)"/
NO_CONTACT = '"GP99"'
REFUSED = /: no such entry$/
# The form of the names that are a board's own, where a text has them as code or in a line.
OWN = { "microbit" => /P\d+|COL\d+|ROW\d+/, "tdeck" => /TRACKBALL_[A-Z]+/ }.freeze
NAMED = /[`"](#{OWN.fetch(BOARD, /GP\d+|LED/)})[`"]/
# What a contact that a text names can be, each with a line and a program: an output or an input.
CAN_BE = [['"%s"', "fun main {pin : Pin.output} = Pin.set (pin, true)\n"],
  ['{ at = "%s", pull = "up" }', "fun main {pin : Pin.input} = ignore (Pin.read pin)\n"]].freeze

# The examples that the text has copied, each with its project file there.
def copied_in(text)
  text.split(COPIED).drop(1).each_slice(2).map do |name, rest|
    own = File.join(EXAMPLES, name, name)
    [rest[/\A.*?(?=^#|\z)/m][/^```toml\n(.*?)^```$/m, 1] || File.read("#{own}.toml"), File.read("#{own}.sml")]
  end
end

def offered_by(text)
  copied = copied_in(text)
  abort "a page copies an example in a way that is not read" if copied.size != text.scan(COPY).size
  (programs_of(text) + copied).reject { |project, _| project.match?(LEFT_OUT) }
end

# What there is to say against a program on the board, or nil.
def against(name, project, text)
  lay_out(WORK, name, [project, text])
  from = File.join(WORK, name, name)
  [[SMLMC, "build", "#{from}.toml", "#{from}.sml", "#{from}.img"], [TAKES, "#{from}.img"]].each do |command|
    said, status = Open3.capture2e(*command)
    return said.empty? ? "#{command.first}: #{status}" : said unless status.success?
  end
  nil
end

# What there is to say against a contact, or nil where one of the two takes it.
def against_contact(contact)
  said = CAN_BE.map { |line, program| against("named_#{contact}", "[devices]\npin = #{format(line, contact)}\n", program) }
  said.last if said.all?
end

# What there is to say against the contacts that a text names.
def against_named(page, text)
  (text.scan(NAMED).flatten.uniq + [NO_CONTACT.delete('"')]).filter_map do |contact|
    wrong = against_contact(contact)
    if contact == NO_CONTACT.delete('"')
      "#{page}: #{contact} passed as a contact: #{wrong}" unless wrong&.match?(REFUSED)
    elsif wrong
      "#{page} names #{contact}: #{wrong}"
    end
  end
end

def against_program(page, name, project, text)
  wrong = against(name, project, text)
  return "#{page}, #{name}: #{BOARD} does not take it: #{wrong}#{project}" if wrong
  return unless project.include?("[devices]")

  seeded = project.sub(CONTACT, NO_CONTACT)
  seen = seeded == project ? "no contact to change" : against("#{name}_seed", seeded, text)
  "#{page}, #{name}: #{NO_CONTACT} in its project file passed: #{seen}" unless seen&.match?(REFUSED)
end

failures = PAGES.flat_map do |page|
  text = File.read(page)
  offered = offered_by(text)
  next ["#{page}: it offers no program"] if offered.empty?

  base = File.basename(page, ".md").tr("-", "_")
  offered.each_with_index.filter_map { |(project, program), place| against_program(page, "#{base}_#{place}", project, program) } +
    against_named(page, text)
end

failures.each { |failure| puts failure }
puts "board_pages: #{BOARD} takes every program of #{PAGES.size} pages, and has each contact they name" if failures.empty?
exit(failures.empty? ? 0 : 1)
