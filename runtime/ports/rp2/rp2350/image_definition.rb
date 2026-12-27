#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# What the RP2350's boot ROM looks for in a firmware, read from the bytes that the
# linked ELF loads, by code that shares nothing with picotool or with what made it:
#
# - for the Arm cores the image begins with a vector table, whose first word is a stack
#   in SRAM and whose second an address of the image in Thumb state; for the RISC-V
#   cores with the code that the ELF names as its entry;
# - an image in flash begins at the flash's first byte, where the ROM enters one;
# - in its first 4 KB stands one block of five words that links to itself, an
#   executable for those of the chip's cores, the Arm cores in their secure state, with
#   no other item;
# - the word that opens a block stands nowhere else, at any address, so the ROM's
#   search of the flash finds no second one of ours.
#
#   ruby image_definition.rb arm|riscv ELF
#
# Findings go to standard error, one per line, with exit 1.

require_relative "../../../../tools/board/elf_image"

module ImageDefinition
  FLASH = (0x1000_0000...0x2000_0000)
  SRAM = (0x2000_0000..0x2008_2000)
  START = 0xffff_ded3
  END_MARK = 0xab12_3579
  # The image's kind for each of the chip's cores, an item of one word, with their name
  # and the machine of their ELF; and the last item, the count of the others' words.
  Cores = Data.define(:kind, :name, :machine)
  CORES = {
    "arm" => Cores.new(kind: 0x1021_0142, name: "Arm", machine: ElfImage::ARM),
    "riscv" => Cores.new(kind: 0x1101_0142, name: "RISC-V", machine: ElfImage::RISCV),
  }.freeze
  LAST_ITEM = 0x0000_01ff
  WORDS = 5
  WINDOW = 4096

  module_function

  # image: the bytes loaded from start on; entry: the ELF's.
  def findings(cores, start, image, entry)
    first, *others = places(image)
    begins = cores.machine == ElfImage::ARM ? vector_findings(start, image) : entry_findings(start, entry)
    begins << "the image does not begin the flash" if FLASH.cover?(start) && start != FLASH.begin
    begins + block_findings(cores, first, image) +
      others.map { format("the word that opens a block stands at 0x%08x too", start + _1) }
  end

  def places(bytes)
    mark = [START].pack("V")
    found = []
    at = -1
    found << at while (at = bytes.index(mark, at + 1))
    found
  end

  def vector_findings(start, image)
    stack, reset = image.unpack("V2")
    [("the image does not begin on 512 bytes" unless (start % 512).zero?),
     ("the image does not begin with a stack in SRAM" unless SRAM.cover?(stack)),
     ("the image does not name its reset" unless reset.odd? && (start...(start + image.bytesize)).cover?(reset - 1))].compact
  end

  def entry_findings(start, entry)
    start == entry ? [] : [format("the image begins at 0x%08x and is entered at 0x%08x", start, entry)]
  end

  def block_findings(cores, at, image)
    return ["the image has no block"] unless at

    _, kind, last, link, ends = image.byteslice(at, WORDS * 4).unpack("V#{WORDS}")
    [("the block stands at 0x#{at.to_s(16)}, off a word" unless (at % 4).zero?),
     ("the block reaches past the first #{WINDOW} bytes" if at + WORDS * 4 > WINDOW),
     ("the block is no executable for the #{cores.name} cores" unless kind == cores.kind),
     ("the block has more than one item, or none" unless last == LAST_ITEM),
     ("the block links to 0x#{link.to_i.to_s(16)} past itself" unless link&.zero?),
     ("the block has no end" unless ends == END_MARK)].compact
  end

  # The address of the first byte that the ELF loads, and the bytes from there on, zero
  # where nothing is loaded; and the ELF's entry.
  def image_of(path, machine)
    elf = ElfImage.new(File.binread(path), machine:)
    pieces = elf.segments.select { _1.filesz.positive? }
    range = pieces.map(&:paddr).min...pieces.map { _1.paddr + _1.filesz }.max
    [range.begin, elf.loaded(range), elf.entry]
  end

  def main(argv)
    abort "usage: ruby image_definition.rb arm|riscv ELF" unless argv.size == 2 && CORES.key?(argv.first)

    cores = CORES.fetch(argv.first)
    found = findings(cores, *image_of(argv.last, cores.machine))
    found.each { warn "#{argv.last}: #{_1}" }
    found.empty? ? 0 : 1
  end
end

exit ImageDefinition.main(ARGV) if $PROGRAM_NAME == __FILE__
