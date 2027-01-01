#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Cuts a Pico's power in the midst of writes and erases of its flash, some thousand times,
# and says whether the flash then held what a memory for kept values has to. The rig, its
# wiring and its two firmwares are in runtime/ports/rp2/cut/README.md.
#
#   ruby tools/board/cut_power.rb --pico FILE --cutter FILE --firmware DIR
#       --cutter-firmware DIR --logs DIR [--cuts N] [--seed N] [--loaded] [--planted]
#
# The two FILEs are board configurations as the runner's (rp2040.rb), each with the line
# of its board's place. With --loaded both boards have their firmwares already, and the
# Pico needs no USB cable. With --planted the Pico gets the firmware that writes a byte more
# than it is asked to, which the run has to end at.
#
# A cut, in order: power on; the range read several times and held against the account;
# an operation chosen and written down; the operation begun and the power cut at a time of
# it; what was measured written down. So whatever a start finds, the log already says what
# was under way: one line of JSON before each cut and one behind it.
#
# The run ends at its first breach, with every page's bytes in the log: exit 1. Exit 0 is
# no breach in all the cuts, of which enough left an operation of each kind half done, and
# enough an erase over a torn write. Exit 2 is a rig that does not work, or too few such
# cuts to say anything.

require "json"
require "optparse"
require_relative "board_locks"
require_relative "board_run"
require_relative "cut_account"
require_relative "cut_plan"
require_relative "rp2040"

