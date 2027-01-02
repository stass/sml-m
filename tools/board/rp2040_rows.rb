#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# The range in which an RP2040 keeps rows, as a command of smlm reaches it: through the
# chip's loader. Two test firmwares fill the range, the first with numbered pages and the
# second with numbered rows by the log itself, and what each wrote is read back by the
# commands that smlm itself makes.
#
#   ruby tools/board/rp2040_rows.rb --config FILE --firmware DIR --logs DIR
#        --rows-board PROGRAM --slot HEADER
#
# DIR of --firmware holds rp2040_flash_rows.elf and rp2040_rows.elf; --rows-board is the
# host's tools/smlm/test/rows_board.c, built, which makes each command of the rows' range,
# has to refuse one past it, and says what rows a range holds; --slot names the generated
# header of the slot's format. What the range held before is lost. The slot, the store's
# range and the two units behind the rows' have to be as they were, but for the store's
# range behind the second firmware, which writes it too: they are read before and behind,
# each into a temporary file, and compared by a digest. The board is left in its loader,
# with a test's firmware.

require "digest"
require "optparse"
require "tmpdir"
require_relative "rp2040"

module Rp2040Rows
  # The places that the header states: the first bytes of the slot and of the store's range,
  # which the rows' follows, and that range.
  Places = Data.define(:slot, :store, :rows, :units, :unit_bytes, :page_bytes) do
    def self.read(text)
      figure = ->(name) { Integer(text[/^#define\tSMLM_SLOT_RP2040_#{name}\t+(\w+)$/, 1]) }
      new(slot: figure["HEADER_ADDRESS"], store: figure["STORE_ADDRESS"], rows: figure["ROWS_ADDRESS"],
          units: figure["ROWS_UNITS"], unit_bytes: figure["ERASE_BYTES"],
          page_bytes: figure["WRITE_BYTES"])
    end

    # What lies beside the range behind the firmware, up to the end of a Pico's flash.
    def beside = { slot: [slot, store], store: [store, rows], last: [rows + (units * unit_bytes), FLASH_END] }
  end

  FLASH_END = 0x1020_0000

  # A run of the test firmware, and behind it a check of the range through the loader.
  class Run < Rp2040::Run
    READ_SECONDS = 90
    ERASE_SECONDS = 20

    attr_reader :wrong, :places

    # check: what is wrong with the range, or nil, of this run. writes_store: the firmware
    # writes the store's range itself.
    def initialize(rows_board:, places:, check:, writes_store: false, **rest)
      super(**rest)
      @rows_board = rows_board
      @places = places
      @check = check
      @writes_store = writes_store
      @wrong = "the range was not looked at"
    end

    # The words of smlm's command, or nil where it makes none.
    def words(act, *units)
      made = ToolRun.run([@rows_board, act, @seen.bus.to_s, @seen.address.to_s, *units.map(&:to_s)], 10)
      made.output.lines(chomp: true) if made.ok?
    end

    # The bytes of count units from first on and the seconds that the read took; nil unless
    # the loader handed over as many as there are.
    def read(first, count)
      Dir.mktmpdir("rows") do |dir|
        path = File.join(dir, "rows.bin")
        seconds = send_rows(READ_SECONDS, "read", first, count, path) or return nil
        bytes = File.binread(path)
        [bytes, seconds] if bytes.bytesize == count * @places.unit_bytes
      end
    end

    # The seconds of an erase of a unit, or nil. The host's list has to show the one board.
    def erase(unit)
      one_board
      @changed = true
      send_rows(ERASE_SECONDS, "erase", unit)
    end

    # Keeps the bytes of a range that is wrong beside the run's log.
    def keep(bytes) = File.binwrite(File.join(@logs, "#{BoardRun.log_stem(@elf)}-range.bin"), bytes)

    # The lines of the rows that the bytes of a whole range hold, by smlm's own reader. What
    # a firmware's range held stays beside the run's log.
    def rows_of(bytes, name)
      Dir.mktmpdir("rows") do |dir|
        path = File.join(dir, "rows.bin")
        File.binwrite(path, bytes)
        csv = File.join(@logs, "#{BoardRun.log_stem(@elf)}-#{name}.csv")
        read = File.open(csv, "wb") { |to| ToolRun.run([@rows_board, "rows", path], 30, copy_to: to) }
        File.readlines(csv, chomp: true) if read.ok?
      end
    end

    private

    def on_board(build)
      board = one_board
      unless board.bootsel?
        ask
        return ended(:needs_hand, "the firmware the board ran did not give it up") unless wait_for_bootsel(board, Rp2040::RETURN_SECONDS)
      end
      before = beside or return ended(:bootsel, "the flash beside the range was not read")
      report = super
      @wrong = looked_at(before) if report.passed? && report.session.state == :bootsel
      report
    end

    # What is wrong behind a firmware that has passed: what it changed beside the range, then
    # the check's own finding, then what the check's commands changed there.
    def looked_at(before)
      behind = beside or return "the flash beside the range was not read"
      changed = before.keys.reject { behind[_1] == before[_1] || (@writes_store && _1 == :store) }
      return "the firmware has changed the flash at #{changed.join(' and ')}" if changed.any?

      @check.call(self) || ("the loader's commands have changed the flash beside the range, or it was not read" if beside != behind)
    end

    # A digest of each part of the flash beside the range; nil if one was not read.
    def beside
      digests = @places.beside.transform_values do |from, to|
        with_file("") do |path|
          next unless command(:save, "save", "-r", format("0x%08x", from), format("0x%08x", to), path)

          Digest::SHA256.file(path).hexdigest if File.size(path) == to - from
        end
      end
      digests if digests.values.all?
    end

    # smlm's command, carried out: its seconds, or nil.
    def send_rows(seconds, *command)
      argv = words(*command) or return nil
      began = @clock.call
      outcome = tool([@config.picotool, *argv[1..]], seconds)
      @transcript.tool(outcome)
      @clock.call - began if outcome.ok?
    end
  end

  module_function

  # What test_flash.c leaves in a unit: each page numbered, the first unit in its second turn.
  def numbered(unit, places)
    pages = places.unit_bytes / places.page_bytes
    turn = unit.zero? ? 1 : 0
    Array.new(pages) do |page|
      number = (turn << 16) | ((unit * pages) + page)
      Array.new(places.page_bytes / 4) { |i| (number + (i * 0x0101_0101)) & 0xFFFF_FFFF }.pack("V*")
    end.join
  end

  # The pages of test_flash.c are there, and units erased from the range's end are erased
  # alone.
  def pages_check(run)
    places = run.places
    return "smlm makes a command past the range" if run.words("read", 0, places.units + 1, "past") || run.words("erase", places.units)

    wanted = Array.new(places.units) { numbered(_1, places) }
    bytes, seconds = run.read(0, places.units)
    return "the range was not read whole" unless bytes

    puts format("the whole range, %d bytes, read through the loader in %.2f s", bytes.bytesize, seconds)
    other = (0...places.units).find { bytes.byteslice(_1 * places.unit_bytes, places.unit_bytes) != wanted[_1] }
    if other
      run.keep(bytes)
      return "unit #{other} does not hold what the firmware wrote"
    end

    erased_from_the_end(run, wanted, 2) || ("an erase changed another unit" if run.read(0, places.units)&.first != wanted.join)
  end

  # The last count units, one after another from the end, each of which has to read erased.
  def erased_from_the_end(run, wanted, count)
    places = run.places
    (places.units - 1).downto(places.units - count) do |unit|
      seconds = run.erase(unit) or return "the loader did not erase unit #{unit}"
      wanted[unit] = "\xFF".b * places.unit_bytes
      return "unit #{unit} does not read erased" if run.read(unit, 1)&.first != wanted[unit]

      puts format("unit %d erased through the loader in %.2f s, and reads erased", unit, seconds)
    end
    nil
  end

  ROW_PAGES = 15 # of a unit, behind its head
  ROWS = 16      # of a page

  # The rows of test_rows_board.c, as many as pages have room for: a start's first ones have
  # 1, 2, 4 and 8 rows, and each later one sixteen.
  def rows_in(pages) = [1, 3, 7, 15][pages - 1] || (15 + (ROWS * (pages - 4)))

  # What is wrong with the lines of a range whose first units are full, or nil.
  def numbered_rows(lines, units)
    return "the range's rows were not read" unless lines
    return "the range says #{[lines.first, lines.last].inspect}" unless
      lines.first == "table board pauses number held_us" && lines.last == "passed over 0"

    rows = lines[1...-1].map { _1.split(",").map { |cell| Integer(cell, 10) } }
    wrong = rows.each_with_index.find { |(start, _, missing, number, _), i| [start, missing, number] != [1, 0, i] }
    return "row #{wrong[1]} reads #{wrong[0].inspect}" if wrong

    "#{rows.size} rows, not #{rows_in(units * ROW_PAGES)}" if rows.size != rows_in(units * ROW_PAGES)
  end

  # A write keeps the handlers off for less, and an erase for more.
  AN_ERASE_US = 10_000

  def say_pauses(lines)
    held = lines[1...-1].map { Integer(_1[/\d+\z/], 10) }.select(&:positive?)
    held.partition { _1 > AN_ERASE_US }.zip(%w[erases writes]) do |pauses, name|
      sorted = pauses.sort
      puts "#{pauses.size} #{name}: #{sorted.first} us the shortest, #{sorted[sorted.size / 2]} the median, #{sorted.last} the longest" if sorted.any?
    end
  end

  # Every row of test_rows_board.c is there, and behind a clear that ends after two units
  # the rows of the others are.
  def rows_check(run)
    places = run.places
    bytes, seconds = run.read(0, places.units)
    return "the range was not read whole" unless bytes

    puts format("the whole range, %d bytes, read through the loader in %.2f s", bytes.bytesize, seconds)
    lines = run.rows_of(bytes, "full")
    wrong = numbered_rows(lines, places.units) and return wrong

    puts "#{lines.size - 2} rows, each in its place"
    say_pauses(lines)
    erased_from_the_end(run, Array.new(places.units), 2) ||
      run.read(0, places.units).then { |rest, _| numbered_rows(rest && run.rows_of(rest, "cleared"), places.units - 2) }
  end

  # Of each firmware: the check behind it, and what else Run.new takes.
  CASES = { "flash_rows" => { check: method(:pages_check) }, "rows" => { check: method(:rows_check), writes_store: true } }.freeze
  # The longer of the firmwares' own deadlines, and the way to its first line.
  DEADLINE = 330

  def main(argv)
    options = {}
    OptionParser.new { |o| %w[config firmware logs rows-board slot].each { |name| o.on("--#{name} VALUE") { options[name] = _1 } } }.parse!(argv)
    abort "rp2040_rows.rb: give --config, --firmware, --logs, --rows-board and --slot" unless options.size == 5

    config = Rp2040.config(BoardRun.config_text(options["config"]))
    places = Places.read(File.read(options["slot"]))
    done = CASES.map do |name, kase|
      run = Run.new(**kase, rows_board: File.expand_path(options["rows-board"]), places:, config:, logs: options["logs"],
                    elf: File.join(options["firmware"], "rp2040_#{name}.elf"), deadline: DEADLINE)
      report = run.call
      puts Rp2040.describe(report), "== rp2040_#{name}: #{run.wrong ? "WRONG: #{run.wrong}" : 'as expected'}"
      report.passed? && run.wrong.nil?
    end
    done.all? ? 0 : 1
  end
end

exit Rp2040Rows.main(ARGV) if $PROGRAM_NAME == __FILE__
