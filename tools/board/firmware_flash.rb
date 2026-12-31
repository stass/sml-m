#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Makes the files that install the ready-made firmware on the boards with an ESP32-S3,
# named by the release and the board that each firmware's identity line states:
#
#   ruby tools/board/firmware_flash.rb --slot HEADER --from DIR --out OUT NAME...
#
# HEADER is the generated header of the app slot's format. DIR has the boot image of each
# build NAME, one of FILES, as DIR/NAME/zephyr/zephyr.bin. A file is what flash gets from
# its first byte on: the boot image, erased bytes, and the header's unit of the app slot,
# erased, so that a board which has it all has no program. It gets its name only once a reading of it
# here, which shares no code with Espressif's tool that made the boot image, finds nothing
# wrong. Beside the files is the list of their digests, by which smlm install finds a
# damaged one, and the list MAPS: a line for each file with its name, a tab, and the
# linker's map of its firmware. What OUT held before goes first.

require "fileutils"
require "optparse"
require_relative "app_slot"
require_relative "firmware_file"

module FirmwareFlash
  # The board that each build's identity line has to name, and the file's word for it.
  # Three of the T-Deck's fail after a while, for the test of its watchdog.
  FILES = {
    "tdeck" => ["T-Deck", "t-deck"],
    "tdeck_busy" => ["T-Deck", "t-deck-fails-busy"],
    "tdeck_masked" => ["T-Deck", "t-deck-fails-masked"],
    "tdeck_halted" => ["T-Deck", "t-deck-fails-halted"],
  }.freeze

  # The boot image, as the chip's ROM reads it: its header, and behind it so many
  # segments, each an address, a length and the bytes. The exclusive or of all their bytes
  # and of SEED stands in the last byte of the sixteen that the segments end in.
  HEADER = "CCCCL<Ca3S<Ca4a4C"
  HEADER_BYTES = 24
  MAGIC = 0xE9
  ESP32S3 = 9
  MODES = { "QIO" => 0, "DIO" => 2 }.freeze
  SEED = 0xEF
  ERASED = 0xFF
  PAGE = 256 # bytes, the least that a write takes
  MEGABYTE = 1024 * 1024

  # As sha256sum writes one, and smlm install and a person's shasum read it.
  LIST = "SHA256SUMS"

  Board = Data.define(:flash_bytes, :mode)

  module_function

  # The boards of the generated header, by the name in the identity line.
  def boards(text)
    text.scan(/\.words = "([^"]*)",\s*\.flash_bytes = (\w+),\s*\.mode = SMLM_SLOT_FLASH_MODE_(\w+),/)
        .to_h { |words, bytes, mode| [words, Board.new(Integer(bytes), mode)] }
  end

  # What is wrong with a file that is to hold this boot image, a sentence for each fault.
  def findings(file, image, slot, board)
    return ["it is no boot image"] unless file.getbyte(0) == MAGIC && file.bytesize > HEADER_BYTES

    found = header_findings(file, board) + segment_findings(file, image.bytesize)
    found << "it does not begin with the boot image" unless file.start_with?(image)
    behind = file.byteslice(image.bytesize..) || ""
    found << "a byte behind the boot image is not erased" unless behind.each_byte.all?(ERASED)
    # smlm would take such a page for what a cut installation leaves.
    found << "the last page of its first erase unit is erased" if file.byteslice(slot.unit - PAGE, PAGE).to_s.each_byte.all?(ERASED)
    found << "it does not end with the header's unit of the slot" unless file.bytesize == slot.header_address + slot.unit
    found
  end

  def header_findings(file, board)
    _, _, mode, size, _, _, _, chip = file.unpack(HEADER)
    [("it is for another chip" unless chip == ESP32S3),
     ("it has flash read in the mode #{mode}, not in #{board.mode}" unless mode == MODES.fetch(board.mode)),
     ("it states another size of the flash" unless (MEGABYTE << (size >> 4)) == board.flash_bytes)].compact
  end

  # The segments that the ROM copies lie in the boot image and have the sum that it checks.
  def segment_findings(file, bytes)
    at = HEADER_BYTES
    sum = SEED
    file.getbyte(1).times do |number|
      length = file.byteslice(at + 4, 4)&.unpack1("L<")
      return ["segment #{number} does not end in the boot image"] unless length && at + 8 + length < bytes

      sum = file.byteslice(at + 8, length).each_byte.reduce(sum, :^)
      at += 8 + length
    end
    file.getbyte(at | 15) == sum ? [] : ["the sum of its segments is wrong"]
  end

  def make(from, name, slot, boards, out)
    image = File.binread(File.join(from, name, "zephyr", "zephyr.bin"))
    release, board = FirmwareFile.identity(image.byteslice(slot.identity_address, slot.line_bytes).to_s)
    wanted, word = FILES.fetch(name)
    raise FirmwareFile::Refused, "#{name} is a firmware of the #{TargetText.new(board)}, not of the #{wanted}" unless board == wanted

    to = File.join(out, "smlmicro-#{release}-#{word}.bin")
    made = File.join(out, "unread")
    File.binwrite(made, image.ljust(slot.header_address, ERASED.chr.b) + slot.erased_unit)
    found = findings(File.binread(made), image, slot, boards.fetch(board))
    raise FirmwareFile::Refused, "the file of #{name}: #{found.join('; ')}" if found.any?

    File.rename(made, to)
    to
  end

  def list(paths)
    paths.map { |path| "#{Digest::SHA256.file(path).hexdigest}  #{File.basename(path)}\n" }.join
  end

  def main(argv)
    options = {}
    OptionParser.new { |o| %i[slot from out].each { |name| o.on("--#{name} PATH") { options[name] = _1 } } }.parse!(argv)
    abort "usage: firmware_flash.rb --slot HEADER --from DIR --out OUT NAME..." unless options.size == 3 && argv.any?

    unknown = argv - FILES.keys
    raise FirmwareFile::Refused, "no build is called #{unknown.join(', ')}" if unknown.any?

    out = options[:out]
    FileUtils.mkdir_p(out)
    FileUtils.rm_f(["unread", LIST, FirmwareFile::MAPS, *Dir.glob("smlmicro-*.bin", base: out)].map { File.join(out, _1) })
    text = File.read(options[:slot])
    slot = AppSlot.new(text, chip: "ESP32S3")
    made = argv.to_h do |name|
      [make(options[:from], name, slot, boards(text), out), File.join(options[:from], name, "zephyr", "zephyr.map")]
    end
    File.write(File.join(out, LIST), list(made.keys))
    FirmwareFile.list(out, made)
    made.each_key { |path| puts "#{path}: #{File.size(path)} bytes" }
    0
  rescue FirmwareFile::Refused, KeyError, SystemCallError => e
    warn "firmware_flash.rb: #{e.message}"
    1
  end
end

exit FirmwareFlash.main(ARGV) if $PROGRAM_NAME == __FILE__
