#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# The reading of a firmware's file, over files written here: a sound one, and one
# for each fault that would leave a board without its firmware or with its old
# program.

require "minitest/autorun"
require_relative "firmware_file"

class TestFirmwareFile < Minitest::Test
  SLOT = AppSlot.new(<<~TEXT)
    #define	SMLM_SLOT_ERASED_BYTE			0xFF
    #define	SMLM_SLOT_RP2040_ERASE_BYTES		0x1000
    #define	SMLM_SLOT_RP2040_HEADER_ADDRESS		0x10100000
  TEXT
  START = 0x10000000
  CODE = Random.new(1).bytes(5000)
  RANGES = [[START, CODE], [SLOT.header_address, SLOT.erased_unit]].freeze

  # The pages of a sound file: the code's two sectors, whole, then the header's unit.
  def pages
    code = CODE.ljust(8192, "\0")
    Array.new(32) { [START + _1 * 256, code[_1 * 256, 256]] } +
      Array.new(16) { [SLOT.header_address + _1 * 256, "\xff".b * 256] }
  end

  def file(pages, family: 0xe48bff56, count: pages.size)
    pages.each_with_index.map do |(address, bytes), number|
      [0x0A324655, 0x9E5D5157, 0x2000, address, 256, number, count, family, bytes, 0x0AB16F30].pack("V8a476V")
    end.join
  end

  def findings(bytes, chip: "rp2040") = FirmwareFile.findings(bytes, RANGES, SLOT, FirmwareFile::CHIPS.fetch(chip).first)

  def test_a_sound_file = assert_empty(findings(file(pages)))

  def test_a_file_that_keeps_the_program
    assert_includes findings(file(pages.first(32))), "it does not erase the slot's header, or reaches past it"
    dirty = pages.tap { _1.last[1] = "\0".b * 256 }
    assert_includes findings(file(dirty)), "it does not erase the slot's header, or reaches past it"
  end

  def test_a_file_that_reaches_the_program
    past = pages + Array.new(16) { [SLOT.header_address + 4096 + _1 * 256, "\0".b * 256] }
    assert_includes findings(file(past)), "0x10101000 is not as the firmware has it"
  end

  def test_a_sector_that_the_firmware_does_not_name
    [0x10080000, 0].each do |start|
      empty = Array.new(16) { [start + _1 * 256, "\0".b * 256] }
      assert_includes findings(file(pages.insert(32, *empty))), "0x#{start.to_s(16)} is not as the firmware has it"
    end
  end

  def test_a_wrong_count = assert_includes(findings(file(pages, count: 47)), "block 0 states 47 blocks of 48")
  def test_a_wrong_family = assert_includes(findings(file(pages, family: 0xe48bff57)), "block 0 is for the family 0xe48bff57")

  def test_a_board_of_another_chip
    line = "smlmicro 00000001 0.1 KB2040\n"
    assert_equal %w[0.1 kb2040], FirmwareFile.release_and_board(line, "rp2040")
    wrong = assert_raises(FirmwareFile::Refused) { FirmwareFile.release_and_board(line, "rp2350") }
    assert_equal "the firmware names no board of the RP2350 that has a file", wrong.message
  end

  # A release's name of digits, that of a build before it, and one that would put the
  # file elsewhere.
  def test_the_release_in_the_name
    named = ->(release) { FirmwareFile.release_and_board("smlmicro 00000001 #{release} Raspberry Pi Pico\n", "rp2040") }
    assert_equal %w[0.1 pico], named.call("0.1")
    assert_equal %w[0.1-dev pico], named.call("0.1-dev")
    ["0.1-dev/x", "../0.1", "0.1-", "dev"].each do |other|
      wrong = assert_raises(FirmwareFile::Refused) { named.call(other) }
      assert_match(/\Athe firmware's identity line has no version .*#{Regexp.escape(other)}/, wrong.message)
    end
  end

  def test_the_family_of_each_chip
    arm = 0xe48bff59
    assert_empty findings(file(pages, family: arm), chip: "rp2350")
    assert_includes findings(file(pages, family: arm)), "block 0 is for the family 0xe48bff59"
    # The other kind of the RP2350's cores, whose files are not taken for each other.
    riscv = arm + 1
    assert_includes findings(file(pages, family: riscv), chip: "rp2350"), "block 0 is for the family 0xe48bff5a"
    assert_empty findings(file(pages, family: riscv), chip: "rp2350-riscv")
    assert_includes findings(file(pages, family: arm), chip: "rp2350-riscv"), "block 0 is for the family 0xe48bff59"
    line = "smlmicro 00000001 0.1 Raspberry Pi Pico 2 RISC-V\n"
    assert_equal %w[0.1 pico2-riscv], FirmwareFile.release_and_board(line, "rp2350-riscv")
    assert_raises(FirmwareFile::Refused) { FirmwareFile.release_and_board(line, "rp2350") }
  end

  # The loader would erase the header's unit with the firmware's last sector's number.
  def test_a_sector_that_is_not_whole
    assert_includes findings(file(pages.reject { |address, _| address == START + 31 * 256 })), "the blocks from 0x10001000 are not one sector"
  end

  def test_a_page_twice
    assert_includes findings(file(pages.insert(32, *pages[16, 16]))), "block 32 holds 0x10001000 twice"
  end

  def test_bytes_that_are_not_the_firmwares
    other = pages.tap { _1[3][1] = "\1".b * 256 }
    assert_equal ["0x10000300 is not as the firmware has it"], findings(file(other))
  end

  def test_a_file_cut_short
    assert_equal ["it is not whole blocks of 512 bytes"], findings(file(pages)[0...-1])
    assert_equal ["it is not whole blocks of 512 bytes"], findings("")
  end
end
