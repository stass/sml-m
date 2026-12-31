#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require "tmpdir"
require_relative "firmware_flash"

# The files that install the firmware on a board with an ESP32-S3, from boot images made
# here: what a file holds, its name, and each fault that keeps it from having one.
class TestFirmwareFlash < Minitest::Test
  LINE = "smlmicro 00000002 0.1-dev T-Deck\n\0"
  HEADER = <<~TEXT
    #define	SMLM_SLOT_ERASED_BYTE			0xFF
    #define	SMLM_SLOT_ESP32S3_ERASE_BYTES		0x1000
    #define	SMLM_SLOT_ESP32S3_HEADER_ADDRESS	0x100000
    #define	SMLM_SLOT_ESP32S3_IDENTITY_ADDRESS	0x20
    #define	SMLM_SLOT_LINE_BYTES			256
    		.words = "T-Deck",
    		.flash_bytes = 0x1000000,
    		.mode = SMLM_SLOT_FLASH_MODE_DIO,
  TEXT
  SLOT = AppSlot.new(HEADER, chip: "ESP32S3")
  BOARD = FirmwareFlash.boards(HEADER).fetch("T-Deck")

  # A boot image of two segments.
  def image(line: LINE, mode: 2, size: 0x4F, chip: 9)
    segments = [line.b.ljust(64, "\0"), "code".b * 1024]
    head = [0xE9, segments.size, mode, size, 0x40378000, 0xEE, "\0\0\0", chip, 0, "\0\0\xFF\xFF".b, "\0\0\0\0", 0].pack(FirmwareFlash::HEADER)
    body = head + segments.map { [0x3C000000, _1.bytesize].pack("L<2") + _1 }.join
    body.ljust(body.bytesize | 15, "\0") + segments.join.each_byte.reduce(0xEF, :^).chr
  end

  def file(image) = image.ljust(0x100000, "\xFF".b) + "\xFF".b * 0x1000
  def findings(file, image = self.image) = FirmwareFlash.findings(file, image, SLOT, BOARD)

  def test_a_file
    assert_empty findings(file(image))
  end

  def test_faults
    whole = file(image)
    changed = ->(at, byte) { whole.dup.tap { _1.setbyte(at, byte) } }
    assert_equal ["it is no boot image"], findings(changed.(0, 0))
    assert_equal ["a byte behind the boot image is not erased"], findings(changed.(0x100FFF, 0))
    ends_erased = [0xF00...0x1000].each_with_object(whole.dup) { |range, bytes| bytes[range] = "\xFF".b * range.size }
    assert_includes findings(ends_erased), "the last page of its first erase unit is erased"
    assert_equal ["it does not end with the header's unit of the slot"], findings(whole.byteslice(0, 0x100000))
    assert_equal ["the sum of its segments is wrong", "it does not begin with the boot image"], findings(changed.(110, 1))
    assert_includes findings(changed.(1, 16)), "segment 2 does not end in the boot image"
    { { chip: 5 } => "it is for another chip", { mode: 0 } => "it has flash read in the mode 0, not in DIO",
      { size: 0x3F } => "it states another size of the flash" }.each do |given, said|
      assert_equal [said], findings(file(image(**given)), image(**given))
    end
  end

  def make(line)
    Dir.mktmpdir do |dir|
      FileUtils.mkdir_p(File.join(dir, "tdeck", "zephyr"))
      File.binwrite(File.join(dir, "tdeck", "zephyr", "zephyr.bin"), image(line:))
      path = FirmwareFlash.make(dir, "tdeck", SLOT, { "T-Deck" => BOARD }, dir)
      [File.basename(path), File.binread(path)]
    end
  end

  def test_the_list
    Dir.mktmpdir do |dir|
      path = File.join(dir, "a.bin")
      File.write(path, "abc")
      assert_equal "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad  a.bin\n", FirmwareFlash.list([path])
    end
  end

  # What the maker leaves for the builds that it is given, and nothing of an earlier run.
  def test_the_files_and_their_lists
    Dir.mktmpdir do |dir|
      %w[tdeck tdeck_busy].each do |name|
        FileUtils.mkdir_p(File.join(dir, name, "zephyr"))
        File.binwrite(File.join(dir, name, "zephyr", "zephyr.bin"), image)
      end
      header = File.join(dir, "slot.h")
      File.write(header, HEADER)
      out = File.join(dir, "out")
      run = ->(*names) { capture_io { @status = FirmwareFlash.main(["--slot", header, "--from", dir, "--out", out, *names]) }.last }
      run.("tdeck_busy")
      assert_empty run.("tdeck")
      assert_equal 0, @status
      assert_equal %w[MAPS SHA256SUMS smlmicro-0.1-dev-t-deck.bin], Dir.children(out).sort
      assert_equal "smlmicro-0.1-dev-t-deck.bin\t#{dir}/tdeck/zephyr/zephyr.map\n", File.read(File.join(out, "MAPS"))
      assert_match(/no build is called lamp/, run.("lamp"))
      assert_equal 1, @status
    end
  end

  def test_the_name
    assert_equal ["smlmicro-0.1-dev-t-deck.bin", file(image)], make(LINE)
    said = assert_raises(FirmwareFile::Refused) { make("smlmicro 00000002 0.1 KB2040\n") }
    assert_equal "tdeck is a firmware of the KB2040, not of the T-Deck", said.message
    assert_raises(FirmwareFile::Refused) { make("none\n") }
  end
end
