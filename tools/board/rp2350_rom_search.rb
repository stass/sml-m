# SPDX-License-Identifier: BSD-2-Clause AND BSD-3-Clause
# frozen_string_literal: true

# A model of how the boot ROM of RP2350 revision A2 looks for a firmware in the
# flash: which lists of blocks it reads, and whether its reading ends. Written
# from Raspberry Pi's source of that ROM, the repository pico-bootrom-rp2350 at
# tag A2, commit fd6104450fa8f55c11c0c9b54dbc69a27537130f, whose notice stands
# below. The ROM's rules, by file of src/main/arm and line:
#
#   varm_flash_boot.c 26, 352, 392  a list begins in the first 4 KB of flash or
#                                   in the 4 KB that begin at the second place
#   varm_flash_boot.c 74-76         the second place is 0x1000, unless the
#                                   one-time memory names another size
#   varm_flash_boot.c 365-388       the second place is not read once the first
#                                   gave a firmware that verifies
#   varm_flash_boot.c 486-529       a list is followed until it ends or is
#                                   refused, with no count of its blocks
#   varm_blocks.c 72-75             a list ends at its first block, no other
#   varm_blocks.c 76-104            the flash is read by at most 128 words into a
#                                   buffer of 160; a read past the window refuses
#   varm_blocks.c 105-131           a first block is searched for, word by word;
#                                   a later one stands where the link leads
#   varm_blocks.c 148-173           the items' sizes add up to the size that the
#                                   last one states, and the end mark follows
#   varm_blocks.c 177-196           the link: no later block leads to itself, and
#                                   none below the first
#   varm_blocks.c 316-575           what of a block makes it a firmware
#   varm_nsboot.c 215-228           the way into the USB loader makes the same
#                                   search, with the button held too
#
# ../native/native_generic_flash.h 94-97 gives the window: 16 MB, whatever part
# the board has. A smaller part answers an address beyond it with the same bytes
# again, and the model reads it so.
#
# Outside the model, each refused by Unmodeled and never passed over: a partition
# table, and a block that ends at the edge of what the buffer holds. Outside it
# and not seen by it: a chip whose one-time memory was written; the normal
# start's attempts to read the flash in its faster modes before the one that the
# loader uses; bits that read differently from one read to the next; a restart
# that a program asked for as an update of the second place, after which that
# place is read whatever the first gave.
#
# Copyright (c) 2023 Raspberry Pi (Trading) Ltd.
#
# Redistribution and use in source and binary forms, with or without
# modification, are permitted provided that the following conditions are met:
#
# 1. Redistributions of source code must retain the above copyright notice, this
#    list of conditions and the following disclaimer.
#
# 2. Redistributions in binary form must reproduce the above copyright notice,
#    this list of conditions and the following disclaimer in the documentation
#    and/or other materials provided with the distribution.
#
# 3. Neither the name of the copyright holder nor the names of its contributors
#    may be used to endorse or promote products derived from this software
#    without specific prior written permission.
#
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
# ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
# WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
# DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
# FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
# DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
# SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
# CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
# OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
# THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

