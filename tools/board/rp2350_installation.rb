#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Whether an installation of a firmware on an RP2350 of revision A2 can be cut:
# every state of the flash on the way, given to the model of that revision's
# search for a firmware, which must end. Where it does not end, neither the
# firmware nor the USB loader starts, and only a debug probe cures the board.
#
#   ruby tools/board/rp2350_installation.rb FILE.uf2 [EARLIER.uf2 ...]
#
# takes the installation of FILE over an erased flash of 4 MB, the Pico 2's, and
# over each EARLIER file, in every order of ORDERS. It exits 1 where a state
# hangs, or where the ROM does not take the file's firmware after the last page.
# Each EARLIER file is laid on an erased flash, with nothing left from before it.
#
# An installation is a row of steps. For a dragged file the loader erases a sector
# before the first page that it writes there; picotool erases some sectors and
# then writes them. A page is 256 bytes, and the order of the pages is the
# computer's. A cut falls between two steps, or within one. Of a cut within a
# step one thing is taken, the word that says where a block leads: it can hold
# any value then, so each value that leads to an opening mark is tried, one link
# at a time. Any other word that a cut step leaves half changed is not, nor is a
# second installation that begins on such a flash.
#
# The orders are a sample. What holds in every order, and for every value of any
# link, is a count: a list that does not end needs three opening marks in the
# flash at once. A list of one block that comes back to it has ended or is
# refused; one of two either comes back to its first, which ends it, or moves on
# by the same way each time until it leaves the window. So an installation with
# most_marks below three cannot hang, as long as no cut step makes a new mark.

require_relative "rp2350_rom_search"
require_relative "target_text"

