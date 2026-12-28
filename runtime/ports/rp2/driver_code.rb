# frozen_string_literal: true

# SPDX-License-Identifier: BSD-2-Clause
#
# What lies in the row of the drivers' code (drivers.h), and the kinds of device that
# each part of it serves.  Nobody declares either.  The build links the firmware once
# with none of the row's kinds in its board's table, and then with one more of them each
# time, and the functions that a link has in SRAM and the one before it lacks are a part: a
# firmware without the kind does without them, its start and its interrupts included.
# So code that two kinds share lies with the first of them, nearer the row's end, where a
# program that names either has it.  Code that anything else reaches is in the first
# link, and in no part, and so is the code of a kind that the row does not name.
#
#   ruby driver_code.rb --write FILE --write-kinds FILE [--archive LIBRARY]... ELF...
#
# The links are given in their order, each with its map beside it as ELF.map.  Of the two
# parts of a memory script, one has the row, the last part first, and the other the
# table of the kinds with the start of the part that each needs.  The links are refused
# where the parts would not hold:
#
# one_more_kind  Each link has entries of a kind that the one before lacks, and no other
#   entry of a kind that this has: a kind with two drivers has one part.
# reaches_row    In the last link no function refers to a part of a later link than the
#   first that has the function itself.  A driver may stand in for a weak function that
#   every program calls, and then the call would go to code that is not there.
#
# Data does not go into the row: a unit's state is an entry's, which the engine
# refuses inside an arena.  Nor do constants, since the stack bound refuses an object among
# code, nor what lies outside the archives or in the run-time library.

require "optparse"
require "set"
require_relative "../arm-m/once_code"

module DriverCode
  TABLE = "devices"
  KINDS = "smlm_kinds_table"
  # Arm's relocation of a word that holds an address; of a call, the symbol is the function.
  WORD = 2

  # One link: the archives' functions that it has in SRAM; for each function wherever it
  # lies, those that it refers to; and how many entries of its table each kind has, by
  # the kind's place in the table of kinds, in bytes.
  Link = Data.define(:inputs, :refers, :kinds) do
    def self.read(path, archives)
      elf = StackBound::Elf.new(StackBound.read(path), code: %w[.boot .load .text])
      placed = OnceCode.inputs(StackBound.read("#{path}.map"), archives).reject(&:constant?)
      table = elf.fetch_symbol(KINDS)
      within = table.value...(table.value + table.size)
      new(inputs: placed.select { _1.archived? && elf.section_at(_1.start) == ".text" }.map(&:pattern).to_set,
          refers: refers(elf, placed),
          kinds: elf.words(elf.fetch_symbol(TABLE)).select { within.cover?(_1) }.map { _1 - table.value }.tally)
    end

    def self.refers(elf, placed)
      found = placed.to_h { [_1.pattern, Set.new] }
      elf.relocations.each do |relocation|
        from = OnceCode.holder(placed, relocation.place) or next
        address = relocation.kind == WORD ? elf.resolved_word(relocation) : relocation.symbol.value
        to = OnceCode.holder(placed, address & ~1)
        found[from.pattern] << to.pattern if to
      end
      found
    end
  end

  Part = Data.define(:inputs, :kinds)

  # The parts from the row's end on: what each link adds to the one before.
  def self.parts(links)
    parts = links.each_cons(2).map do |before, after|
      one_more_kind(before.kinds, after.kinds)
      Part.new(inputs: after.inputs - before.inputs, kinds: after.kinds.keys - before.kinds.keys)
    end
    reaches_row(links, parts)
    parts
  end

  def self.one_more_kind(before, after)
    return if after.size > before.size && before.all? { |kind, entries| after[kind] == entries }

    raise StackBound::Error, "one_more_kind: a link has no kind more than the one before, or other entries of a kind that this has"
  end

  def self.reaches_row(links, parts)
    part_of = parts.each.with_index(1).flat_map { |part, number| part.inputs.map { [_1, number] } }.to_h
    links.last.refers.each do |function, others|
      first = links.index { _1.refers.key?(function) }
      absent = others.find { part_of.fetch(_1, 0) > first } or next
      raise StackBound::Error, "reaches_row: #{function} is there without the kind whose part has #{absent}, and refers to it"
    end
  end

  def self.start_of(number) = "smlm_rp2_driver_part_#{number}"

  def self.row(parts)
    parts.each.with_index(1).to_a.reverse.map do |part, number|
      "#{start_of(number)} = .;\n#{part.inputs.sort.map { "#{_1}\n" }.join}. = ALIGN(8);\n"
    end.join
  end

  def self.table(parts)
    parts.each.with_index(1).flat_map do |part, number|
      part.kinds.sort.map { |kind| "LONG(#{KINDS} + #{kind}) LONG(#{start_of(number)})\n" }
    end.join
  end

  def self.main(argv)
    write = write_kinds = nil
    archives = []
    paths = OptionParser.new do |o|
      o.on("--write FILE") { write = _1 }
      o.on("--write-kinds FILE") { write_kinds = _1 }
      o.on("--archive LIBRARY") { archives << _1 }
    end.parse(argv)
    raise StackBound::Error, "two links at the least, and the two files to write" if paths.size < 2 || !write || !write_kinds

    parts = parts(paths.map { Link.read(_1, archives) })
    File.write(write, row(parts))
    File.write(write_kinds, table(parts))
    0
  rescue StackBound::Error, OptionParser::ParseError => e
    warn "driver_code.rb: #{e.message}"
    2
  end
end

exit DriverCode.main(ARGV) if $PROGRAM_NAME == __FILE__