module Rp2350RomSearch
  START_MARK = 0xFFFFDED3
  END_MARK = 0xAB123579
  SECTOR = 4096
  PLACES = [0x0000, 0x1000].freeze
  PLACE_BYTES = 4096
  WINDOW = 16 * 1024 * 1024
  A4_BLOCKS = 256              # the block at which revision A4 gives a list up
  BLOCK_BYTES = 0x280          # the longest block that the ROM reads

  Unmodeled = Class.new(StandardError)

  # One block that the ROM took: the offset in the window of its first word, and
  # its words from there up to the item that ends it.
  Block = Data.define(:offset, :words)

  # What came of one place. ending is :none (no block), :closed (back at the
  # first), :refused, with why, or :endless.
  List = Data.define(:place, :ending, :why, :blocks) do
    def endless? = ending == :endless

    # Whether the ROM surely takes this list's firmware and looks no further. A
    # list of which the model cannot say it answers false, so the second place
    # is read in more cases than the ROM reads it, never in fewer.
    def firmware?
      return false unless ending == :closed

      images = blocks.select { |block| Items.image?(block.words) }
      images.one? && Items.plain_firmware?(images.first.words)
    end
  end

  # One search: the lists in the order in which they were read, and the sectors
  # of the flash that were looked at. A change elsewhere leaves it as it is.
  Search = Data.define(:lists, :sectors) do
    def endless? = lists.any?(&:endless?)
    def firmware = lists.find(&:firmware?)
  end

  # The offset of the word that says where the block at an opening mark leads, or
  # nil where no whole block stands there.
  def self.link_offset(flash, mark) = Reading.new(flash, mark, {}).link_offset

  # The search over a flash's bytes, whose size is a power of two. The search is
  # the same with the button held and without. bound is the number of the block
  # at which a list is given up; revision A2 has none.
  def self.search(flash, bound: nil)
    sectors = {}
    lists = PLACES.each_with_object([]) do |place, read|
      break read if read.any? { |list| list.endless? || list.firmware? }

      read << Reading.new(flash, place, sectors).list(bound)
    end
    Search.new(lists:, sectors: sectors.keys)
  end

  # A block's items, by their first word: a code, and a size in words.
  module Items
    LAST = 0xFF
    IGNORED = 0xFE
    IMAGE_TYPE = 0x0142        # the code with its size, one word
    PARTITION_TABLE = 0x0A
    VECTOR_TABLE = 0x03
    ENTRY_POINT = 0x44
    EXECUTABLE = 0x1
    CHIP = 0x7000
    RP2350 = 0x1000
    BLOCK_WORDS = (2..96)      # what the ROM takes of a firmware's block

    module_function

    def code(word) = word & 0xFF
    def size(word) = (word >> 8) & (word.anybits?(0x80) ? 0xFFFF : 0xFF)
    def partition_table?(words) = (words[1] & 0x7F) == PARTITION_TABLE
    def image?(words) = (words[1] & 0xFFFF) == IMAGE_TYPE

    # An RP2350's executable with no hash, signature, version or load map. One
    # that has them may fail the ROM's checks.
    def plain_firmware?(words)
      flags = words[1] >> 16
      return false unless BLOCK_WORDS.cover?(words.size)
      return false unless (flags & 0xF) == EXECUTABLE && (flags & CHIP) == RP2350

      at = 2
      while at < words.size
        return false unless plain_item?(words[at])

        at += size(words[at])
      end
      true
    end

    def plain_item?(word)
      case code(word)
      when IGNORED then size(word).positive?
      when VECTOR_TABLE then size(word) == 2
      when ENTRY_POINT then [3, 4].include?(size(word))
      else false
      end
    end
  end

  # The reading of one place. The buffer and its four figures are the ROM's, in
  # words: whether a block is found can depend on how much of it was read.
  class Reading
    BUFFER_WORDS = 160
    READ_WORDS = 128
    WORD = 0xFFFFFFFF
    WINDOW_WORDS = WINDOW / 4

    Refused = Class.new(StandardError)
    private_constant :Refused

    def initialize(flash, place, sectors)
      @flash = flash
      @place = place
      @sectors = sectors
      @buffer = []
      @at = 0                    # where the next block is looked for in the buffer
      @base = place / 4          # the window's word that the buffer begins with
      @next = place / 4          # the window's word that is read next
      @first = nil
      @search_end = (place + PLACE_BYTES) / 4
    end

    # A list is endless when the reading comes back to where it was: the buffer
    # holds the flash's words from @base to @next, so three figures are all that
    # decides what follows.
    def list(bound)
      blocks = []
      states = {}
      while (block = next_block)
        raise Unmodeled, "a partition table at 0x%06x" % block.offset if Items.partition_table?(block.words)

        blocks << block
        raise Refused, "too many blocks" if blocks.size == bound
        return ended(:endless, blocks) if bound.nil? && states.key?([@at, @base, @next])

        states[[@at, @base, @next]] = true
      end
      ended(blocks.empty? ? :none : :closed, blocks)
    rescue Refused => e
      ended(:refused, blocks, e.message)
    end

    def link_offset
      fill while @buffer.size < BUFFER_WORDS
      last = last_item
      (@base + last + 1) * 4 if last
    rescue Refused
      nil
    end

    private

    def ended(ending, blocks, why = nil) = List.new(place: @place, ending:, why:, blocks: blocks.freeze)

    # The next block, or nil where the ROM finds the list's end or no list.
    def next_block
      loop do
        start_buffer if @at == @buffer.size
        return if @base + @at == @first

        fill
        if @first
          raise Refused, "no block where the link leads" unless @buffer[@at] == START_MARK
        else
          @at = (@at...@buffer.size).find { |i| @buffer[i] == START_MARK } || @buffer.size
          return if @at == @buffer.size && @next >= @search_end
          next if @at == @buffer.size
        end
        next drop_before_mark if @at.positive?

        last = last_item
        return take_block_and_follow_link(last) if last
        raise Refused, "a later block is not whole" if @first

        @at = 1
      end
    end

    def start_buffer
      @buffer = []
      @at = 0
      @base = @next
    end

    def fill
      left = WINDOW_WORDS - @next
      raise Refused, "a read outside the window" unless left.between?(1, WINDOW_WORDS)

      count = [BUFFER_WORDS - @buffer.size, left, READ_WORDS].min
      @buffer.concat(words(@next, count))
      @next += count
    end

    def words(from, count)
      at = (from * 4) % @flash.bytesize
      kept = [count, (@flash.bytesize - at) / 4].min
      @sectors[at / SECTOR] = @sectors[(at + kept * 4 - 1) / SECTOR] = true
      read = @flash.unpack("V#{kept}", offset: at)
      kept == count ? read : read + words(from + kept, count - kept)
    end

    def drop_before_mark
      @buffer.shift(@at)
      @base += @at
      @at = 0
    end

    # The place in the buffer of the item that ends a whole block, or nil where
    # the block does not end in the buffer.
    def last_item
      at = 1
      while at < @buffer.size
        size = Items.size(@buffer[at])
        raise Refused, "an item of no size" if size.zero?
        return closing(at, size) if Items.code(@buffer[at]) == Items::LAST

        at += size
      end
    end

    def closing(at, size)
      raise Refused, "a size that its items do not have" unless at - 1 == size
      raise Unmodeled, "a block that ends where the buffer does" if at + 2 >= @buffer.size
      raise Refused, "no end mark" unless @buffer[at + 2] == END_MARK

      at
    end

    # The block at the buffer's start, and the way to where its link leads.
    def take_block_and_follow_link(last)
      block = Block.new(offset: @base * 4, words: @buffer.first(last).freeze)
      link = [@buffer[last + 1]].pack("L").unpack1("l").quo(4).truncate
      if @first.nil?
        @first = @base
      elsif link.zero?
        raise Refused, "a later block that leads to itself"
      end
      follow(link)
      block
    end

    def follow(link)
      return @at = link if link.between?(0, @buffer.size - 1)

      @next = (@base + link) & WORD
      raise Refused, "a link below the first block" if @next < @first

      @at = @buffer.size
    end
  end
  private_constant :Reading
end
