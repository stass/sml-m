#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# The range in which an RP2040 keeps rows, as a command of smlm reaches it: through the
# chip's loader. A test firmware fills the range with numbered pages, and what it wrote is
# read back by the commands that smlm itself makes.
#
#   ruby tools/board/rp2040_rows.rb --config FILE --firmware DIR --logs DIR
#        --rows-board PROGRAM --slot HEADER
#
# DIR of --firmware holds rp2040_flash_rows.elf; --rows-board is the host's
# tools/smlm/test/rows_board.c, built, which makes each command of the rows' range and has
# to refuse one past it; --slot names the generated header of the slot's format. What the
# range held before is lost. The slot, the store's range and the two units behind the rows'
# have to be as they were: they are read before and behind, each into a temporary file, and
# compared by a digest. The board is left in its loader, with a test's firmware.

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

    # check: what is wrong with the range, or nil, of this run.
    def initialize(rows_board:, places:, check:, **rest)
      super(**rest)
      @rows_board = rows_board
      @places = places
      @check = check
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
      changed = before.keys.reject { behind[_1] == before[_1] }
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

  # Of each firmware: the check behind it, and what else Run.new takes.
  CASES = { "flash_rows" => { check: method(:pages_check) } }.freeze
  # The firmware's own deadline, and the way to its first line.
  DEADLINE = 150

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
