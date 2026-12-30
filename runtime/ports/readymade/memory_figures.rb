# frozen_string_literal: true

# SPDX-License-Identifier: BSD-2-Clause
#
# Where a ready-made firmware's RAM goes, in three figures: the bytes outside the
# engine's arena, which every program pays; the engine's tables inside the arena; and
# what is left to a program that names no device.  The first is read in the link, the
# ELF and its map, and is given for each kind of device too.  The other two are what the
# firmware's own start finds, run on QEMU (start_figures.c), one pair for each table of
# a board that the firmware has.
#
# The first is held, source by source, to a list of what each keeps in RAM as data, so a
# driver that takes a room of its own is refused however much memory is left.
# A line of the list is a kind, or firmware for what is no kind's; the bytes, or - for a
# source that is not held; and the source, a pattern of the file's name, or where it has a
# "/" of the linker's path of the object.  Behind a ":" stands a pattern of the file's
# variables, where one file has the memory of several kinds.  An empty line or one of #
# says nothing.  The first line that names an input is its line.  The rules:
#
# driver_data    A source that the firmware links keeps in RAM the bytes that its line
#   states, no more and no fewer: a line that states too many would hide what the source
#   takes next.  Constants in RAM are counted as code, which is not held.
# unlisted_data  Every source that keeps data in RAM has a line.
# unplaced       But for a little that alignment takes, all RAM for data is some source's:
#   a map that is not understood, room that a linker script makes and an alignment that
#   costs more than the data are refused.
# left_out       With --without KIND, for a firmware whose board's table has no entry of
#   that kind, no line's source of the kind has a byte in RAM, code included.  Every
#   other source is held as before, so what the kind costs is what its lines state.
#
#   ruby memory_figures.rb --cc CLANG --qemu QEMU --include DIR...
#       --arena SYMBOL|START,END [--floor SYMBOL] [--copied FROM,START,END] --board SYMBOL...
#       --list FILE [--take FUNCTION,START,END,FROM] [--without KIND] [--report FILE] ELF MAP
#
# --arena is the arena's object, or the symbols of its start and end; --floor the symbol whose
# value is the least arena that the link admits, and the report then says how much is above it,
# which is what the firmware may still grow by; --copied the symbols of
# what the startup copies from flash; --take the function by which a firmware that copies
# only the drivers of its program makes the arena, with the symbols of their code: where it
# runs, its end, and where it lies in flash.  The report then has what is left to a program that
# names one kind too, and a kind whose code is not there is an error.
#
# The figures go to standard output and to the report, which is written only when nothing is
# found.  A finding goes to standard error, with exit 1.

require "open3"
require "optparse"
require "rbconfig"
require "tmpdir"
require_relative "../an547/qemu_run"
require_relative "../arm-m/stack_elf"

