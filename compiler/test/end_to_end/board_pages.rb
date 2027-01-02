#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# board_pages.rb SMLMC TAKES EXAMPLES WORK PAGE|PROJECT...
#
# Builds each program that a page offers to a board, with the project file that
# the page prints for it, and each whose project file is given (PROJECT, NAME.toml with
# NAME.sml beside it), and loads it over that board's table (TAKES,
# runtime/test/board_takes.c), and with them an output on each GP0, GP1 and so on, and on each
# LED, that its text names in a code span, a table or a block.  So none of these is a contact
# that the board has not: smlmc alone takes any pin.
#
# A page offers a program that it prints whole (page_programs.rb), and an example of EXAMPLES
# that it has the reader copy, with the project file printed behind that under the same heading,
# or else the example's own.  Left out is what needs a radio, for a board whose table here has
# none, and what is kept without power, for a board other than the Pico, which alone keeps it.
#
# A seeded fault is a program with one contact changed, and it must be refused for that.  On a
# board with a radio another is a table whose entry RADIO stands in the unit of BLUETOOTH
# (TAKES_seed_messages_in_radio): it must refuse each program that names RADIO.  On the
# micro:bit, whose programs are loaded in its firmware's own arena, a third is a program that
# states a heap of 90 KB, which must be refused for memory.
#
# Run by `make check-end-to-end`.  Prints a line for each failure and exits 1 if there was any.

require "open3"
require_relative "page_programs"

abort "usage: board_pages.rb SMLMC TAKES EXAMPLES WORK PAGE|PROJECT..." unless ARGV.size >= 5
SMLMC, TAKES, EXAMPLES, WORK, *GIVEN = ARGV
PROJECTS, PAGES = GIVEN.partition { _1.end_with?(".toml") }
BOARD = File.basename(TAKES).delete_prefix("board_takes_")

HAS_RADIO = %w[microbit nrf52840dongle nrf54l15].include?(BOARD)
LEFT_OUT = Regexp.union(*[(/^\[bluetooth/ unless HAS_RADIO), (/^\[store/ unless BOARD == "pico")].compact)
COPIED = %r{^cp -R examples/(\w+) }
COPY = %r{^cp .*examples/}
# A contact of a project file, and one that no board has.
CONTACT = /"(?:G?P\d+|P\d\.\d+|A\d?|LED\d?|LD\d[RGB]?|SW\d|RADIO|ROW\d|INTERNAL|TRACKBALL_\w+|SCREEN_\w+|BACKLIGHT|SPEAKER|LOGO|TOUCH\d|TEMPERATURE|PULSES|I2C|SPI|MICROPHONE)"/
NO_CONTACT = '"GP99"'
REFUSED = /: no such entry$/
REFUSED_BY_CHECK = /: a unit's check refuses it$/
REFUSED_FOR_MEMORY = /: too little memory$/
# The form of the names that are a board's own, where a text has them as code or in a line.
OWN = { "microbit" => /P\d+|COL\d+|ROW\d+/, "tdeck" => /TRACKBALL_[A-Z]+/,
        "nrf52840dongle" => /P\d\.\d+|LD\d[RGB]?|SW\d/, "nrf54l15" => /P\d\.\d+|LED\d|SW\d/ }.freeze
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

# What there is to say where a table with the entry RADIO in the radio's unit takes the image.
def against_messages_in_radio(name)
  said, status = Open3.capture2e("#{TAKES}_seed_messages_in_radio", File.join(WORK, name, "#{name}.img"))
  "a table with RADIO in the unit of BLUETOOTH passed: #{said}" unless !status.success? && said.match?(REFUSED_BY_CHECK)
end

def against_program(page, name, project, text)
  wrong = against(name, project, text)
  return "#{page}, #{name}: #{BOARD} does not take it: #{wrong}#{project}" if wrong
  return unless project.include?("[devices]")

  seen = against_messages_in_radio(name) if HAS_RADIO && project.include?('"RADIO"')
  return "#{page}, #{name}: #{seen}" if seen

  seeded = project.sub(CONTACT, NO_CONTACT)
  seen = seeded == project ? "no contact to change" : against("#{name}_seed", seeded, text)
  "#{page}, #{name}: #{NO_CONTACT} in its project file passed: #{seen}" unless seen&.match?(REFUSED)
end

# What there is to say where a program that states more memory than the board has is taken.
def against_too_much
  seen = against("too_much", "[[process]]\nentry = \"main\"\nheap_space_bytes = 90112\n", "fun main () = ()\n")
  "a heap of 90 KB passed: #{seen}" unless seen&.match?(REFUSED_FOR_MEMORY)
end

failures = PAGES.flat_map do |page|
  text = File.read(page)
  offered = offered_by(text)
  next ["#{page}: it offers no program"] if offered.empty?

  base = File.basename(page, ".md").tr("-", "_")
  offered.each_with_index.filter_map { |(project, program), place| against_program(page, "#{base}_#{place}", project, program) } +
    against_named(page, text)
end

failures += PROJECTS.filter_map do |project|
  name = File.basename(project, ".toml")
  against_program(project, name, File.read(project), File.read(project.sub(/toml\z/, "sml")))
end

failures += [against_too_much].compact if BOARD == "microbit"

failures.each { |failure| puts failure }
puts "board_pages: #{BOARD} takes every program of #{PAGES.size} pages and #{PROJECTS.size} project files, and has each contact the pages name" if failures.empty?
exit(failures.empty? ? 0 : 1)
