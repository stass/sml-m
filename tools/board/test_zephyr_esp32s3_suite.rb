# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Host cases of the checks that the ESP32-S3's emulator suite has of its own, over
# reports made from blocks in the run format. Each has seeds: reports it must refuse.

require "minitest/autorun"
require "tmpdir"
require_relative "stand_in"
require_relative "zephyr_esp32s3_suite"

class TestZephyrEsp32s3Suite < Minitest::Test
  S = ZephyrEsp32s3Suite
  EXECUTION = "0123456789abcdef"

  def report(outcome, *lines)
    text = RunFormat.block(build: "e45ae48c", execution: EXECUTION, reasons: "00000001", result: outcome.to_s,
                           body: lines.map { "out #{_1}\n" })
    BoardRun::Report.new(outcome:, status: nil, shown: [], block: text.lines.map { TargetText.new(_1) },
                         session: ZephyrQemuSuite::Session.new(state: :left), execution: EXECUTION)
  end

  # The check of a fault at pc, against an ELF that has the instruction at 0x42001234.
  def undefined(pc: "42001234", cause: "00000000", machine: ElfImage::XTENSA)
    Dir.mktmpdir do |dir|
      elf = File.join(dir, "fault.elf")
      File.binwrite(elf, StandIn.elf([], symbols: [["smlm_fault_undefined", 0x4200_1234, 0]], machine:))
      S.undefined(report(:faulted, "fault reason 00000000", "fault exccause #{cause}", *("fault pc #{pc}" if pc)),
                  BoardSuite::Context.new(earlier: {}, elf:, firmware: dir, smlm: nil, logs: dir))
    end
  end

  def test_an_illegal_instruction_at_its_address_passes = assert_nil(undefined)

  def test_another_address_cause_or_file_is_refused
    assert_match(/address 42001237, not 42001234/, undefined(pc: "42001237"))
    assert_match(/address is missing/, undefined(pc: nil))
    assert_match(/not an illegal instruction/, undefined(cause: "0000003f"))
    assert_match(/not an Xtensa ELF/, undefined(machine: ElfImage::ARM))
  end

  # The check of the float vectors, with a bound of 1,536 bytes beside the ELF.
  def float(chip: "00000009", revision: "00000000", outcome: :passed, deepest: "00000600")
    Dir.mktmpdir do |dir|
      elf = File.join(dir, "float.elf")
      File.write("#{elf}.stack", "engine thread's stack: bound 1536 bytes, configured 7680\n")
      S.qualified(report(outcome, "vectors_hold: rom of chip #{chip}", "vectors_hold: rom revision #{revision}",
                         "stack: deepest #{deepest}"),
                  BoardSuite::Context.new(earlier: {}, elf:, firmware: dir, smlm: nil, logs: dir))
    end
  end

  def test_the_listed_rom_qualifies = assert_nil(float)

  def test_another_rom_a_deeper_stack_or_a_failed_run_does_not
    assert_match(/not an ESP32-S3's/, float(chip: "00000002"))
    assert_match(/revision 1/, float(revision: "00000001"))
    assert_match(/past its bound of 1536/, float(deepest: "00000601"))
    assert_match(/not passed/, float(outcome: :failed))
  end
end