module MemoryFigures
  class Error < StandardError; end

  # Where the M profile has a chip's SRAM.
  RAM = 0x2000_0000...0x4000_0000
  FIRMWARE = "firmware"
  # The bytes that alignment may take of the RAM for data before it is a finding.
  SLACK = 256
  HERE = __dir__

  # What the linker placed from a section of an object: the object's path, an archive's
  # member in brackets.
  Input = Data.define(:path, :section, :address, :bytes) do
    # The source file's name.
    def source = path[%r{([^/()]+?)(?:\.obj|\.o)?\)?\z}, 1]

    # The variable, which has a section to itself.
    def variable = section[/\A\.(?:data|bss|noinit|rodata)\.(.+)\z/, 1].to_s
  end

  # A linker's map: ld.lld's, or GNU ld's, which first lists what it discarded and
  # starts a new line behind a long name of a section.
  module LinkMap
    LLD = /\A *(?<address>\h+) +\h+ +(?<bytes>\h+) +\d+ +(?<path>\S.*):\((?<section>[^()]+)\)\z/
    GNU = /\A (?<section>\S+) +0x(?<address>\h+) +0x(?<bytes>\h+) (?!load address)(?<path>\S.*)\z/
    GNU_START = "Linker script and memory map"

    def self.inputs(text)
      _, start, placed = text.partition(GNU_START)
      form, lines = start.empty? ? [LLD, text] : [GNU, placed.gsub(/^( \S+)\n +0x/, '\1 0x')]
      lines.each_line(chomp: true).filter_map do |line|
        m = form.match(line) or next
        Input.new(path: m[:path], section: m[:section], address: m[:address].hex, bytes: m[:bytes].hex)
      end
    end
  end

  # The list of what each source keeps in RAM.
  class DriverData
    Line = Data.define(:kind, :bytes, :source) do
      def names?(input)
        file, variable = source.split(":", 2)
        File.fnmatch?(file, file.include?("/") ? input.path : input.source) &&
          (variable.nil? || File.fnmatch?(variable, input.variable))
      end
    end

    def initialize(text)
      @lines = text.lines(chomp: true).each.with_index(1).filter_map do |line, number|
        next if line.empty? || line.start_with?("#")

        m = line.match(/\A(\w+)\s+(\d+|-)\s+(\S+)\z/) or raise Error, "line #{number} of the list is no kind, bytes and source"
        Line.new(kind: m[1], bytes: m[2] == "-" ? nil : m[2].to_i, source: m[3])
      end
      twice, = @lines.map(&:source).tally.find { |_, times| times > 1 }
      raise Error, "the list names #{twice} twice" if twice
    end

    def line_of(input) = @lines.find { _1.names?(input) }
    def kinds = @lines.map(&:kind).uniq
  end

  # What the link has in RAM outside the arena: the whole, with what alignment leaves
  # between two sections; the inputs there, those that hold data apart from code and
  # constants; and the bytes of the whole that are in no section or in one for data, and
  # of no input.  linked is the inputs of code and constants, wherever they lie.
  class Link
    attr_reader :arena_bytes, :outside, :data, :code, :unplaced, :linked

    def initialize(elf, inputs, arena)
      sections = elf.loaded_sections.select { RAM.cover?(_1.addr) && _1.size.positive? }
      first, @arena_bytes = arena
      own = holds?(sections, first, first + @arena_bytes) ? @arena_bytes : 0
      ranges = sections.map { [_1.addr, _1.addr + _1.size] }
      ranges << [first, first + @arena_bytes] if own.zero?
      gaps = gaps(ranges)
      @outside = sections.sum(&:size) - own + gaps
      placed = inputs.select { _1.bytes.positive? }
      @linked = placed.select { _1.section.match?(/\A\.(?:text|rodata)/) }
      held = placed.select { RAM.cover?(_1.address) }.map { _1.address == first ? _1.with(bytes: _1.bytes - own) : _1 }
      writable = sections.select { (_1.flags & StackBound::Elf::WRITE).positive? }
      @data, @code = held.partition { |input| writable.any? { input.address >= _1.addr && input.address < _1.addr + _1.size } }
      @unplaced = gaps + writable.sum(&:size) - own - @data.sum(&:bytes)
    end

    private

    # Whether a section holds the arena, which else lies clear of them all.
    def holds?(sections, first, last)
      met = sections.select { first < _1.addr + _1.size && _1.addr < last }
      return met.any? if met.all? { first >= _1.addr && last <= _1.addr + _1.size }

      raise Error, "the arena lies across the bounds of a section"
    end

    def gaps(ranges) = ranges.sort.each_cons(2).sum { |(_, last), (first, _)| [first - last, 0].max }
  end

  # The bytes of inputs by the source's line of the list, nil where it has none, and name.
  def self.by_source(inputs, list)
    inputs.group_by { |input| list.line_of(input) || input.source }.transform_values { |of| of.sum(&:bytes) }
  end

  def self.findings(link, list, without)
    data, code, linked = [link.data, link.code, link.linked].map { by_source(_1, list) }
    unlisted, held = linked.merge(code).transform_values { 0 }.merge(data).partition { |line, _| line.is_a?(String) }
    found = unlisted.filter_map { |source, bytes| "unlisted_data: #{source} keeps #{bytes} bytes of data in RAM, and the list has no line for it" if bytes.positive? }
    found << "unplaced: #{link.unplaced} bytes of data in RAM are of no source that the map names" if link.unplaced > SLACK
    held.each do |line, bytes|
      if line.kind == without
        left = bytes + code.fetch(line, 0)
        found << "left_out: the table has no entry of #{without}, and #{line.source} still has #{left} bytes in RAM" if left.positive?
      elsif line.bytes && line.bytes != bytes
        found << "driver_data: #{line.source} keeps #{bytes} bytes of data in RAM for every program, and its line of #{line.kind} states #{line.bytes}"
      end
    end
    found
  end

  def self.report(name, link, list, starts, floor)
    kinds = (list.kinds - [FIRMWARE]).push(FIRMWARE)
    data, code = [link.data, link.code].map do |inputs|
      inputs.group_by { list.line_of(_1)&.kind || FIRMWARE }.transform_values { |of| of.sum(&:bytes) }
    end
    rest = link.outside - data.values.sum - code.values.sum
    rows = [["outside the arena", link.outside]]
    rows.push(["the arena at its least", link.arena_bytes], ["  above its floor of #{floor}", link.arena_bytes - floor]) if floor
    starts.each do |board, left|
      of = starts.size > 1 ? " of #{board}" : ""
      rows.push(["the engine's tables#{of}", left[:tables]], ["left to a program#{of}", left[:none]])
      left[:kinds].each { |kind, bytes| rows.push(["  that names #{kind}", bytes]) }
    end
    text = +"#{name}: bytes of RAM\n"
    rows.each { |label, bytes| text << format("  %-44s %8d\n", label, bytes) }
    text << format("  %-35s %8s %8s\n", "outside the arena, of", "data", "code")
    kinds.each { text << format("    %-33s %8d %8d\n", _1, data.fetch(_1, 0), code.fetch(_1, 0)) }
    text << format("    %-33s %8d\n", "stack and padding", rest)
  end

  # The engine's part of the arena is what the firmware's start gives it, so the start
  # runs: linked to the firmware's symbols and entered in its place.
  class Start
    MACHINE = "mps3-an547"
    COMPILE = %w[--target=thumbv7m-none-eabi -mcpu=cortex-m3 -std=c23 -Os -ffreestanding -nostdlib -fuse-ld=lld
                 -Wall -Wextra -Werror].freeze
    INCLUDES = ["", "../arm-m", "../../include", "../../src"].map { File.expand_path(_1, HERE) }.freeze

    def initialize(options, elf_path, elf, arena_bytes)
      @options = options
      @elf_path = File.expand_path(elf_path)
      from, start, finish = options.fetch(:copied, []).map { elf.fetch_symbol(_1).value }
      @take, *row = options.fetch(:take, [])
      row = %i[row row_end row_load].zip(row.map { elf.fetch_symbol(_1).value }).to_h
      @symbols = { arena_bytes:, copy_from: from || 0, copy_to: start || 0, copy_bytes: start ? finish - start : 0, **(@take ? row : {}) }
    end

    # The bytes that the start leaves a program of this board's table, and by the kind's name
    # those of a program that names one alone, where the firmware copies its drivers; and what
    # the engine's tables take.
    def left(board)
      said = said_of(board)
      lacking = said.scan(/^kind (\d+) lacks its code$/).flatten
      raise Error, "#{board}: no code for a program that names #{lacking.map { kind(_1) }.join(', or ')}" if lacking.any?

      none = said[/^left (\d+)$/, 1]&.to_i or raise Error, "#{board}: the engine's tables leave nothing of the arena"
      kinds = said.scan(/^kind (\d+) left (\d+)$/).to_h { |place, bytes| [kind(place), bytes.to_i] }
      kinds["every kind"] = said[/^all left (\d+)$/, 1].to_i if kinds.any?
      arena = said[/^arena (\d+)$/, 1]&.to_i || @symbols[:arena_bytes]
      { tables: arena - none, none:, kinds: }
    end

    private

    def said_of(board)
      Dir.mktmpdir do |dir|
        start = File.join(dir, "start.elf")
        run(link(board, start))
        run(qemu(start, StackBound::Elf.new(File.binread(start), code: %w[.text]).entry))
      end
    end

    # The name of the kind at a place of the table.
    def kind(place)
      header = @options.fetch(:include).map { File.join(_1, "smlm_kinds.h") }.find { File.exist?(_1) } or raise Error, "no smlm_kinds.h"
      File.read(header).scan(/^\tSMLM_KINDS_KIND_(\w+),$/).flatten.fetch(place.to_i)
    end

    def link(board, out)
      take = @take ? ["-DSMLM_FIGURES_TAKE=#{@take}"] : []
      symbols = @symbols.map { |name, value| "-Wl,--defsym=smlm_figures_#{name}=#{value}" }
      [@options.fetch(:cc), *COMPILE, *take, *(INCLUDES + @options.fetch(:include)).map { "-I#{_1}" },
       File.join(HERE, "start_figures.c"), "-Wl,-T,#{File.join(HERE, 'start_figures.ld')}",
       "-Wl,--just-symbols=#{@elf_path}", *symbols, "-Wl,--defsym=smlm_figures_board=#{board}", "-o", out]
    end

    def qemu(start, entry)
      devices = ["loader,file=#{@elf_path}", "loader,addr=#{entry},cpu-num=0"]
      [RbConfig.ruby, File.join(HERE, "../an547/qemu_run.rb"), "--qemu", @options.fetch(:qemu), "--machine", MACHINE,
       *devices.flat_map { ["--argument=-device", "--argument=#{_1}"] }, "--timeout", "60", "--expect-status", "0", start]
    end

    def run(command)
      out, status = Open3.capture2e(*command, stdin_data: "")
      raise Error, "#{File.basename(command.first)} failed:\n#{out}" unless status.success?

      out
    end
  end

  # The arena's address and bytes, from its object or from its start and end.
  def self.arena(elf, names)
    first, last = names.map { elf.fetch_symbol(_1) }
    [first.value, last ? last.value - first.value : first.size]
  end

  def self.parse(argv)
    options = { include: [], board: [] }
    parser = OptionParser.new do |o|
      %i[cc qemu list floor without report].each { |name| o.on("--#{name} VALUE") { options[name] = _1 } }
      %i[include board].each { |name| o.on("--#{name} VALUE") { options[name] << _1 } }
      %i[arena copied take].each { |name| o.on("--#{name} SYMBOLS", Array) { options[name] = _1 } }
    end
    parser.parse!(argv)
    whole = %i[cc qemu list arena].all? { options.key?(_1) } && options[:board].any? && [nil, 3].include?(options[:copied]&.size) &&
            [nil, 4].include?(options[:take]&.size)
    abort "memory_figures.rb: its use stands at its head" unless argv.size == 2 && whole
    options
  end

  def self.main(argv)
    options = parse(argv)
    elf_path, map = argv
    elf = StackBound::Elf.new(File.binread(elf_path), code: [])
    list = DriverData.new(File.read(options[:list]))
    without = options[:without]
    raise Error, "the list has no line of #{without}" unless without.nil? || list.kinds.include?(without)

    floor = options[:floor] && elf.fetch_symbol(options[:floor]).value
    link = Link.new(elf, LinkMap.inputs(File.binread(map)), arena(elf, options[:arena]))
    start = Start.new(options, elf_path, elf, link.arena_bytes)
    text = report(File.basename(elf_path), link, list, options[:board].to_h { [_1, start.left(_1)] }, floor)
    puts text
    found = findings(link, list, without)
    found.each { warn "memory figures: #{QemuRun.escape(_1)}" }
    exit 1 unless found.empty?

    File.write(options[:report], text) if options[:report]
  rescue Error, StackBound::Error => e
    abort QemuRun.escape("memory_figures.rb: #{File.basename(argv.first.to_s)}: #{e.message}")
  end
end

MemoryFigures.main(ARGV) if $PROGRAM_NAME == __FILE__
