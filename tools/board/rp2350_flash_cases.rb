# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "rp2350_installation"

# Flash contents for the tests of the RP2350's search and of an installation:
# blocks as firmware makers write them, stand-ins for their files, and lists on
# which revision A2 hangs.
module Rp2350FlashCases
  I = Rp2350Installation
  ARM = 0x10210142             # an RP2350's executable for the Cortex-M33
  RISCV = [0x11010142, 0x00000344, 0x10000001, 0x20082000].freeze # for Hazard3, with its entry point
  RP2040 = 0x00210142
  NOTHING = 0x000001FE         # an item that the ROM ignores
  HANG = { 0x000 => 0x100, 0x100 => 0x200, 0x200 => 0x100 }.freeze # three blocks that close on the second

  # The page that picotool puts first in a file for revision A2, at the end of a
  # flash of 16 MB, as one of 4 MB takes it.
  LAST_PAGE = { I::FLASH_BYTES - I::PAGE => ("\xEF".b * I::PAGE).freeze }.freeze

  module_function

  def block(items, link)
    [Rp2350RomSearch::START_MARK, *items, items.size << 8 | 0xFF, link & 0xFFFFFFFF, Rp2350RomSearch::END_MARK].pack("V*")
  end

  # Writes one block for each pair of offsets: where it stands, where it leads.
  # The first in the table is a firmware, unless items say otherwise.
  def link(flash, blocks, at: 0, items: [ARM])
    blocks.each_with_index do |(from, to), i|
      bytes = block(i.zero? ? items : [NOTHING], to - from)
      flash[at + from, bytes.bytesize] = bytes
    end
    flash
  end

  def flash_with(blocks, **) = link(I.erased_flash, blocks, **)

  def pages(bytes, at: 0) = (0...bytes.bytesize).step(I::PAGE).to_h { |page| [at + page, bytes.byteslice(page, I::PAGE)] }

  # A firmware file of ours: code, one block that leads to itself, and the
  # erased first sector of the place that a program is loaded into.
  def our_file(sectors: 40, block_at: 0x110, items: [ARM], seed: 1, blocks: { block_at => block_at })
    code = Random.new(seed).bytes(sectors * I::SECTOR)
    link(code, blocks, items:)
    pages(code).merge(pages(I::ERASED_SECTOR, at: 0x100000))
  end

  # A firmware of pico-sdk's making: a block near its start and one at its end,
  # which leads back.
  def pico_sdk_file(last_block:, items: [ARM], seed: 2)
    code = Random.new(seed).bytes((last_block / I::SECTOR + 1) * I::SECTOR)
    link(code, { 0x138 => last_block, last_block => 0x138 }, items:)
    LAST_PAGE.merge(pages(code))
  end
end
