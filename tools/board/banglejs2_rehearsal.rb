# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "digest"
require "optparse"
require "time"
require_relative "serial_console"
require_relative "target_text"
require_relative "tool_run"

# The rehearsal of the Bangle.js 2's way back on an nRF52840 Dongle, by a person at the
# computer that the Dongle is attached to:
#
#   ruby banglejs2_rehearsal.rb --firmware DIR --record FILE [--cases hangs,button,...]
#
# DIR has the files rehearsal_CASE.hex and rehearsal_CASE_seed.hex. A person writes each
# to the Dongle with Nordic's Programmer, since the Dongle has no debug probe; this
# program says when, and opens the Dongle's loader for every file but the first. It says
# before each step what the person presses and sees, asks the firmware for the step over
# the USB console, and writes each line that it judges, with the judgment, to FILE, which
# must not exist. A step is "seen", "differs", with what was asked, or "not shown", where
# no line came in time or nobody looked. It exits 0 when every step was seen.
module Banglejs2Rehearsal
  class Stopped < StandardError; end

  PORTS = "/dev/{cu.usbmodem,ttyACM}*"

  # The chip's reasons for a reset.
  WATCHDOG = 0x2
  SOFTWARE = 0x4

  # In the status of the slow clock: it runs. Its lowest bits are its source.
  CLOCK_RUNS = 0x10000

  # Milliseconds without a feed that end in the watchdog's reset, five seconds by two
  # oscillators of the chip, and those after which a step that the watchdog did not end
  # has ended itself.
  PERIOD = 4300..5700
  GAVE_UP = (15_000..)

  # A line of the firmware's: its fields by name, numbers as numbers.
  HEXADECIMAL = %w[file reasons status source asked lower upper status_now source_now].freeze
  DECIMAL = %w[seed begun waited held noted host advertising calibrations].freeze
  LINE = /\Arehearsal((?: [a-z_]+=[0-9A-Za-z-]+)+)\z/
  LINE_BYTES = 1024
  NUMBER_PLACE = "1FFC"

  module_function

  def fields(line)
    found = LINE.match(line) or return
    found[1].split.to_h do |field|
      name, value = field.split("=")
      base = HEXADECIMAL.include?(name) ? 16 : (10 if DECIMAL.include?(name))
      [name, base ? Integer(value, base) : value]
    end
  rescue ArgumentError
    nil
  end

  # The one Dongle: the port that was not there before the person plugged it in, and from
  # its first line on the port that said it. While two new ports are there and neither has
  # spoken none is opened. The speed that opens a loader goes to the port that spoke alone.
  class Dongle
    def initialize(others, glob: PORTS)
      @others, @glob = others, glob
      @console = @known = nil
      @text = +"".b
    end

    def self.ports(glob = PORTS) = Dir.glob(glob)

    # The next whole line within the time, or nil.
    def line(seconds)
      ends = ToolRun.now + seconds
      until (at = @text.index("\n"))
        left = ends - ToolRun.now
        return unless left.positive?

        hear([left, 0.5].min)
      end
      text = TargetText.new(@text.slice!(0..at).chomp)
      @known ||= @opened if Banglejs2Rehearsal.fields(text.escaped)
      text
    end

    # Drops what was said before now, which a port keeps for a while.
    def forget
      nil until @console.nil? || (got = @console.read(0)).nil? || got.empty?
      @text.clear
    end

    # The mark keeps an echo of the firmware's own line from asking for a step.
    def ask(letter)
      @console&.write("!#{letter}")
    rescue SystemCallError, IOError
      close
    end

    # A speed of 1200 baud has the firmware press the Dongle's reset button.
    def open_loader
      path = port
      return false unless path && path == @known

      close
      ToolRun.run(["stty", RUBY_PLATFORM.include?("darwin") ? "-f" : "-F", path, "1200"], 10).ok?
    end

    def close
      @console&.close
      @console = nil
      @text.clear
    end

    private

    def port
      new = Dir.glob(@glob) - @others
      return (@known if new.include?(@known)) if @known

      new.first if new.size == 1
    end

    def hear(seconds)
      @console ||= open or return sleep(seconds)
      got = @console.read(seconds)
      return close if got.nil?

      @text << got
      @text.clear if @text.bytesize > LINE_BYTES
    end

    def open
      @opened = port and SerialConsole.open(@opened)
    rescue SystemCallError, BoardRun::Refusal
      nil
    end
  end

  # The number that a file's maker gave it, which its firmware says in each line.
  def number(text)
    [text[/^:04#{NUMBER_PLACE}00(\h{8})\h\h$/, 1] || raise(Stopped, "the file has no number")].pack("H*").unpack1("V")
  end

  # What a person is told and asked.
  class Person
    def tell(text) = puts(text)

    def wait(text)
      print "#{text}\n  Press Enter: "
      $stdin.gets or raise Stopped, "nobody answers"
    end

    # true or false, or nil when nobody looked.
    def saw?(text)
      print "#{text}\n  y, n, or Enter if you did not look: "
      answer = $stdin.gets or raise Stopped, "nobody answers"
      { "y" => true, "n" => false }[answer.strip.downcase]
    end
  end

  # A step: its letter, what it does, the seconds until its line, how the line is judged,
  # by the names of what differs, and the hand that it needs.
  Step = Data.define(:letter, :does, :seconds, :judge, :hand, :look) do
    def initialize(letter:, does:, seconds:, judge:, hand: nil, look: nil) = super
  end

  File_ = Data.define(:name, :seed, :shows, :steps) do
    def title = seed ? "#{name}, with its fault" : name
    def path(directory) = File.join(directory, "rehearsal_#{name}#{'_seed' if seed}.hex")
  end

  # Judges by a name for each condition: the names of those that do not hold.
  def differs(conditions) = conditions.reject { _2 }.keys

  BACK = lambda do |now, _before|
    { "the watchdog reset the chip" => now["reasons"] == WATCHDOG,
      "within its period after the last feed" => PERIOD.cover?(now["waited"]),
      "no fault came before" => now["fault"] == "none" }
  end
  HALTED = ->(now, _before) { { "the watchdog reset the chip" => now["reasons"] == WATCHDOG } }
  FAULTED = lambda do |now, before|
    BACK.call(now, before).except("no fault came before").merge("a fault came before" => now["fault"] != "none")
  end
  FED_ON = lambda do |now, _before|
    { "the watchdog did not end the step" => now["reasons"] == SOFTWARE && GAVE_UP.cover?(now["waited"]) }
  end
  HELD = ->(now, before) { BACK.call(now, before).merge("the button was still held at the reset" => now["held"] == 1) }
  CLAIMED = ->(now, before) { HELD.call(now, before).merge("the program was told of the press" => now["noted"].positive?) }
  REFUSED = lambda do |now, before|
    # An erase of a page that is blank already shows by the fault alone.
    { "a bus fault came" => now["fault"] == "bus", "and the reset behind it" => now["reasons"] == SOFTWARE,
      "both pages are as they were" => now.values_at("lower", "upper") == before.values_at("lower", "upper") }
  end
  WENT_THROUGH = lambda do |word|
    lambda do |now, before|
      { "no fault came" => now["fault"] == "none", "the page was changed" => now["lower"] == word && before["lower"] != word,
        "the other page is as it was" => now["upper"] == before["upper"] }
    end
  end
  # A state is what the chip's registers say: the source, whether the clock was started,
  # and for a started one its status, that it runs and from what. What the status says
  # under the watchdog alone is not known, and the record has it.
  CLOCK = lambda do |source, started|
    status = CLOCK_RUNS | source
    lambda do |now, _before|
      { "the state is the one asked for" => now["source"] == source && now["asked"] == started &&
        (started.zero? || now["status"] == status),
        "the clock keeps its source" => now["source_now"] == source && now["status_now"] == status,
        "Bluetooth started" => now["host"].zero?, "and advertises" => now["advertising"].zero? }
    end
  end
  REWRITTEN = lambda do |now, _before|
    { "the crystal was left running" => now["source"] == 1 && now["status"] == CLOCK_RUNS | 1,
      "the clock's source was written" => now["source_now"].zero? }
  end

  HOLD = "When LD1 is lit, hold SW1, the white button in the middle, and keep holding it."
  SCANNER = "Does a phone's Bluetooth scanner list \"Bangle rehearsal\"?"

  STAGES = { "a" => "a hang before the kernel's first services", "b" => "a hang behind the first devices",
             "c" => "a hang behind the kernel's clock", "d" => "a hang behind the kernel's services",
             "e" => "a hang just before the firmware's loop", "f" => "a hang in the loop" }.freeze

  FILES = [
    File_.new("hangs", false, "LD1 is dark for five seconds in each step that hangs in the start, and else lit until the reset.",
              [*STAGES.map { |letter, does| Step.new(letter:, does:, seconds: 30, judge: BACK) },
               Step.new(letter: "g", does: "a halt with nothing to wake the chip", seconds: 30, judge: HALTED),
               Step.new(letter: "h", does: "a hang with interrupts masked", seconds: 30, judge: BACK),
               Step.new(letter: "i", does: "a thread that keeps the loop from running", seconds: 30, judge: BACK),
               Step.new(letter: "j", does: "a fault", seconds: 30, judge: FAULTED)]),
    File_.new("hangs", true, "A feed placed before the loop: a hang is not ended by the watchdog.",
              STAGES.slice("e", "f").map { |letter, does| Step.new(letter:, does:, seconds: 40, judge: FED_ON) }),
    File_.new("button", false, "SW1 stops the feed.",
              [Step.new(letter: "a", does: "the button held for the watchdog's period", seconds: 90, judge: HELD, hand: HOLD),
               Step.new(letter: "b", does: "the same while a program holds the button's pad", seconds: 90, judge: CLAIMED, hand: HOLD)]),
    File_.new("button", true, "A feed that reads no button: 15 seconds of SW1 reset nothing.",
              [Step.new(letter: "a", does: "the button held for three periods", seconds: 90, judge: FED_ON, hand: HOLD)]),
    File_.new("flash", false, "A write and an erase of two pages that nothing uses are refused by the chip.",
              { "a" => "a write in the lower half", "b" => "an erase in the lower half",
                "c" => "a write in the upper half", "d" => "an erase in the upper half" }
                .map { |letter, does| Step.new(letter:, does:, seconds: 30, judge: REFUSED) }),
    File_.new("flash", true, "The lower half left open: there the write and the erase go through.",
              [Step.new(letter: "a", does: "a write in the lower half", seconds: 30, judge: WENT_THROUGH.call(0)),
               Step.new(letter: "b", does: "an erase in the lower half", seconds: 30, judge: WENT_THROUGH.call(0xFFFFFFFF)),
               Step.new(letter: "c", does: "a write in the upper half", seconds: 30, judge: REFUSED),
               Step.new(letter: "d", does: "an erase in the upper half", seconds: 30, judge: REFUSED)]),
    File_.new("clock", false, "The slow clock goes on from the source that it was left with, and the firmware advertises.",
              [Step.new(letter: "a", does: "the clock forced by the watchdog alone", seconds: 30, judge: CLOCK.call(0, 0), look: SCANNER),
               Step.new(letter: "b", does: "the clock running from the chip's oscillator", seconds: 30, judge: CLOCK.call(0, 1), look: SCANNER),
               Step.new(letter: "c", does: "the clock running from the crystal", seconds: 30, judge: CLOCK.call(1, 1), look: SCANNER)]),
    File_.new("clock", true, "Zephyr's start as it ships: it writes the clock's source.",
              [Step.new(letter: "c", does: "the clock running from the crystal", seconds: 30, judge: REWRITTEN)])
  ].freeze

  # A run over some of the files, with each line and judgment in the record.
  class Run
    LOADED = 60  # seconds from the person's word that a file is written to its first line
    LISTEN = 20  # seconds in which a clock's step may calibrate

    def initialize(directory:, record:, board:, person:)
      @directory, @record, @board, @person = directory, record, board, person
      @loads = @missed = 0
    end

    def all(files)
      files.each { one(_1) }
      @person.tell("Every file is through: #{@missed.zero? ? 'all was seen' : "#{@missed} steps were not seen"}.")
      @missed.zero?
    end

    private

    def note(text) = @record.puts("#{Time.now.utc.iso8601(1)} #{text}")

    def one(file)
      path = file.path(@directory)
      number = Banglejs2Rehearsal.number(File.read(path))
      note("file #{File.basename(path)} number=#{format('%x', number)} sha256=#{Digest::SHA256.file(path).hexdigest}")
      @person.tell("\n== #{file.title}\n#{file.shows}")
      load(path)
      heard = await(LOADED) { _1["case"] == file.name && _1["seed"] == (file.seed ? 1 : 0) && _1["file"] == number }
      note("first line: #{heard ? spelled(heard) : 'none'}")
      return file.steps.each { judged(_1, ["the firmware's first line did not come"], shown: false) } unless heard

      file.steps.each { take(_1) }
    end

    def load(path)
      opened = @loads.positive? && @board.open_loader
      @loads += 1
      @person.tell(opened ? "The Dongle opens its loader: LD2 pulses red. If it does not, press RESET, at the edge." : "Press RESET, at the edge: LD2 pulses red.")
      @person.wait("In nRF Connect's Programmer select the Dongle, add only the file\n  #{path}\npress Write, and wait until it is done.")
    end

    # The first line within the time that meets the block.
    def await(seconds)
      ends = ToolRun.now + seconds
      while (left = ends - ToolRun.now).positive?
        line = @board.line(left) or return
        heard = Banglejs2Rehearsal.fields(line.escaped)
        return heard if heard && yield(heard)
      end
    end

    # Takes a step once the firmware speaks. Its line then is what the end is held against.
    def take(step)
      @person.tell("- #{step.does}")
      @board.forget
      before = await(step.seconds) { true }
      return missing(step, "the firmware says nothing") unless before

      @board.ask(step.letter)
      asked = ToolRun.now
      begun = ->(heard) { heard["begun"] == before["begun"] + 1 }
      if step.hand
        await(step.seconds) { begun.call(_1) && _1["now"] == step.letter }
        @person.tell("  #{step.hand}")
      end
      heard = await(step.seconds) { begun.call(_1) && [_1["ended"], _1["now"]].include?(step.letter) && over?(step, _1) }
      seconds = ToolRun.now - asked
      @person.wait("  Let go of SW1.") if step.hand
      return missing(step, "no line came") unless heard

      heard = settled(heard) if heard["now"] == step.letter
      note("step #{step.letter} (#{step.does}) after #{format('%.1f', seconds)} s: #{spelled(heard)}")
      judged(step, Banglejs2Rehearsal.differs(step.judge.call(heard, before)))
      look(step)
    end

    def missing(step, why) = judged(step, [why], shown: false)

    # A step of the clock runs on; every other is over once a later start says its end.
    def over?(step, heard) = heard["ended"] == step.letter || heard.key?("calibrations")

    # The last line of a start that goes on.
    def settled(heard)
      await(LISTEN) do |later|
        heard = later if later["begun"] == heard["begun"]
        false
      end
      heard
    end

    def spelled(heard) = heard.map { |name, value| "#{name}=#{value}" }.join(" ")

    def judged(step, wrong, shown: true)
      verdict = wrong.empty? ? "seen" : "#{shown ? 'differs' : 'not shown'}: #{wrong.join('; ')}"
      @missed += 1 unless wrong.empty?
      note("step #{step.letter}: #{verdict}")
      @person.tell("  #{verdict}")
    end

    def look(step)
      return unless step.look

      answer = @person.saw?("  #{step.look}")
      note("step #{step.letter}: #{step.look} #{{ true => 'yes', false => 'no', nil => 'nobody looked' }[answer]}")
      @missed += 1 unless answer
    end
  end

  def main(argv)
    given = { cases: FILES.map(&:name).uniq }
    OptionParser.new do |o|
      o.on("--firmware DIR") { given[:firmware] = _1 }
      o.on("--record FILE") { given[:record] = _1 }
      o.on("--cases LIST", Array) { given[:cases] = _1 }
    end.parse!(argv)
    files = FILES.select { given[:cases].include?(_1.name) }
    raise Stopped, "give --firmware, --record and known cases" unless argv.empty? && given.size == 3 && !files.empty? && (given[:cases] - files.map(&:name)).empty?

    missing = files.map { _1.path(given[:firmware]) }.reject { File.file?(_1) }
    raise Stopped, "no #{missing.first}" unless missing.empty?

    exit(File.open(given[:record], File::WRONLY | File::CREAT | File::EXCL) { |record| rehearse(files, given[:firmware], record) } ? 0 : 1)
  rescue Stopped, OptionParser::ParseError, SystemCallError, Interrupt => e
    abort "banglejs2_rehearsal: #{e.message}"
  end

  def rehearse(files, directory, record)
    record.sync = true
    person = Person.new
    person.wait("The Dongle, no other board of the kind, and nRF Connect for Desktop with its Programmer are\nneeded. RESET is pressed once in all, SW1 held three times. Unplug the Dongle now.")
    board = Dongle.new(Dongle.ports)
    person.wait("Plug the Dongle in, and attach or switch on no other board until the end.")
    seen = Run.new(directory:, record:, board:, person:).all(files)
    person.tell("The Dongle keeps the last file. Its own firmware, dongle_ready.hex, goes back the same way.")
    seen
  ensure
    board&.close
  end
end

Banglejs2Rehearsal.main(ARGV) if $PROGRAM_NAME == __FILE__
