# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Host cases of what the RP2350's suite (rp2350_suite.rb) takes for a case's
# report, over reports made of the lines that a board wrote: the facts of each
# kind of core, a fault's cause and place, the ways back with their windows, the
# seeds, and which cases a directory of firmwares gets.

require "minitest/autorun"
require "tmpdir"
require_relative "rp2350_suite"
require_relative "stand_in"

class TestRp2350Suite < Minitest::Test
  S = Rp2350Suite
  ARM = Rp2Chips::RP2350_ARM
  RISCV = Rp2Chips::RP2350_RISCV

  CLOCKS = ["pads not at rest 0x00000000 0", "clk_sys kHz 0x000249f0 150000", "clk_peri kHz 0x000249f0 150000",
            "clk_usb kHz 0x0000bb80 48000", "clk_adc kHz 0x0000bb80 48000"].freeze
  PLACE = ["image at 0x20001000 536875008", "image bytes 0x00004274 17012", "counter us 0x000bc77f 771967",
           "counter us 0x00a45e1e 10771998"].freeze
  RISCV_FACTS = ["chip id 0x20004927 536889639", "closed region 0x077ffffc 125829116", "closed how 0x00000098 152",
                 "table of traps 0x20004081 536887425", "cycles in 50 ms 0x007270cb 7499979", "instructions 0x003e4087 4079751",
                 *CLOCKS, *PLACE].freeze
  ARM_FACTS = ["stack limit 0x20000000 536870912", "coprocessors on 0x00f00000 15728640", "vector table 0x20001000 536875008",
               *CLOCKS, *PLACE].freeze

  def setup = @dir = Dir.mktmpdir("rp2350-suite")
  def teardown = FileUtils.rm_rf(@dir)

  def report(outcome, *outs, back: :unasked, seconds: 3.0, state: :bootsel, why: nil, console: false)
    text = outs.empty? ? "" : RunFormat.block(build: "1a8460bb", execution: "0123456789abcdef", reasons: "00000001", result: "passed", body: outs.map { "out #{_1}\n" })
    BoardRun::Report.new(outcome:, status: nil, shown: [], block: text.lines.map { TargetText.new(_1) }, execution: nil,
                         session: Rp2040::Session.new(state:, why:, back:, back_seconds: seconds, failed: [], witness: nil, console:))
  end

  # A firmware whose function that provokes a fault has 16 bytes from 0x20001b20 on.
  def elf(target, name = "rp2350_sram_facts", flash: nil)
    at = flash ? 0x1000_0000 : 0x2000_1000
    contents = (flash || "\0" * 0x400).dup
    contents[0x110, 8] = [0xFFFF_DED3, target.image].pack("V2")
    path = File.join(@dir, "#{name}.elf")
    File.binwrite(path, StandIn.elf([[at, at, contents.bytesize, contents.bytesize]], contents: [contents], machine: target.machine,
                                    symbols: [["smlm_fault_provoke", 0x2000_1B20, 16]]))
    path
  end

  def wrong(target, name, report, path = elf(target))
    kase = S.cases(target, "sram").find { _1.name == name }
    S.judge(kase, report, BoardSuite::Context.new(earlier: {}, elf: path, firmware: @dir, smlm: nil, logs: nil))
  end

  def not_held(lines, name) = lines.flat_map { _1.start_with?(name) ? [_1, S::WRONG] : [_1] }

  def test_the_facts_of_each_kind_of_core
    { RISCV => RISCV_FACTS, ARM => ARM_FACTS }.each do |target, lines|
      facts = ->(outs, outcome = :passed, **rest) { wrong(target, "facts", report(outcome, *outs, back: :asked, seconds: 13.7, **rest)) }
      assert_nil facts.call(lines)
      assert_match(/failed, not passed/, facts.call(not_held(lines, "clk_usb"), :failed))
      assert_match(/not what they must be: clk_usb kHz/, facts.call(not_held(lines, "clk_usb")))
      assert_match(/did not say: clk_adc kHz/, facts.call(lines.reject { _1.start_with?("clk_adc") }))
      assert_match(/back with no request/, facts.call(lines, back: :unasked))
      assert_match(/the board back after 40\.0 s/, facts.call(lines, seconds: 40.0))
      assert_match(/the board back after 5\.0 s/, facts.call(lines, seconds: 5.0))
      assert_match(/pause was 9228033 us/, facts.call(lines[0...-1] + ["counter us 0x00989680 10000000"]))
      assert_match(/not read twice/, facts.call(lines[0...-1]))
    end
    assert_match(/did not say: closed region/, wrong(RISCV, "facts", report(:passed, *ARM_FACTS, back: :asked, seconds: 13.7)))
  end

  def test_the_image_read_in_flash
    image = Random.new(1).bytes(0x400)
    path = elf(RISCV, flash: image)
    crc = Zlib.crc32(ElfImage.new(File.binread(path), machine: ElfImage::RISCV).front(0x400))
    lines = ["image at 0x10000000 268435456", "image bytes 0x00000400 1024"]
    judged = lambda do |*more|
      wrong(RISCV, "facts", report(:passed, *RISCV_FACTS.reject { _1.start_with?("image") }, *lines, *more, back: :asked, seconds: 13.7), path)
    end
    assert_nil judged.call(format("image crc 0x%08x %d", crc, crc))
    assert_match(/the flash reads as 1, /, judged.call("image crc 0x00000001 1"))
    assert_match(/the flash reads as nil/, judged.call)
    # A board that says that its image lies in SRAM, or nowhere.
    [RISCV_FACTS, RISCV_FACTS.reject { _1.start_with?("image at") }].each do |said|
      assert_match(/lies at \w+, and the file's at 268435456/, wrong(RISCV, "facts", report(:passed, *said, back: :asked, seconds: 13.7), path))
    end
  end

  def test_the_seeds_of_the_closed_region
    lines = not_held(RISCV_FACTS, "closed region")
    %w[seed_guard_elsewhere seed_guard_half].each do |name|
      assert_nil wrong(RISCV, name, report(:failed, *lines, back: :asked))
      assert_match(/passed, not failed/, wrong(RISCV, name, report(:passed, *RISCV_FACTS, back: :asked)))
      assert_match(/must be: closed region, closed how/, wrong(RISCV, name, report(:failed, *not_held(lines, "closed how"), back: :asked)))
      assert_match(/must be: none/, wrong(RISCV, name, report(:failed, *RISCV_FACTS, back: :asked)))
    end
    assert_nil wrong(RISCV, "seed_guard_off", report(:failed, *not_held(lines, "closed how"), back: :asked))
    assert_nil wrong(ARM, "seed_guard_off", report(:failed, *not_held(ARM_FACTS, "stack limit"), back: :asked))
    assert_nil wrong(RISCV, "seed_unlocked_guard", report(:failed, "words below the stack changed", "no fault", back: :asked))
  end

  def test_nested
    lines = ["sum 0xf3fefa55 4093573717", "registers lost 0x00000000 0", *["served 0x00061a80 400000"] * 3, "out of order 0x00000000 0"]
    assert_nil wrong(RISCV, "nested", report(:passed, *lines, back: :asked))
    assert_match(/it said sum/, wrong(RISCV, "nested", report(:passed, *(lines - [lines[2]]), lines[2], back: :asked)))
    assert_nil wrong(ARM, "nested", report(:passed, *(lines - [lines[1]]), back: :asked))
    assert_match(/did not say: registers lost/, wrong(RISCV, "nested", report(:passed, *(lines - [lines[1]]), back: :asked)))
  end

  def fault(cause, text, at: "20001b20", stack: "20000fc0") = ["fault: cause #{cause}", text, "fault: at #{at}", "fault: stack #{stack}"]

  def test_the_exceptions_of_a_riscv_core
    { "undefined" => fault("00000002", "no instruction"), "unaligned" => fault("00000004", "a load off its alignment"),
      "own_stack" => [*fault("00000007", "a store refused"), "words below the stack unchanged"],
      "main_stack" => fault("00000007", "a store refused", stack: "1ffffff0") }.each do |name, lines|
      assert_nil wrong(RISCV, name, report(:faulted, *lines)), name
      assert_match(/cause 5, not/, wrong(RISCV, name, report(:faulted, "fault: cause 00000005", *lines.drop(1))))
      assert_match(/outside what provokes it/, wrong(RISCV, name, report(:faulted, *lines.map { _1.sub("20001b20", "20001b30") })))
      assert_match(/only when asked/, wrong(RISCV, name, report(:faulted, *lines, back: :asked)))
      assert_match(/after 10\.0 s, not within/, wrong(RISCV, name, report(:faulted, *lines, seconds: 10.0)))
    end
    assert_match(/does not say: words below/, wrong(RISCV, "own_stack", report(:faulted, *fault("00000007", "a store refused"), "words below the stack changed")))
    assert_match(/the stack at 536874944/, wrong(RISCV, "main_stack", report(:faulted, *fault("00000007", "a store refused"))))
  end

  def test_the_faults_of_an_arm_core
    limit = ["fault exception 00000003", "fault cfsr 00100000", "fault hfsr 40000000", "fault frame missing"]
    assert_nil wrong(ARM, "main_stack", report(:faulted, *limit))
    assert_match(/no stack-limit/, wrong(ARM, "main_stack", report(:faulted, limit[0], "fault cfsr 00010000", *limit.drop(2))))
    assert_nil wrong(ARM, "stack_limit", report(:faulted, "stack limit set", *limit, "stack guard intact"))
    assert_nil wrong(ARM, "seed_no_stack_limit", report(:failed, "stack guard overwritten", back: :asked))
  end

  def test_what_hangs
    %w[hang hang_masked].each do |name|
      assert_nil wrong(RISCV, name, report(:interrupted, "hangs from here on", seconds: 12.2))
      assert_match(/after 3\.0 s/, wrong(RISCV, name, report(:interrupted, "hangs from here on")))
      assert_match(/does not say/, wrong(RISCV, name, report(:interrupted, "hung", seconds: 12.2)))
    end
    %w[clocks_hang seed_early_fault seed_no_counter].each do |name|
      assert_nil wrong(RISCV, name, report(:not_run, seconds: 16.0))
      assert_match(/had a console/, wrong(RISCV, name, report(:not_run, seconds: 12.0, console: true)))
      assert_match(/passed, not not_run/, wrong(RISCV, name, report(:passed, seconds: 12.0)))
      assert_match(/not in BOOTSEL: needs_hand/, wrong(RISCV, name, report(:not_run, state: :needs_hand, back: nil, seconds: nil)))
      assert_match(/never started/, wrong(RISCV, name, report(:not_run, why: "the loaded firmware never started", back: nil, seconds: nil)))
    end
  end

  def test_the_recorder_of_timed_pulses
    assert_nil wrong(ARM, "recorder", report(:passed, "board_recorder ok", back: :asked))
    assert_match(/failed, not passed/, wrong(ARM, "recorder", report(:failed, back: :asked)))
    assert_nil wrong(ARM, "seed_turn_cut", report(:failed, "board_recorder: quiet during a turn 00000000", back: :asked))
    assert_match(/another line/, wrong(ARM, "seed_turn_cut", report(:failed, "board_recorder: written behind the quiet, the byte 00000000", back: :asked)))
    name = "seed_pulse_never_reports"
    assert_nil wrong(RISCV, name, report(:interrupted, "board_recorder: a turn without an end 00000000"))
    assert_match(/it never wrote/, wrong(RISCV, name, report(:interrupted, "a line alone: ok")))
    assert_match(/after 12\.0 s/, wrong(RISCV, name, report(:interrupted, "board_recorder: a turn without an end 00000000", seconds: 12.0)))
  end

  def test_the_serial_line
    assert_nil wrong(ARM, "serial_line", report(:passed, "board_serial_line ok", back: :asked))
    assert_nil wrong(RISCV, "seed_quiet_unrung", report(:failed, "board_serial_line: no doorbell for the quiet 00000000", back: :asked))
    assert_match(/another line/, wrong(ARM, "seed_queue_kept", report(:failed, "board_serial_line: a loss told to the next 00000001", back: :asked)))
  end

  def test_the_strip
    assert_nil wrong(RISCV, "color_led", report(:passed, "alone ok", back: :asked))
    assert_nil wrong(ARM, "seed_short_latch", report(:failed, "alone: the latch cut short 00001450", back: :asked))
    assert_match(/another line/, wrong(ARM, "seed_fast_pulses", report(:failed, "alone: the latch cut short 00001450", back: :asked)))
  end

  # The word of the firmware before says that the look at a pad came behind it.
  def test_a_look_at_a_pad_comes_behind_its_own_case
    look = S.behind(2)
    assert_nil look.call(report(:passed, "board_pad_left: behind 70616402"))
    assert_match(/not case 2/, look.call(report(:passed, "board_pad_left: behind 70616401")))
    assert_match(/not case 2/, look.call(report(:passed, "board_pad_left ok")))
    assert_match(/not passed/, look.call(report(:failed, "board_pad_left: behind 70616402")))
  end

  # What the runner was asked for, each run ended by a board that needs no hand.
  def runs_of(target, image)
    config = File.join(@dir, "config")
    File.write(config, "picotool /usr/bin/picotool\n")
    elf(target, "rp2350_#{image}_facts")
    runs = []
    ended = report(:not_run)
    runner = Class.new { define_method(:initialize) { |**given| runs << given }; define_method(:call) { ended } }
    capture_io { refute S.on_board(config:, firmware: @dir, logs: @dir, image:, runner:) }
    runs
  end

  def test_the_files_say_which_cases_run
    { RISCV => %w[facts nested undefined unaligned own_stack main_stack hang hang_masked clocks_hang recorder],
      ARM => %w[facts nested undefined stack_limit main_stack hang hang_masked clocks_hang recorder] }.each do |target, names|
      flash = runs_of(target, "interstate75w")
      assert_equal(names, flash.map { File.basename(_1[:elf], ".elf").delete_prefix("rp2350_interstate75w_") })
      assert_equal [target], flash.map { _1[:target] }.uniq
      assert_operator runs_of(target, "sram").size, :>, names.size
    end
    lines = runs_of(RISCV, "sram").select { _1[:elf].end_with?("serial_line.elf") }
    assert_equal [90], lines.map { _1[:deadline] }
    assert_empty runs_of(Rp2Chips::RP2350_ARM.with(image: 0x0021_0142), "sram")
  end
end
