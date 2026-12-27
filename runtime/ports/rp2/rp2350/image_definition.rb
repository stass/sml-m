#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# What the RP2350's boot ROM looks for in a firmware, read from the bytes that the
# linked ELF loads, by code that shares nothing with picotool or with what made it:
#
# - the image begins with a vector table, whose first word is a stack in SRAM and
#   whose second an address of the image in Thumb state;
# - in its first 4 KB stands one block of five words that links to itself, an
#   executable for the chip's Arm cores in their secure state, with no other item;
# - the word that opens a block stands nowhere else, at any address, so the ROM's
#   search of the flash finds no second one of ours.
#
#   ruby image_definition.rb ELF
#
# Findings go to standard error, one per line, with exit 1.

require_relative "../../../../tools/board/elf_image"

module ImageDefinition
  SRAM = (0x2000_0000..0x2008_2000)
  START = 0xffff_ded3
  END_MARK = 0xab12_3579
  # The image's kind, an item of one word; and the last item, the count of the others'
  # words.
  ARM_EXECUTABLE = 0x1021_0142
  LAST_ITEM = 0x0000_01ff
  WORDS = 5
  WINDOW = 4096

  module_function

  # image: the bytes loaded from start on.
  def findings(start, image)
    first, *others = places(image)
    vector_findings(start, image) + block_findings(first, image) +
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

  def block_findings(at, image)
    return ["the image has no block"] unless at

    _, kind, last, link, ends = image.byteslice(at, WORDS * 4).unpack("V#{WORDS}")
    [("the block stands at 0x#{at.to_s(16)}, off a word" unless (at % 4).zero?),
     ("the block reaches past the first #{WINDOW} bytes" if at + WORDS * 4 > WINDOW),
     ("the block is no executable for the Arm cores" unless kind == ARM_EXECUTABLE),
     ("the block has more than one item, or none" unless last == LAST_ITEM),
     ("the block links to 0x#{link.to_i.to_s(16)} past itself" unless link&.zero?),
     ("the block has no end" unless ends == END_MARK)].compact
  end

  # The address of the first byte that the ELF loads, and the bytes from there on, zero
  # where nothing is loaded.
  def image_of(path)
    elf = ElfImage.new(File.binread(path))
    pieces = elf.segments.select { _1.filesz.positive? }
    range = pieces.map(&:paddr).min...pieces.map { _1.paddr + _1.filesz }.max
    [range.begin, elf.loaded(range)]
  end

  def main(argv)
    abort "usage: ruby image_definition.rb ELF" unless argv.size == 1

    found = findings(*image_of(argv.first))
    found.each { warn "#{argv.first}: #{_1}" }
    found.empty? ? 0 : 1
  end
end

exit ImageDefinition.main(ARGV) if $PROGRAM_NAME == __FILE__