module Rp2350Installation
  PAGE = 256
  SECTOR = Rp2350RomSearch::SECTOR
  FLASH_BYTES = 4 * 1024 * 1024
  FLASH_BASE = 0x10000000
  ERASED_SECTOR = ("\xFF".b * SECTOR).freeze
  MARK = [Rp2350RomSearch::START_MARK].pack("V").freeze
  FILE_BLOCK = 512
  FILE_LIMIT = Rp2350RomSearch::WINDOW / PAGE * FILE_BLOCK
  FILE_STARTS = [0x0A324655, 0x9E5D5157].freeze
  FILE_END = 0x0AB16F30
  FAMILY_PRESENT = 0x2000
  NOT_MAIN_FLASH = 0x0001
  FIRMWARE_FAMILIES = [0xE48BFF59, 0xE48BFF5A].freeze # the Cortex-M33's, Hazard3's
  ANY_ADDRESS_FAMILY = 0xE48BFF57 # of the page that picotool puts first

  Refused = Class.new(StandardError)

  # One step of an installation at an offset of the flash. The bytes are what
  # stands there after it.
  Step = Data.define(:kind, :offset, :bytes) do
    def sector = offset / SECTOR
    def to_s = "%s of 0x%06x" % [kind, offset]
  end

  # What a row of states gave: how many there were; those in which the search
  # does not end, each named by the last step before it; how many values of a link
  # cut within a step were tried, and the steps where one hangs; and the search
  # over the last state.
  Outcome = Data.define(:states, :hanging, :torn, :hanging_torn, :last) do
    def hangs? = [hanging, hanging_torn].any?(&:any?)
    def passes? = !hangs? && !last.firmware.nil?
  end

  # An order in which the pages may be sent: a function of their offsets in the
  # file's order, and whether every sector is erased before the first page.
  Order = Data.define(:name, :erased_first, :arrange) do
    def self.of(name, erased_first: false, &arrange) = new(name:, erased_first:, arrange:)

    # The steps that install the pages, each offset to its bytes, in the file's
    # order.
    def steps(pages)
      erased = {}
      written = arrange.call(pages.keys).each_with_object([]) do |offset, steps|
        steps << erase(offset / SECTOR) unless erased.key?(offset / SECTOR)
        erased[offset / SECTOR] = true
        steps << Step.new(kind: :write, offset:, bytes: pages.fetch(offset))
      end
      erased_first ? written.partition { |step| step.kind == :erase }.flatten : written
    end

    private

    def erase(sector) = Step.new(kind: :erase, offset: sector * SECTOR, bytes: ERASED_SECTOR)
  end

  BY_SECTOR = ->(pages) { pages.sort.chunk_while { |a, b| a / SECTOR == b / SECTOR }.to_a }

  # The shuffled orders are the same in each run.
  ORDERS = [
    Order.of("as in the file", &:itself),
    Order.of("rising", &:sort),
    Order.of("rising, every sector erased first", erased_first: true, &:sort),
    Order.of("sectors from the last") { |pages| BY_SECTOR.call(pages).reverse.flatten },
    Order.of("the first sector last") { |pages| BY_SECTOR.call(pages).rotate(1).flatten },
    *(1..3).map do |seed|
      Order.of("sectors shuffled, #{seed}") { |pages| BY_SECTOR.call(pages).shuffle(random: Random.new(seed)).flatten }
    end,
    Order.of("one page of each sector in turn") { |pages| pages.sort_by { |page| [page % SECTOR, page] } },
    Order.of("pages from the last") { |pages| pages.sort.reverse },
    *(1..3).map do |seed|
      Order.of("pages shuffled, #{seed}") { |pages| pages.sort.shuffle(random: Random.new(seed)) }
    end,
  ].freeze

  module_function

  def erased_flash = "\xFF".b * FLASH_BYTES

  # The flash with a file's pages in it, each offset to its bytes. What the file
  # leaves out stays, but for the sectors that it writes into.
  def installed(flash, pages)
    ORDERS.first.steps(pages).each_with_object(flash.dup) { |step, after| put(after, step) }
  end

  # Every state from the flash before to the file's last page. The search is made
  # again only where a step changed a sector that the last search looked at,
  # since it would otherwise read the same words.
  def outcome(flash, pages, order, bound: nil)
    now = flash.dup
    search = Rp2350RomSearch.search(now, bound:)
    states = 1
    hanging = search.endless? ? ["before the first step"] : []
    torn = 0
    hanging_torn = []
    order.steps(pages).each do |step|
      put(now, step) if step.kind == :write
      values, hangs = links_cut_within(now, step, bound)
      put(now, step) if step.kind == :erase
      torn += values
      hanging_torn << "within the #{step}" if hangs
      search = Rp2350RomSearch.search(now, bound:) if search.sectors.include?(step.sector)
      states += 1
      hanging << "after the #{step}" if search.endless?
    end
    Outcome.new(states:, hanging:, torn:, hanging_torn:, last: search)
  end

  # The most opening marks that the flash holds at once, in any order and with any
  # cut between two steps: a sector holds what was there or what the file has.
  def most_marks(flash, pages)
    old = marks_in(flash, 0, flash.bytesize).group_by { |mark| mark / SECTOR }.transform_values(&:size)
    new = marks_in(installed(erased_flash, pages), 0, FLASH_BYTES).group_by { |mark| mark / SECTOR }.transform_values(&:size)
    old.merge(new) { |_, before, after| [before, after].max }.values.sum
  end

  # The cuts within a step that leave a block whole but for its link, over the
  # flash in which the step's blocks stand whole, after a write or before an
  # erase: how many values of a link were tried, and whether one of them hangs.
  def links_cut_within(flash, step, bound)
    links = links_within(flash, step.offset, step.bytes.bytesize)
    return [0, false] if links.empty?

    goals = marks(flash)
    hangs = links.any? do |mark, link|
      torn = flash.dup
      goals.any? do |goal|
        torn[link, 4] = [goal - mark].pack("V")
        Rp2350RomSearch.search(torn, bound:).endless?
      end
    end
    [links.size * goals.size, hangs]
  end

  # Each whole block whose link lies in a range: its mark, and the link's offset.
  def links_within(flash, offset, size)
    from = [offset - Rp2350RomSearch::BLOCK_BYTES, 0].max
    marks_in(flash, from, offset + size - from).filter_map do |mark|
      link = Rp2350RomSearch.link_offset(flash, mark)
      [mark, link] if link&.between?(offset, offset + size - 4)
    end
  end

  # Every offset in the ROM's window at which an opening mark is read, those
  # beyond the flash's end included, where it answers with its bytes again.
  def marks(flash)
    found = marks_in(flash, 0, flash.bytesize)
    (0...Rp2350RomSearch::WINDOW).step(flash.bytesize).flat_map { |again| found.map { |mark| again + mark } }
  end

  def marks_in(flash, offset, size)
    range = flash.byteslice(offset, size)
    found = []
    at = range.byteindex(MARK)
    while at
      found << offset + at if ((offset + at) % 4).zero?
      at = range.byteindex(MARK, at + 1)
    end
    found
  end

  def put(flash, step)
    flash[step.offset, step.bytes.bytesize] = step.bytes
  end

  # A UF2 file's pages, in the file's order, by their offset in a flash of 4 MB.
  # Taken is a file that the loader writes whole, as one installation: a page
  # that belongs at any address may stand first, as picotool puts one for revision
  # A2, and the rest is one firmware's, numbered from zero up to its total. On
  # other files the loader passes over blocks, or forgets which sectors it has
  # erased. An address beyond the part writes into it where the part answers.
  def pages_of_uf2(bytes)
    unless bytes.bytesize.between?(1, FILE_LIMIT) && (bytes.bytesize % FILE_BLOCK).zero?
      raise Refused, "not a UF2 file of at most #{FILE_LIMIT} bytes"
    end

    blocks = (0...bytes.bytesize).step(FILE_BLOCK).map { |at| file_block(bytes.byteslice(at, FILE_BLOCK), at) }
    first, firmware = blocks.partition.with_index { |block, i| i.zero? && block.family == ANY_ADDRESS_FAMILY }
    numbered = firmware.each_with_index.all? { |block, i| block.number == i && block.total == firmware.size }
    families = firmware.map(&:family).uniq
    unless numbered && families.one? && FIRMWARE_FAMILIES.include?(families.first)
      raise Refused, "not the blocks of one firmware for an RP2350, in order"
    end
    raise Refused, "a page that is there twice" if blocks.uniq(&:offset).size < blocks.size
    if first.any? { |page| firmware.any? { |block| block.offset / SECTOR == page.offset / SECTOR } }
      raise Refused, "a firmware in the sector of the page before it"
    end

    blocks.to_h { |block| [block.offset, block.page] }
  end

  FileBlock = Data.define(:offset, :family, :number, :total, :page)

  def file_block(block, at)
    first, second, flags, address, size, number, total, family = block.unpack("V8")
    whole = [first, second] == FILE_STARTS && block.unpack1("V", offset: FILE_BLOCK - 4) == FILE_END
    raise Refused, "not a UF2 block, at byte #{at}" unless whole
    unless flags.anybits?(FAMILY_PRESENT) && flags.nobits?(NOT_MAIN_FLASH)
      raise Refused, "a block that is not for a chip's flash, at byte #{at}"
    end
    unless size == PAGE && (address % PAGE).zero? &&
           address.between?(FLASH_BASE, FLASH_BASE + Rp2350RomSearch::WINDOW - PAGE)
      raise Refused, "a block that is not one page of flash, at byte #{at}"
    end

    FileBlock.new(offset: (address - FLASH_BASE) % FLASH_BYTES, family:, number:, total:, page: block.byteslice(32, PAGE))
  end

  def main(paths)
    raise Refused, "usage: rp2350_installation.rb FILE.uf2 [EARLIER.uf2 ...]" if paths.empty?

    pages, *earlier = paths.map { |path| pages_of_uf2(File.binread(path, FILE_LIMIT + 1) || "") }
    over = [["an erased flash", erased_flash]]
    paths.drop(1).zip(earlier) do |path, its|
      over << [TargetText.new(File.basename(path)).escaped, installed(erased_flash, its)]
    end
    over.map { |name, flash| report(name, flash, pages) }.all? ? 0 : 1
  end

  def report(name, flash, pages)
    puts "over #{name}: at most #{most_marks(flash, pages)} opening marks at once"
    ORDERS.map do |order|
      it = outcome(flash, pages, order)
      puts "  #{order.name}: #{it.states} states, #{it.hanging.size} hang; " \
           "#{it.torn} values of a link cut within a step, #{it.hanging_torn.size} steps hang; " \
           "at the end the firmware is #{it.last.firmware ? "" : "not "}taken"
      it.passes?
    end.all?
  end
end

if $PROGRAM_NAME == __FILE__
  begin
    exit Rp2350Installation.main(ARGV)
  rescue Rp2350Installation::Refused, Rp2350RomSearch::Unmodeled, SystemCallError => e
    warn "rp2350_installation: #{TargetText.new(e.message).escaped}"
    exit 2
  end
end
