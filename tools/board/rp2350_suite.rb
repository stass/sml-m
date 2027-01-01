#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# The RP2350's cases of its start, of its recorder of timed pulses, of its serial line,
# of its analog inputs, of its PWM outputs, of a strip of color LEDs and of a pad through a
# reset on a board: each one run of the runner (rp2040.rb) with the report that the case
# expects, in order.
#
#   ruby tools/board/rp2350_suite.rb --config FILE --firmware DIR --logs DIR
#                                    --image sram|interstate75w [--only NAME]
#
# DIR holds the port's test firmwares of one build, for the chip's Arm or its
# RISC-V cores, and its files say which: the cases are those of these cores, and
# a file for the others is refused. --image names the files: rp2350_sram_NAME.elf,
# which lie in SRAM alone and write no flash, with the seeds, for any board but for the
# recorder's, the serial line's, the analog inputs', the waves', the strip's and those of a
# pad through a reset, which drive pads of a Pico 2 with nothing wired; or
# rp2350_interstate75w_NAME.elf, which are written into the board's flash.
# FILE is the runner's configuration, with a line "place" where several boards are
# attached and a line "flash write" for a board whose flash may be written.
#
# Every report is printed; the suite exits 1 when one is not what its case
# expects, and starts no case on a board that needs a hand.

require_relative "board_suite"
require_relative "rp2040"

