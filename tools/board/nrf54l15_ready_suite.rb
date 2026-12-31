#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# The nRF54L15-PDK's cases of the ready-made firmware: programs that smlm puts on the
# board over its serial port, takes off it and is cut off with, and what the firmware
# says of itself behind each.
#
#   ruby tools/board/nrf54l15_ready_suite.rb --config FILE --firmware DIR
#        --logs DIR --smlm PROGRAM --smlmc PROGRAM --images DIR [--loads N]
#        [--cases NAME,...]
#
# DIR of --firmware holds nrf54l15_ready*.hex with the builds beside them, and --images
# the programs that the build compiled, pdk_* for this board alone. --loads has the case of
# whole loads put each program on the board N times. The firmware is installed through
# the debug probe, and nothing else goes through it but resets and readings of flash.
# The verdict of a case is the board's report on the console, not an exit status alone.
# The suite leaves the board with the firmware and no program.
#
# The debug chip keeps bytes that came while nobody had the port open, so what is
# heard first may be older than the board's state: each reading drops what comes in
# its first moments.

require "digest"
require "fileutils"
require "optparse"
require_relative "nrf54l15"
require_relative "program_text"
require_relative "target_text"

module Nrf54l15Ready
  class Failed < StandardError; end

  BAUD = "1000000"
  STORAGE = (0x174000...0x17D000).step(0x1000).freeze
  # What smlm listens for a board, three intervals of the board's report.
  LISTENS = 3
  SECONDS = { install: 200, reset: 30, read: 60, smlm: 60, hears: 6, fails: 20 }.freeze
  # The programs that are loaded whole and timed, by the characters of a text that each
  # holds, with the most seconds that smlm run takes for one: a command whose request was
  # lost takes longer, and most that lost an answer do.
  SIZES = { 1_000 => 2.5, 10_000 => 2.7, 100_000 => 5.0 }.freeze
  # The program that takes long enough to load to have something done to it meanwhile.
  LONG = SIZES.keys.last
  # A program that says its first draw again and again, and the starts whose draws are compared.
  DRAWS = <<~SML
    fun say draw = (Log.line draw; Process.sleep (Time.fromMilliseconds 500); say draw)

    fun main () = say ("drew " ^ Int.toString (Random.below 1000000))
  SML
  STARTS = 10
  # What the names of the programs that the suite writes begin with.
  BUILT = "built_"
  # What a computer may do to the line: bytes at another rate, zeros at one so low that
  # each is a break of the line, and bytes that say nothing at the console's own.
  NOISES = [["115200", nil], ["9600", "\0"], [BAUD, nil]].freeze
  NOISE_SECONDS = 3

  Run = Data.define(:text, :ok, :seconds)

  module_function

  # The whole reports among a console's lines, each from the line that opens it to its
  # last, without the empty ones between them and without what a program says.
  def reports(lines)
    open = nil
    ProgramText.split(lines).first.each_with_object([]) do |line, found|
      open = [] if line.match?(/\A(?:smlmicro|result) /)
      open&.push(line) unless line.empty?
      next unless line == "end" && open

      found << open
      open = nil
    end
  end

  # What a line of the load mode says brought it, or nil for another line.
  def brought_by(line) = line[/\Aloader \h{8} \h{8} (\w+) \h{8} /, 1]

  # The number that a start behind a reset says it drew.  Lines ahead of its first report
  # may be an earlier start's.
  def drawn(lines)
    own = lines.drop_while { !_1.start_with?("smlmicro ") }
    ProgramText.split(own).last.filter_map { _1.text&.slice(/\Adrew (\d+)\z/, 1) }.last
  end

  def digest_of(report) = report.filter_map { _1[/\Apresent (\h{64})\z/, 1] }.first

  # A program that holds a text of so many characters and has an LED follow it.
  def sized_program(size)
    random = Random.new(size)
    text = Array.new(size) { random.rand(2) }.join.scan(/.{1,70}/).join("\\\n  \\")
    <<~SML
      val table =
        "#{text}"

      fun follow (led, n) =
        (Pin.set (led, String.sub (table, n) = #"1");
         Process.sleep (Time.fromMilliseconds 100);
         follow (led, if n + 1 = String.size table then 0 else n + 1))

      fun main ({led : Pin.output}, _) = follow (led, 0)
    SML
  end

  # The board: its probe, its console and the smlm that loads it.
  class Board
    def initialize(config, smlm, log)
      @config = config
      @smlm = smlm
      @log = log
    end

    def probe_rs(command, seconds, *rest)
      run(["probe-rs", command, *Nrf54l15::CHIP, "--probe", @config.probe, *rest], seconds)
    end

    def install(hex)
      probe_rs("download", SECONDS[:install], "--disable-double-buffering", "--binary-format", "hex", hex)
        .then { raise Failed, "the firmware was not installed" unless _1.ok }
      restart
    end

    def restart = probe_rs("reset", SECONDS[:reset]).ok || raise(Failed, "the board was not reset")

    # probe-rs moves the reset pin only to connect while it is held, and the chip then
    # answers no debugger: the command fails, and the board has been reset.
    def reset_by_pin = probe_rs("reset", SECONDS[:reset], "--connect-under-reset")

    def flash_holds?(hex)
      ProbeRs.verify_verdict(probe_rs("verify", SECONDS[:install], "--binary-format", "hex", hex).text) == :match
    end

    # The storage's words, read a unit at a time.
    def storage
      STORAGE.flat_map do |address|
        read = probe_rs("read", SECONDS[:read], "b32", format("0x%x", address), "1024")
        words = read.text.scan(/^\h{8}:((?: \h{8})+)/).flat_map { _1.first.split }
        raise Failed, "the storage was not read" unless read.ok && words.size == 1024

        words
      end
    end

    # Named by its port, since other boards may be attached.
    def smlm(command, *rest, seconds: SECONDS[:smlm]) = run([@smlm, command, "--board", @config.console, *rest], seconds)

    # The lines of the console, given to the block until it takes them or the time ends.
    def hear(seconds)
      console = SerialConsole.open(@config.console, baud: BAUD)
      console.read(0.05)
      kept = "".b
      ends = ToolRun.now + seconds
      while (left = ends - ToolRun.now).positive?
        got = console.read([left, 0.1].min)
        raise Failed, "the console went away" if got.nil?

        @log.write(TargetText.new(got).escaped, "\n") unless got.empty?
        kept << got
        found = yield(kept.lines.select { _1.end_with?("\n") }.map(&:chomp))
        return found if found
      end
      nil
    ensure
      console&.close
    end

    # Writes the byte, or bytes of every sort, for the time of a noise.
    def disturb(baud, byte)
      console = SerialConsole.open(@config.console, baud:)
      bytes = byte ? byte * 960 : Random.new(1).bytes(4096)
      ends = ToolRun.now + NOISE_SECONDS
      console.write(bytes) while ToolRun.now < ends
    rescue IOError
      @log.puts "the port has all that it takes" # a slow line is behind for seconds
    ensure
      @log.puts "disturbed at #{baud} baud"
      console&.close
    end

    # What the block gives while this program has the port open.
    def beside_open_console
      console = SerialConsole.open(@config.console, baud: BAUD)
      yield
    ensure
      console&.close
    end

    def port_in_use?
      SerialConsole.open(@config.console, baud: BAUD).close
      false
    rescue Errno::EBUSY
      true
    end

    def report
      hear(SECONDS[:hears]) { Nrf54l15Ready.reports(_1).last } || raise(Failed, "no whole report")
    end

    private

    def run(argv, seconds)
      from = ToolRun.now
      outcome = ToolRun.run(argv, seconds)
      took = ToolRun.now - from
      @log.puts "$ #{argv.map { File.basename(_1) }.join(' ').gsub(@config.probe, 'PROBE')}: #{outcome.ending}, #{took.round(2)} s"
      ToolRun.lines(outcome.output).each { @log.puts "  #{TargetText.new(_1).escaped}" }
      Run.new(outcome.output, outcome.ok?, took)
    end
  end

  # The cases, in their order; each raises Failed.
  class Suite
    CASES = %i[installed five_runs over_a_program stopped resets flash_kept cut_off noise radio resets_on_air beside_programs one_holder
               whole_loads chance hangs halts asserts].freeze
    # Programs that wait, never yield, fail at every start, have ended, and use the radio.
    BESIDE = %w[pdk_blink spin fault pdk_nothing pdk_lamp].freeze

    def initialize(board, options)
      @board = board
      @options = options
      @notes = []
    end

    attr_reader :notes

    def installed
      @board.install(firmware(""))
      holds(nil)
    end

    def five_runs = 5.times { load(image("blink")) }

    def over_a_program
      load(image("lamp"))
      load(image("nothing"))
      load(image("blink"))
    end

    def stopped
      load(image("blink"))
      stop
    end

    # A program starts again behind a reset of either kind, and none does after a stop.
    def resets
      %i[restart reset_by_pin].each do |reset|
        load(image("blink"))
        @board.public_send(reset)
        holds(image("blink"), opened_by: "smlmicro")
        stop
        @board.public_send(reset)
        holds(nil, opened_by: "smlmicro")
      end
    end

    # The file that installs the firmware has the empty header's unit too, which a load
    # writes: the same reading tells that apart.
    def flash_kept
      before = @board.storage
      load(image("blink"))
      expect(!@board.flash_holds?(firmware("")), "a load did not show in the slot")
      expect(@board.flash_holds?(File.join(@options[:firmware], "nrf54l15_ready/zephyr/zephyr.hex")),
             "the firmware's range changed")
      expect(@board.storage == before, "the storage changed")
      stop
    end

    # The command is killed in the middle of the transfer: the board is found in its
    # load mode; a reset ends that with no program; and a whole load goes through.
    def cut_off
      long = sized(LONG)
      load(image("blink"))
      [2.0, 2.5, 3.0].each do |seconds|
        @board.smlm("run", long, seconds:)
        by = @board.hear(SECONDS[:hears]) { |lines| lines.filter_map { Nrf54l15Ready.brought_by(_1) }.first }
        expect(by == "request", "cut off after #{seconds} s: not in the load mode of a request")
        @board.restart
        holds(nil)
        @board.smlm("run", long, seconds:)
        load(image("blink"))
      end
    end

    # Through each noise the program runs on in the same start, and the next command is
    # heard; and so it is in the load mode.
    def noise
      NOISES.each do |baud, byte|
        load(image("blink"))
        @board.disturb(baud, byte)
        holds(image("blink"), opened_by: "result")
        @board.smlm("run", sized(LONG), seconds: 2.5)
        @board.disturb(baud, byte)
        load(image("blink"))
      end
    end

    def radio
      load(image("lamp"))
      advertises
      load(image("blink"))
      expect(@board.report.include?("silent"), "a program without the radio has it on")
    end

    # A program that advertises does so again behind a reset of either kind.
    def resets_on_air
      %i[restart reset_by_pin].each do |reset|
        load(image("lamp"))
        advertises
        @board.public_send(reset)
        holds(image("lamp"), opened_by: "smlmicro")
        advertises
      end
      stop
    end

    # Beside no program and beside each of them the board says who it is, unasked, and
    # hears a command at once.
    def beside_programs
      stop
      [nil, *BESIDE].each do |program|
        put(image_named(program)) if program
        expect(@board.hear(LISTENS) { |lines| lines.any?(/\A(?:smlmicro|result) .* nRF54L15-PDK\z/) },
               "beside #{program || 'no program'} the board did not say who it is")
        expect(load(image("nothing")) <= SIZES.values.first, "beside #{program || 'no program'} smlm had to ask again")
      end
    end

    # Whoever has the port open has the board: smlm sends nothing past this program, nor
    # does this program get the port of an smlm that loads.
    def one_holder
      load(image("blink"))
      run = @board.beside_open_console { @board.smlm("run", image("nothing")) }
      expect(!run.ok && run.text.include?("is in use by another program"), "smlm took a port that is in use")
      holds(image("blink"), opened_by: "result")
      long = sized(LONG)
      loading = Thread.new { @board.smlm("run", long) }
      sleep 2 # of the four that it takes
      refused = @board.port_in_use?
      expect(loading.value.ok, "smlm run failed beside another program's opening")
      expect(refused, "a port that smlm loads through was opened")
      holds(long)
    end

    def whole_loads
      SIZES.each do |size, most|
        times = Array.new(@options[:loads]) { load(sized(size)) }.sort
        @notes << format("%d bytes: %d loads, %.2f s at the median, %.2f to %.2f", File.size(sized(size)), times.size,
                         times[times.size / 2], times.first, times.last)
        late = times.count { _1 > most }
        expect(late.zero?, "#{late} of #{times.size} loads of #{size} characters took longer than #{most} s")
      end
      stop
    end

    # Two starts may rightly draw the same number, and not all of them.
    def chance
      load(built("draws", DRAWS))
      first = Array.new(STARTS) { drawn_behind_a_reset }
      @notes << "first draws of #{STARTS} starts, #{first.uniq.size} different: #{first.join(', ')}"
      expect(first.uniq.size > 1, "each of #{STARTS} starts drew #{first.first}")
      stop
    end

    def hangs = failing("_busy")
    def halts = failing("_halted")
    def asserts = failing("_asserts")

    private

    def failing(kind)
      @board.install(firmware(kind))
      by = @board.hear(SECONDS[:fails]) { |lines| lines.filter_map { Nrf54l15Ready.brought_by(_1) }.first }
      expect(by == "watchdog", "the watchdog did not bring the load mode")
      run = @board.smlm("run", image("nothing"))
      expect(run.ok && run.text.include?("which failed there"), "smlm did not find the failed board")
    ensure
      installed
    end

    def advertises
      said = @board.hear(SECONDS[:hears]) do |lines|
        Nrf54l15Ready.reports(lines).find { |r| r.include?("advertises") }
      end
      expect(said&.any?(/\Astarted \h{4} 00000000\z/), "the radio did not start")
    end

    def drawn_behind_a_reset
      @board.restart
      @board.hear(SECONDS[:hears]) { |lines| Nrf54l15Ready.drawn(lines) } || raise(Failed, "no draw was heard")
    end

    # Puts the image on the board and holds the board's report to it; the seconds.
    def load(path)
      run = @board.smlm("run", path)
      expect(run.ok, "smlm run failed")
      holds(path)
      run.seconds
    end

    def stop
      expect(@board.smlm("stop").ok, "smlm stop failed")
      holds(nil)
    end

    # As load, for a program that may be over, or have failed, once smlm says so.
    def put(path)
      @board.smlm("run", path)
      holds(path)
    end

    # A report names the board and the one program, or none; the one that opens with a
    # command's result is of a start that no reset has followed.
    def holds(path, opened_by: nil)
      report = @board.report
      expect(report.first.end_with?(" nRF54L15-PDK"), "the report names another board")
      expect(opened_by.nil? || report.first.start_with?(opened_by), "the board did not start again")
      if path.nil?
        expect(report.include?("none"), "the slot is not empty")
      else
        expect(Nrf54l15Ready.digest_of(report) == Digest::SHA256.file(path).hexdigest, "the report names another program")
        expect(report.any?(/\Aapp /), "the program was not admitted")
      end
    end

    def expect(holds, why) = holds || raise(Failed, why)
    def firmware(kind) = File.join(@options[:firmware], "nrf54l15_ready#{kind}.hex")
    # The image of a program for this board alone, and of any by its whole name.
    def image(name) = image_named("pdk_#{name}")
    def image_named(name) = File.join(@options[:images], "#{name}.img")

    def sized(size) = built("sized_#{size}", Nrf54l15Ready.sized_program(size), devices: "led = \"LED0\"\n")

    # The image of a program that is written here, built once for each run of the suite.
    def built(name, source, devices: "")
      path = File.join(@options[:logs], "#{BUILT}#{name}")
      return "#{path}.img" if File.file?("#{path}.img")

      File.write("#{path}.sml", source)
      File.write("#{path}.toml", "[devices]\n#{devices}")
      made = ToolRun.run([@options[:smlmc], "build", "#{path}.toml", "#{path}.sml", "#{path}.img"], 60)
      raise Failed, "the program #{name} was not built" unless made.ok?

      "#{path}.img"
    end
  end

  def options(argv)
    given = { loads: 3 }
    parser = OptionParser.new do |o|
      %w[config firmware logs smlm smlmc images].each { |name| o.on("--#{name} PATH") { given[name.to_sym] = File.expand_path(_1) } }
      o.on("--loads N", Integer) { given[:loads] = _1 }
      o.on("--cases LIST", Array) { given[:cases] = _1.map(&:to_sym) }
    end
    abort parser.to_s unless parser.parse(argv).empty? && given.size >= 7 && given[:loads].positive?
    given[:cases] ||= Suite::CASES
    abort "no such case" unless (given[:cases] - Suite::CASES).empty?
    given
  end

  def main(argv)
    given = options(argv)
    FileUtils.rm_f(Dir[File.join(given[:logs], "#{BUILT}*")])
    File.open(File.join(given[:logs], "nrf54l15_ready.log"), "w") do |log|
      log.sync = true
      suite = Suite.new(Board.new(Nrf54l15.config(File.read(given[:config])), given[:smlm], log), given)
      failed = given[:cases].count { |name| !passed?(suite, name, log) }
      suite.notes.each { puts "  #{_1}" }
      puts "#{given[:cases].size - failed} of #{given[:cases].size} cases passed"
      failed.zero? ? 0 : 1
    end
  end

  def passed?(suite, name, log)
    log.puts "== #{name}"
    suite.public_send(name)
    puts "ok    #{name}"
    true
  rescue Failed, BoardRun::Refusal, SystemCallError => e
    log.puts "failed: #{e.message}"
    puts "FAIL  #{name}: #{e.message}"
    false
  end
end

exit Nrf54l15Ready.main(ARGV) if $PROGRAM_NAME == __FILE__