module CutPower
  FRAME_BYTES = 32
  READINGS = 3
  # A digest of the whole flash but the range takes most of a second: now and then.
  WHOLE_EVERY = 250
  # Of each kind of operation, the cuts that have to leave a page half done.
  EVIDENCE = 10
  # The cut erases that alone can show a torn write made whole: of a page that held a part
  # of one, which they left neither as it was nor erased.
  OVER_TORN = "erase over a torn write"

  # The rig did not do what was asked: nothing is said of the flash.
  class Trouble < StandardError; end

  # The times of a cut in microseconds behind the lead's mark, nil for what did not come:
  # the order, the operation's beginning and end, and the supply's passing of each level.
  Times = Data.define(:order, :begins, :ended, :v27, :v20, :v10, :gone) do
    def self.read(words) = new(*words.map { _1 == "-" ? nil : Integer(_1, 10) })

    def fall = v20 && v10 && order ? [v20 - order, v10 - order] : nil

    # How long the operation took, if it ended with the flash still alive. Without its state
    # a flash can read as one that is ready.
    def length = begins && ended && (v20.nil? || ended < v20) ? ended - begins : nil
  end

  # The two boards over the cutting board's console: frames there, lines back.
  class Rig
    SECONDS = 3
    LONG_SECONDS = 30 # for an answer of many lines
    MARKS = "\x01\x02\x03"
    LONGEST = 4096

    def initialize(console, clock: ToolRun.method(:now))
      @console = console
      @clock = clock
      @rest = +"".b
    end

    # What the Pico said before is nobody's answer here, nor in off.
    def who = ask("v", /\A\* cut board (\h{8}) (\d+)\z/) {}

    # Power on: the build that the Pico names, and whether its last reset was its supply's.
    def on
      ask("1", /\A\* on \d+\z/)
      heard = line(/\Ahello (\h{8}) (power|other)\z/) {}
      { build: heard[1], power: heard[2] == "power" }
    end

    def off = ask("0", /\A\* off \d+\z/, 8) {}

    # An operation left to end. Its end and how long it masked the interrupts.
    def operate(operation, bytes)
      hand_over(operation, bytes)
      answered(ask(command(operation), ANSWER))
    end

    # The same with the power cut: the times, and the answer if the Pico still gave one.
    def cut(operation, bytes, delay_us)
      hand_over(operation, bytes)
      transmit(format("c %06x", delay_us))
      transmit(command(operation))
      answer = nil
      heard = line(/\A\* cut ((?:\d+|-)(?: (?:\d+|-)){6})\z/, 15) { |other| answer = other&.match(ANSWER) || answer }
      line(/\A\* off \d+\z/, 8) {}
      [Times.read(heard[1].split), answer && answered(answer)]
    end

    # The range's readings, an array of CRC-32 for each, and what lies beside the range.
    def readings(count)
      first = Array.new(CutAccount::UNITS * CutAccount::PAGES)
      changed = []
      beside = {}
      transmit(format("t %02x", count))
      until_ended(CutAccount::UNITS + (count - 1) * first.size + 2) do |heard|
        case heard
        when /\At (0\h)((?: \h{8}){16})\z/ then first[$1.hex * CutAccount::PAGES, CutAccount::PAGES] = $2.split.map(&:hex)
        when /\Ad (0\h) (0\h) (\h{8})\z/ then changed << [$1.hex * CutAccount::PAGES + $2.hex, $3.hex]
        when /\Ao (\h{6}) (\h{8})\z/ then beside["the unit at 0x#{$1}"] = $2.hex
        else raise Trouble, "a reading with the line #{heard.inspect}"
        end
      end
      raise Trouble, "a reading without every unit" if first.include?(nil) || beside.size != 2

      [[first, *changed.map { |place, crc| first.dup.tap { _1[place] = crc } }], beside]
    end

    def whole_flash
      blocks = {}
      transmit("g")
      until_ended(64) do |heard|
        found = heard.match(/\Ag (\h{6}) (\h{8})\z/) or raise Trouble, "a digest with the line #{heard.inspect}"
        blocks["the flash from 0x#{found[1]} on"] = found[2].hex
      end
      blocks
    end

    def page(place)
      unit, page = place.divmod(CutAccount::PAGES)
      [ask(format("p %02x %02x", unit, page), /\Ap (\h{512})\z/)[1]].pack("H*")
    end

    def loader = transmit("b")

    private

    ANSWER = /\A(done|differs|refused) (\h{8})\z/
    private_constant :ANSWER

    def answered(heard) = { end: heard[1].to_sym, masked_us: heard[2].hex }

    def command(operation)
      return format("e %02x", operation.unit) if operation.kind == :erase

      format("w %02x %02x %02x", operation.unit, operation.page, operation.count)
    end

    # The pages on their way first, held to their CRC-32, so that no byte that the line
    # lost is taken for one that the flash lost.
    def hand_over(operation, bytes)
      return if operation.kind == :erase

      transmit(format("l %02x", operation.count))
      frames = bytes.scan(/.{#{FRAME_BYTES}}/mn)
      transmit(format("d %02x", frames.size))
      @console.write(frames.join)
      heard = line(/\Al (\h{8})\z/)
      raise Trouble, "the pages did not reach the Pico as they were sent" unless heard[1].hex == Zlib.crc32(bytes)
    end

    # A command, and the CRC-32 by which the Pico knows it for whole.
    def transmit(text)
      command = text.ljust(FRAME_BYTES - 8)
      @console.write(command + format("%08x", Zlib.crc32(command)))
    end

    def ask(text, form, seconds = SECONDS, &)
      transmit(text)
      line(form, seconds, &)
    end

    # Hands the block the lines of an answer, at most limit of them, up to the one that
    # says how many they were.
    def until_ended(limit)
      ends = @clock.call + LONG_SECONDS
      (0..limit).each do |count|
        heard = next_line(ends)
        raise Trouble, "a line of the Pico's came damaged" if heard.nil?

        unless (ended = heard.match(/\Aended (\h{8})\z/))
          yield heard
          next
        end
        return if ended[1].hex == count

        raise Trouble, "#{count} lines came of #{ended[1].hex}"
      end
      raise Trouble, "an answer of more than #{limit} lines"
    end

    # The line of that form. Others before it go to the block, a damaged one as nil, or are
    # trouble.
    def line(form, seconds = SECONDS)
      ends = @clock.call + seconds
      loop do
        heard = next_line(ends, form)
        found = heard&.match(form)
        return found if found
        raise Trouble, heard ? "the rig said #{heard.inspect}" : "a line of the Pico's came damaged" unless block_given?

        yield heard
      end
    end

    # The next line that is not empty: the cutting board's own as it stands, and one of the
    # Pico's without the CRC-32 behind it, or nil where that is not the line's.
    def next_line(ends, form = nil)
      text = raw_line(ends, form) while text.nil? || text.empty?
      return text if text.start_with?("* ")

      check = text.slice!(-9..)
      text if check == format(" %08x", Zlib.crc32(text))
    end

    def raw_line(ends, form)
      until (at = @rest.index("\n"))
        left = ends - @clock.call
        raise Trouble, "the rig said nothing#{" of the form #{form.source}" if form}" unless left.positive?

        got = @console.read([left, 0.5].min)
        raise Trouble, "the cutting board went away" if got.nil?

        @rest << got.delete(MARKS)
        raise Trouble, "the rig says a line without an end" if @rest.bytesize > LONGEST && !@rest.include?("\n")
      end
      @rest.slice!(0..at).chomp("\n")
    end
  end

  # A run of cuts over a rig. log: what takes a line of JSON; say: what takes a person's.
  class Run
    # Starts that said nothing before the Pico is taken for one that does not start.
    TRIES = 3
    FALL_US = [4000, 7000].freeze # before the first cut has measured it

    attr_reader :account

    def initialize(rig, log:, say:, seed:, build: nil)
      @rig = rig
      @log = log
      @say = say
      @build = build
      @account = CutAccount::Account.new
      @plan = CutPlan::Plan.new(@account, seed)
      @falls = []
      @left = [:erase, *CutPlan::TURNS.grep(Integer)].uniq.to_h { [kind_name(_1), Hash.new(0)] }
      @over_torn = 0
      @lengths = Hash.new { |lengths, kind| lengths[kind] = [] }
      @cuts = 0
      @under_way = nil
    end

    # The findings that ended the run: none after cuts cuts without a breach.
    def call(cuts)
      (1..cuts).each do |number|
        findings = start(whole: (number % WHOLE_EVERY) == 1)
        return breach(findings) unless findings.empty?

        findings = one_cut(number)
        return breach(findings) unless findings.empty?

        @say.call(summary) if (number % 100).zero?
      end
      findings = start(whole: true)
      findings.empty? ? [] : breach(findings)
    end

    def summary
      kinds = @left.map do |kind, left|
        "#{kind}: #{left[:old]} left the old, #{left[:part]} a page half done, " \
          "#{left[:between]} some pages old and some new, #{left[:new]} the new"
      end
      longest = @lengths.map { |kind, all| "#{kind} #{all.max} us" }
      "#{@cuts} cuts; #{kinds.join('; ')}; " \
        "#{@over_torn} erases over a torn write left its page half done; " \
        "#{@account.moved} pages with a cut write changed behind a later operation on their unit; " \
        "from the order to 2.0 V #{fall.first} us and to 1.0 V #{fall.last} us; " \
        "longest: #{longest.empty? ? 'none ended' : longest.join(', ')}"
    end

    # The kinds of operation of which too few cuts left a page half done: without them a run
    # with no breach says nothing.
    def unproved = half_done.select { |_, cuts| cuts < EVIDENCE }.keys

    # What a run without a breach says of each kind, with 95 in 100 certainty.
    def says
      half_done.map { |kind, cuts| "#{kind}: #{cuts} cuts left a page half done, so fewer than 3 in #{cuts} such cuts break a rule" }
    end

    private

    # The cuts of each kind that left a page half done.
    def half_done = @left.transform_values { _1[:part] }.merge(OVER_TORN => @over_torn)

    # Power on, and the judgment of what the flash holds.
    def start(whole:)
      @log.call(start: wake)
      findings = judge(READINGS)
      return findings unless whole && findings.empty?

      @account.judge_rest(@rig.whole_flash)
    end

    # The judgment of what count readings say, written down.
    def judge(count)
      readings, beside = @rig.readings(count)
      bytes = @account.unnamed(readings).to_h { [_1, @rig.page(_1)] }
      learn(readings.first)
      findings = @account.judge(readings, bytes) + @account.judge_rest(beside)
      @log.call(torn: bytes.to_h { |place, page| [place, page.unpack1("H*")] }, findings: findings.map(&:to_s))
      findings
    end

    def wake
      tries = 0
      begin
        hello = @rig.on
      rescue Trouble => e
        raise Trouble, "#{e.message}, on #{TRIES} starts: it may be that the Pico does not start any more" if (tries += 1) == TRIES

        @rig.off
        retry
      end
      raise Trouble, "the Pico runs the build #{hello[:build]} and not #{@build}" if @build && hello[:build] != @build
      # The first start may follow a load; every later one follows a cut.
      raise Trouble, "the Pico came back by another reset than its supply's: that was no power cut" if @cuts.positive? && !hello[:power]

      hello
    end

    # What the cut before left of its operation's pages, which says when to cut next.
    def learn(reading)
      return unless @under_way

      operation = @under_way
      @under_way = nil
      pages = operation.places.map { [reading[_1], @account.pages[_1]] }
      left = if pages.all? { |crc, page| crc == page.intended } then :new
             elsif pages.all? { |crc, page| crc == page.before } then :old
             elsif pages.all? { |crc, page| [page.before, page.intended].include?(crc) } then :between
             else :part
             end
      @left[kind_of(operation)][left] += 1
      @over_torn += 1 if pages.any? { |crc, page| page.torn_before? && ![page.before, page.intended].include?(crc) }
      @plan.times(operation).heard(left)
      @log.call(left:)
    end

    def one_cut(number)
      before, operation = @plan.next
      before.each do |first|
        findings = @account.ended(first, differs: uncut(first) == :differs)
        # Read before the cut, so that what this operation did is not taken for the cut's.
        findings += judge(1) if findings.empty?
        return findings unless findings.empty?
      end
      cut_in(number, operation)
    end

    def uncut(operation)
      @log.call(uncut: operation.to_h)
      answer = @rig.operate(operation, bytes(operation))
      raise Trouble, "the Pico refused #{operation}" if answer[:end] == :refused

      heard_length(operation, answer[:masked_us])
      answer[:end]
    end

    # Cuts an operation. However it ended, the account takes it for one that was cut.
    def cut_in(number, operation)
      raise Trouble, "3.3 V takes #{fall.last} us to fall to 1.0 V, and the Pico waits no longer than that before an operation" if fall.last > CutPlan::SLOWEST_US

      delay = @plan.times(operation).next(fall)
      @log.call(cut: number, operation: operation.to_h, delay_us: delay, before: operation.places.map { @account.pages[_1].to_h })
      times, answer = @rig.cut(operation, bytes(operation), delay)
      @log.call(times: times.to_h, answer:)
      raise Trouble, "the operation #{operation} was not cut" if times.order.nil? || times.gone.nil?
      raise Trouble, "the Pico waits #{times.begins} us before an operation, and not #{CutPlan::LEAD_US}" if times.begins && (times.begins - CutPlan::LEAD_US).abs > 1000

      @cuts += 1
      @falls << times.fall if times.fall
      heard_length(operation, times.length) if times.length
      @under_way = operation
      @account.cut(operation)
      []
    end

    def heard_length(operation, length_us)
      all = @lengths[kind_of(operation)] << length_us
      @plan.times(operation).typical_us = all.last(20).sort[all.last(20).size / 2]
    end

    def kind_of(operation) = kind_name(operation.kind == :erase ? :erase : operation.count)
    def kind_name(kind) = kind == :erase ? "erase" : "write of #{kind}"
    def bytes(operation) = operation.kind == :erase ? "" : operation.places.map { operation.intended(_1) }.join

    def fall
      return FALL_US if @falls.empty?

      last = @falls.last(21)
      [0, 1].map { |i| last.map { _1[i] }.sort[last.size / 2] }
    end

    # Every page's bytes, before anything else is done to the flash.
    def breach(findings)
      pages = (0...CutAccount::UNITS * CutAccount::PAGES).to_h { [_1, @rig.page(_1).unpack1("H*")] }
      @log.call(breach: findings.map(&:to_s), pages:)
      findings
    rescue Trouble => e
      @log.call(breach: findings.map(&:to_s), pages: "not read: #{e.message}")
      findings
    end
  end

  # Loads a firmware for the rig as the runner loads a test's, and asks it for no run.
  class Loading < Rp2040::Run
    def initialize(has_console:, **rest)
      super(**rest)
      @has_console = has_console
    end

    private

    # The path of its console, or :loaded for a firmware that shows none.
    def on_board(_build)
      board = one_board
      unless board.bootsel?
        ask
        raise BoardRun::Refusal, "the board does not give its firmware up" unless wait_for_bootsel(board, Rp2040::RETURN_SECONDS)
      end
      board = one_board
      raise BoardRun::Refusal, "the load failed" unless command(:load, "load", "-v", "-x", @elf, "-t", "elf")

      @has_console ? console_path(board) : :loaded
    end
  end

  module_function

  def load(config, elf, logs, has_console:)
    got = Loading.new(config:, elf:, logs:, has_console:).call
    raise Trouble, "#{File.basename(elf)} was not loaded: #{got.respond_to?(:why) ? got.why : 'no console came'}" unless got.is_a?(String) || got == :loaded

    got
  end

  def options(argv)
    given = { cuts: 3000, seed: 1, loaded: false, planted: false }
    OptionParser.new do |o|
      o.on("--pico FILE") { given[:pico] = _1 }
      o.on("--cutter FILE") { given[:cutter] = _1 }
      o.on("--firmware DIR") { given[:firmware] = _1 }
      o.on("--cutter-firmware DIR") { given[:cutter_firmware] = _1 }
      o.on("--logs DIR") { given[:logs] = _1 }
      o.on("--cuts N", Integer) { given[:cuts] = _1 }
      o.on("--seed N", Integer) { given[:seed] = _1 }
      o.on("--loaded") { given[:loaded] = true }
      o.on("--planted") { given[:planted] = true }
    end.parse!(argv)
    missing = %i[pico cutter firmware cutter_firmware logs].reject { given.key?(_1) }
    missing.delete(:pico) if given[:loaded]
    raise OptionParser::MissingArgument, missing.join(", ") unless missing.empty?
    raise OptionParser::InvalidArgument, "--cuts" unless given[:cuts].positive?

    given
  end

  # The console of the cutting board that has its firmware already.
  def console_of(config)
    chip = Rp2Chips::RP2350_ARM
    Rp2040Host.console(ToolRun.run(Rp2040Host::CONSOLE, Rp2040::STEP.fetch(:list)), chip, at: config.location) or
      raise Trouble, "no cutting board shows a console"
  end

  def main(argv)
    given = options(argv)
    BoardRun.logs_checked(given[:logs])
    elf = File.join(given[:firmware], given[:planted] ? "rp2040_seed_cut_spills.elf" : "rp2040_cut_pico.elf")
    cutter = Rp2040.config(File.binread(given[:cutter]))
    path = given[:loaded] ? console_of(cutter) : load(cutter, File.join(given[:cutter_firmware], "rp2350_cut_board.elf"), given[:logs], has_console: true)
    load(Rp2040.config(File.binread(given[:pico])), elf, given[:logs], has_console: false) unless given[:loaded]
    cut(path, given, BoardRun.build_of(elf))
  rescue Trouble, BoardRun::Refusal, OptionParser::ParseError, SystemCallError, IOError => e
    warn "cut_power.rb: #{e.message}"
    2
  end

  def cut(path, given, build)
    name = File.join(given[:logs], "cuts-#{Time.now.utc.strftime('%Y%m%dT%H%M%SZ')}.jsonl")
    console = SerialConsole.open(path)
    File.open(name, "w") do |file|
      file.sync = true
      log = ->(line) { file.puts(JSON.generate(line)) }
      rig = Rig.new(console)
      log.call(seed: given[:seed], cuts: given[:cuts], cutter: rig.who[1], pico: build)
      rig.off
      run = Run.new(rig, log:, say: method(:puts), seed: given[:seed], build:)
      findings = run.call(given[:cuts])
      puts run.summary, "the log: #{name}"
      next breach(findings) unless findings.empty?

      # Without a breach the Pico waits in its loader for its next firmware.
      rig.loader
      no_breach(run)
    rescue Trouble => e
      log.call(trouble: e.message)
      raise
    end
  ensure
    console&.close
  end

  def breach(findings)
    findings.each { puts "BREACH #{_1}" }
    1
  end

  def no_breach(run)
    unless run.unproved.empty?
      warn "cut_power.rb: no breach, and nothing proved: fewer than #{EVIDENCE} cuts left a page half done by #{run.unproved.join(', ')}"
      return 2
    end
    puts "no breach", *run.says
    0
  end
end

exit CutPower.main(ARGV) if $PROGRAM_NAME == __FILE__