module Rp2350Suite
  # run: the runner's own arguments of the case; expect: a check of the report
  # and the Context.
  Case = Data.define(:name, :firmware, :run, :expect)

  extend BoardSuite

  IMAGES = %w[sram interstate75w].freeze
  DEADLINE = 60

  # The serial line's test, whose holders restart a thousand times.
  SERIAL = { deadline: 90 }.freeze

  # Seconds from a load within which each way back ends: a fault's comes before
  # a watchdog's period of 8.4 s is over, a hang's after it. A board that never
  # had a console has been seen back between 10 and 16 s.
  AT_ONCE = (0.0..8.4)
  AFTER_A_PERIOD = (8.4..18.0)

  # The pause between the facts' two readings of the microsecond counter, and
  # the most that the way back takes after the second.
  PAUSE_US = 10_000_000
  BACK_SECONDS = 8

  # What the facts say of both cores, and of each alone.
  FACTS = ["pads not at rest", "clk_sys kHz", "clk_peri kHz", "clk_usb kHz", "clk_adc kHz"].freeze
  ARM_FACTS = ["stack limit", "coprocessors on", "vector table", *FACTS].freeze
  RISCV_FACTS = ["closed region", "closed how", "table of traps", "cycles in 50 ms", "instructions", *FACTS].freeze
  NESTED = ["sum", "served", "served", "served", "out of order"].freeze
  RISCV_NESTED = ["sum", "registers lost", *NESTED.drop(1)].freeze
  WRONG = "  is not what it must be"

  # A RISC-V core's causes of an exception.
  NO_INSTRUCTION = 2
  LOAD_UNALIGNED = 4
  STORE_REFUSED = 7

  module_function

  # ---- what a report must show ---------------------------------------------

  # The lines of a name and a number, in order, as [name, number, whether the
  # firmware held it].
  def facts(report)
    lines = outs(report)
    lines.each_with_index.filter_map do |line, i|
      name, word = line.match(/\A(.+) 0x([0-9a-f]{8}) \d+\z/)&.captures
      [name, word.hex, lines[i + 1] != WRONG] if name
    end
  end

  def number(report, name) = facts(report).find { _1.first == name }&.at(1)

  # Every fact of names said, in order, and those of wrong alone not held.
  def held(report, names, wrong: [])
    found = facts(report)
    said = found.map(&:first) & names
    return "it did not say: #{(names - said).join(', ')}" unless (names - said).empty?
    return "it said #{said.join(', ')}" unless found.map(&:first).select { names.include?(_1) } == names

    off = found.reject(&:last).map(&:first)
    off == wrong ? nil : "not what they must be: #{off.empty? ? 'none' : off.join(', ')}"
  end

  # The counter's pause, and its count from the start to the second reading held
  # to the host's time from the load to the way back, which is that and little more.
  def time(report)
    first, second = facts(report).select { _1.first == "counter us" }.map { _1[1] }
    return "the counter was not read twice" unless second
    return "the counter's pause was #{second - first} us" unless (PAUSE_US..PAUSE_US + 1000).cover?(second - first)

    left = report.session.back_seconds - (second / 1e6)
    (0..BACK_SECONDS).cover?(left) ? nil : format("the counter at %.1f s, and the board back after %.1f s", second / 1e6, report.session.back_seconds)
  end

  # The image where the file has it, and of one in flash the checksum that the
  # firmware read there, against the file's.
  def image_read(report, context)
    file = Rp2Chips.elf(context.elf)
    at = file.lowest
    said = number(report, "image at")
    return "its image lies at #{said.inspect}, and the file's at #{at}" unless said == at
    return nil if Rp2Chips::RP2350_ARM.sram.cover?(at)

    size = number(report, "image bytes")
    return "the image is of #{size.inspect} bytes" unless size && size <= ElfImage::BYTES

    due = Zlib.crc32(file.loaded(at...(at + size)))
    read = number(report, "image crc")
    read == due ? nil : "the flash reads as #{read.inspect}, and the file is #{due}"
  end

  def facts_held(names)
    ->(r, c) { outcome(:passed).call(r) || held(r, names) || time(r) || image_read(r, c) }
  end

  # The facts of a seed: these wrong and no other.
  def facts_wrong(names, *wrong) = ->(r, _ = nil) { outcome(:failed).call(r) || held(r, names, wrong:) }

  # An exception on a RISC-V core, at an instruction of the function that
  # provokes it, and further lines.
  def exception(cause, *lines, stack: nil)
    lambda do |r, c|
      wrong = outcome(:faulted).call(r)
      next wrong if wrong
      next "cause #{word(r, 'fault: cause').inspect}, not #{cause}" if word(r, "fault: cause") != cause

      at = word(r, "fault: at")
      next "at #{at.inspect}, outside what provokes it" unless Rp2Chips.elf(c.elf).extent("smlm_fault_provoke").cover?(at)
      next "the stack at #{word(r, 'fault: stack').inspect}" if stack && word(r, "fault: stack") != stack

      said(r, *lines)
    end
  end

  def said(report, *lines) = (lines - outs(report)).first&.then { "it does not say: #{_1}" }

  # The main stack's overrun on an Arm core: no room for the frame.
  def main_stack(report, _context = nil)
    outcome(:faulted).call(report) || ("cfsr shows no stack-limit fault" if (word(report, "fault cfsr") || 0) & BoardSuite::STKOF == 0) ||
      said(report, "fault frame missing")
  end

  # ---- the way back -----------------------------------------------------------

  def came_back(report)
    s = report.session
    s.state == :bootsel ? s.why : "the board is not in BOOTSEL: #{s.state}#{": #{s.why}" if s.why}"
  end

  def back_within(report, window)
    s = report.session
    return "back only when asked" unless s.back == :unasked

    window.cover?(s.back_seconds) ? nil : format("back after %.1f s, not within %s s", s.back_seconds, window)
  end

  def asked_case(name, expect, run: {})
    Case.new(name:, firmware: name, run:, expect: ->(r, c) { came_back(r) || expect.call(r, c) || (r.session.back == :asked ? nil : "back with no request") })
  end

  def unasked_case(name, within, expect)
    Case.new(name:, firmware: name, run: { unasked: within.end }, expect: ->(r, c) { came_back(r) || expect.call(r, c) || back_within(r, within) })
  end

  def fault_case(name, expect) = unasked_case(name, AT_ONCE, expect)
  def hang_case(name) = unasked_case(name, AFTER_A_PERIOD, ->(r, _) { outcome(:interrupted).call(r) || said(r, "hangs from here on") })

  # What the look at a pad says: the case that it came behind, and the pad low.
  def behind(left)
    lambda do |r, _ = nil|
      found = word(r, "board_pad_left: behind")
      found == 0x7061_6400 + left ? outcome(:passed).call(r) : "behind #{found.inspect}, not case #{left}"
    end
  end

  # A firmware that hangs before it has a console. Nothing that it says names
  # its build: that the load was verified and the board left is all there is.
  def silent_case(name)
    unasked_case(name, AFTER_A_PERIOD, ->(r, _) { outcome(:not_run).call(r) || ("it had a console" if r.session.console) })
  end

  # ---- the cases ---------------------------------------------------------------

  # The recorder of timed pulses, on a board with nothing wired to it, and its seeds, the
  # last of which the port's feed ends.
  RECORDER = asked_case("recorder", outcome(:passed))
  RECORDER_SEEDS = [
    *BoardSuite::RECORDER_FAILURES.map { |name, lines| asked_case(name, failed_at(*lines)) },
    unasked_case("seed_pulse_never_reports", AT_ONCE,
                 ->(r, _) { outcome(:interrupted).call(r) || ("it never wrote #{BoardSuite::RECORDER_HANGS}" unless word(r, BoardSuite::RECORDER_HANGS)) })
  ].freeze

  # The serial line through the UART's own loop, and its seeds.
  SERIAL_LINE = [
    asked_case("serial_line", outcome(:passed), run: SERIAL),
    asked_case("seed_queue_kept", failed_at("board_serial_line: a tail and what was unsent"), run: SERIAL),
    asked_case("seed_quiet_unrung", failed_at("board_serial_line: no doorbell for the quiet"), run: SERIAL)
  ].freeze

  # The analog inputs at their pads' own rails and pulls, and the chip's temperature in turn
  # with one; and the seeds, that of the input by the leak of revision A2, which holds a pad
  # whose input is on above what its pull-down gives; on a later one it fails by the pad's
  # register.
  ANALOG = [
    asked_case("analog", outcome(:passed)),
    asked_case("seed_analog_count", failed_at("board_analog: a rail read as")),
    asked_case("seed_analog_reference", failed_at("board_analog: a rail in microvolts")),
    asked_case("seed_analog_unbounded", failed_at("board_analog: an overdue read takes, cycles")),
    asked_case("seed_analog_overdue", failed_at("board_analog: another input's answer")),
    asked_case("seed_analog_input_on", failed_at("board_analog: the pulls of the input", "board_analog: a claimed pad is pulled, or its input on")),
    asked_case("seed_analog_no_bias", failed_at("board_analog: the temperature follows the pad read before it")),
    asked_case("seed_analog_cold", failed_at("board_analog: the first readings are off by"))
  ].freeze

  # The PWM outputs through their own pads, and their seeds.
  WAVES = [
    asked_case("pwm", outcome(:passed)),
    *BoardSuite::WAVE_FAILURES.map { |name, lines| asked_case(name, failed_at(*lines)) }
  ].freeze

  # The signal of a strip of color LEDs, and its seeds.
  STRIP = [
    asked_case("color_led", outcome(:passed)),
    *BoardSuite::COLOR_LED_FAILURES.map { |name, lines| asked_case(name, failed_at(*lines)) }
  ].freeze

  # A pad through a reset, each a firmware that holds it high and the one that looks at it
  # behind that, by the word that the first left: each must find it low with a ready-made
  # firmware in the flash, whose start brings the pads to rest behind a hang. Behind
  # pad_isolated_hang it fails with rp2350_ready_seed_pads_left there, which shows that the
  # look sees a held pad.
  LOOKS = { "pad_held" => 1, "pad_held_hang" => 2, "pad_isolated_hang" => 3 }.freeze
  PAD_LEFT = LOOKS.flat_map do |name, left|
    held = left == 1 ? asked_case(name, outcome(:passed)) : hang_case(name)
    [held, asked_case("pad_left", behind(left)).with(name: "behind_#{name}")]
  end.freeze

  # Of any image, and then what lies in SRAM alone: the seeds, the serial line, the analog
  # inputs, the waves, the strip and a pad through a reset.
  CASES = {
    Rp2Chips::RP2350_ARM => [
      [asked_case("facts", facts_held(ARM_FACTS)),
       asked_case("nested", ->(r, _) { outcome(:passed).call(r) || held(r, NESTED) }),
       fault_case("undefined", method(:fault)),
       fault_case("stack_limit", method(:stack_limit)),
       fault_case("main_stack", method(:main_stack)),
       hang_case("hang"), hang_case("hang_masked"), silent_case("clocks_hang"), RECORDER],
      [asked_case("seed_no_stack_limit", method(:overwritten)),
       asked_case("seed_guard_off", facts_wrong(ARM_FACTS, "stack limit")),
       silent_case("seed_early_fault"), silent_case("seed_no_counter"), *RECORDER_SEEDS, *SERIAL_LINE, *ANALOG, *WAVES, *STRIP, *PAD_LEFT]
    ],
    Rp2Chips::RP2350_RISCV => [
      [asked_case("facts", facts_held(RISCV_FACTS)),
       asked_case("nested", ->(r, _) { outcome(:passed).call(r) || held(r, RISCV_NESTED) }),
       fault_case("undefined", exception(NO_INSTRUCTION, "no instruction")),
       fault_case("unaligned", exception(LOAD_UNALIGNED, "a load off its alignment")),
       fault_case("own_stack", exception(STORE_REFUSED, "a store refused", "words below the stack unchanged")),
       # The first store below the stack, whose lowest address is SRAM's.
       fault_case("main_stack", exception(STORE_REFUSED, "a store refused", stack: Rp2Chips::RP2350_RISCV.sram.begin - 16)),
       hang_case("hang"), hang_case("hang_masked"), silent_case("clocks_hang"), RECORDER],
      [asked_case("seed_unlocked_guard", ->(r, _) { outcome(:failed).call(r) || said(r, "words below the stack changed", "no fault") }),
       asked_case("seed_guard_off", facts_wrong(RISCV_FACTS, "closed region", "closed how")),
       asked_case("seed_guard_elsewhere", facts_wrong(RISCV_FACTS, "closed region")),
       asked_case("seed_guard_half", facts_wrong(RISCV_FACTS, "closed region")),
       silent_case("seed_early_fault"), silent_case("seed_no_counter"), *RECORDER_SEEDS, *SERIAL_LINE, *ANALOG, *WAVES, *STRIP, *PAD_LEFT]
    ]
  }.freeze

  # The cases of these cores for an image.
  def cases(target, image)
    all, seeds = CASES.fetch(target) { raise BoardRun::Refusal, "the firmwares are for an #{target.name}" }
    image == "sram" ? all + seeds : all
  end

  def options(argv)
    options = {}
    OptionParser.new do |o|
      %i[config firmware logs image only].each { |name| o.on("--#{name} VALUE") { options[name] = _1 } }
    end.parse!(argv)
    abort "rp2350_suite.rb: give --config, --firmware, --logs and --image #{IMAGES.join('|')}" unless
      (%i[config firmware logs] - options.keys).empty? && IMAGES.include?(options[:image])

    options
  end

  # The cases run on the board; whether each was as expected.
  def on_board(config:, firmware:, logs:, image:, only: nil, runner: Rp2040::Run)
    config = Rp2040.config(BoardRun.config_text(config))
    prefix = "rp2350_#{image}_"
    target = Rp2Chips.of(File.join(firmware, "#{prefix}facts.elf"))
    chosen = cases(target, image).select { only.nil? || _1.name == only }
    raise BoardRun::Refusal, "no case #{only} for an #{target.name}" if chosen.empty?

    run_cases(chosen, prefix:, firmware:, logs:) do |c, elf|
      runner.new(config:, elf:, logs:, target:, deadline: DEADLINE, **c.run).call.tap { puts Rp2040.describe(_1) }
    end
  rescue BoardRun::Refusal, Errno::ENOENT, Errno::EACCES, Errno::EISDIR => e
    puts Rp2040.describe(BoardRun::Report.not_run(Rp2040::Session.refused(e.message)))
    false
  end

  def main(argv) = on_board(**options(argv)) ? 0 : 1
end

exit Rp2350Suite.main(ARGV) if $PROGRAM_NAME == __FILE__
