# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Host cases of an installation on an RP2350 of revision A2 (rp2350_installation.rb)
# with a stand-in for a firmware file: cut after every erase and every page, in
# every order, over what a flash may have held. The seeds are the flashes and
# the file on which that revision's search does not end.

require "minitest/autorun"
require_relative "rp2350_flash_cases"

class TestRp2350Installation < Minitest::Test
  C = Rp2350FlashCases
  I = Rp2350Installation
  FILE_ORDER, RISING, ERASED_FIRST, FROM_THE_LAST = I::ORDERS.first(4)

  def before(file) = I.installed(I.erased_flash, file)

  # An installation of a file that stopped after so many of its steps.
  def cut(flash, file, order, count) = order.steps(file).first(count).each_with_object(flash.dup) { |step, it| I.put(it, step) }

  # The first block of each pico-sdk firmware stands where pico-sdk's linker puts
  # it, and the last ones where a debug probe's firmware for the Pico 2 and
  # MicroPython's have theirs, and in and just past the second place.
  def earlier
    {
      "erased" => I.erased_flash,
      "bytes of any value" => Random.new(9).bytes(I::FLASH_BYTES),
      "our larger firmware" => before(C.our_file(sectors: 60, block_at: 0x200, seed: 3)),
      "our smaller firmware, for RISC-V" => before(C.our_file(sectors: 20, items: C::RISCV, seed: 4)),
      "pico-sdk, ending in the first 4 KB" => before(C.pico_sdk_file(last_block: 0xE00)),
      "pico-sdk, ending in the second 4 KB" => before(C.pico_sdk_file(last_block: 0x1800)),
      "pico-sdk, ending at 0xc1d8" => before(C.pico_sdk_file(last_block: 0xC1D8)),
      "pico-sdk for RISC-V, ending at 0xc1d8" => before(C.pico_sdk_file(last_block: 0xC1D8, items: C::RISCV)),
      "pico-sdk, ending at 0x50a38, past our file" => before(C.pico_sdk_file(last_block: 0x50A38)),
      "our firmware, cut over pico-sdk's" =>
        cut(before(C.pico_sdk_file(last_block: 0x50A38)), C.our_file(block_at: 0x200, seed: 5), I::ORDERS.last, 333),
    }
  end

  # No state on the way hangs, and after the last the ROM takes our one block and
  # follows no other.
  def test_no_cut_installation_hangs
    { 0x110 => [C::ARM], 0x138 => C::RISCV, 0xF8 => [C::ARM], 0xFEC => [C::ARM] }.each do |block_at, items|
      file = C::LAST_PAGE.merge(C.our_file(block_at:, items:))
      steps = file.size + file.size.fdiv(I::SECTOR / I::PAGE).ceil
      torn = earlier.to_a.product(I::ORDERS).sum do |(name, flash), order|
        outcome = I.outcome(flash, file, order)
        assert_equal [steps + 1, [], []], [outcome.states, outcome.hanging, outcome.hanging_torn], "over #{name}, #{order.name}"
        assert outcome.last.firmware, name
        assert_equal [[block_at]], outcome.last.lists.map { |list| list.blocks.map(&:offset) }, name
        outcome.torn
      end
      assert_operator torn, :>, 1000
    end
  end

  # picotool gives a pico-sdk firmware that it seals a third block. No whole link
  # closes such a list on another block than its first. A cut within the erase of
  # the later blocks can, while the first still stands: never in an order that
  # begins with the first sector.
  def test_a_longer_list_hangs_a_link_that_was_cut_alone
    lists = [{ 0x138 => 0x50A38, 0x50A38 => 0x50A60, 0x50A60 => 0x138 },
             { 0x138 => 0x1400, 0x1400 => 0x30000, 0x30000 => 0x1200, 0x1200 => 0x138 }]
    file = C.our_file(sectors: 90)
    lists.product(I::ORDERS) do |blocks, order|
      outcome = I.outcome(C.flash_with(blocks), file, order)
      assert_empty outcome.hanging, order.name
      assert_empty outcome.hanging_torn, order.name if [FILE_ORDER, RISING, ERASED_FIRST].include?(order)
      assert outcome.hanging_torn.all?(/\Awithin the erase of 0x0(01|30|50)000\z/), order.name
    end
    lists.each { |blocks| refute_empty I.outcome(C.flash_with(blocks), file, FROM_THE_LAST).hanging_torn }
  end

  # The first sector's erase uncovers the list, until our block is written. With
  # the second sector erased before the first, nothing is uncovered.
  def test_a_list_in_the_second_4_kb_hangs_a_cut_installation
    flash = C.link(before(C.our_file(block_at: 0x200, seed: 3)), C::HANG, at: 0x1000)
    outcome = I.outcome(flash, C.our_file, FILE_ORDER)
    assert_equal ["after the erase of 0x000000", "after the write of 0x000000"], outcome.hanging
    assert outcome.last.firmware
    [ERASED_FIRST, FROM_THE_LAST].zip([["after the erase of 0x000000"], []]) do |order, hanging|
      assert_equal hanging, I.outcome(flash, C.our_file, order).hanging, order.name
    end
    refute_predicate I.outcome(flash, C.our_file, FILE_ORDER, bound: Rp2350RomSearch::A4_BLOCKS), :hangs?
  end

  def test_a_list_in_the_first_4_kb_hangs_before_the_installation
    outcome = I.outcome(C.flash_with(C::HANG), C.our_file, FILE_ORDER)
    assert_equal ["before the first step"], outcome.hanging
  end

  # No whole link leads to blocks above both places. A cut within the write of
  # the page that holds our link can make one, where two blocks there lead to
  # each other: a copy of a whole firmware, or a list made to hang.
  def test_blocks_above_both_places_hang_a_link_that_was_cut_alone
    { "a pico-sdk firmware's copy" => { 0x000 => 0xC000, 0xC000 => 0x000 }, "a list" => C::HANG }.each do |name, blocks|
      outcome = I.outcome(C.flash_with(blocks, at: 0x200000), C.our_file, FILE_ORDER)
      assert_empty outcome.hanging, name
      assert_equal ["within the write of 0x000100"], outcome.hanging_torn, name
    end
    single = C.flash_with({ 0x200000 => 0x200000 })
    refute_predicate I.outcome(single, C.our_file, FILE_ORDER), :hangs?
  end

  def test_a_file_whose_list_closes_on_its_second_block_hangs
    outcome = I.outcome(I.erased_flash, C.our_file(blocks: C::HANG), FILE_ORDER)
    assert_equal "after the write of 0x100f00", outcome.hanging.last
    assert_equal "after the write of 0x000200", outcome.hanging.first
  end

  # The search is made again only where a step changed what it looked at.
  def test_the_searches_left_out_would_have_given_the_same
    flash = C.link(before(C.pico_sdk_file(last_block: 0x50A38)), C::HANG, at: 0x1000)
    file = C.our_file(sectors: 4)
    I::ORDERS.each do |order|
      now = flash.dup
      hanging = order.steps(file).filter_map do |step|
        I.put(now, step)
        "after the #{step}" if Rp2350RomSearch.search(now).endless?
      end
      assert_equal hanging, I.outcome(flash, file, order).hanging, order.name
    end
  end

  # picotool's page at the flash's end comes first in a file, so a list whose
  # last block lies in that sector meets the erase of it before the first sector's.
  def test_the_files_own_order_is_tried
    flash = C.flash_with({ 0x138 => 0x50A38, 0x50A38 => 0x3FF000, 0x3FF000 => 0x138 })
    file = C::LAST_PAGE.merge(C.our_file)
    assert_equal ["within the erase of 0x3ff000"], I.outcome(flash, file, FILE_ORDER).hanging_torn
    assert_empty I.outcome(flash, file, RISING).hanging_torn
  end

  # Fewer than three opening marks cannot make a list that does not end, in any
  # order of the pages and with any links.
  def test_the_most_opening_marks_at_once
    assert_equal [1, 2], earlier.values.map { |flash| I.most_marks(flash, C.our_file) }.uniq.sort
    assert_equal 3, I.most_marks(C.flash_with({ 0 => 0x200000, 0x200000 => 0x201000, 0x201000 => 0 }), C.our_file)
    twice = I.installed(before(C.pico_sdk_file(last_block: 0x50A38)), C.pico_sdk_file(last_block: 0xC1D8))
    assert_equal 3, I.most_marks(twice, C.our_file), "the last block of the firmware before the earlier one"
    I::ORDERS.each { |order| refute_predicate I.outcome(twice, C.our_file, order), :hangs?, order.name }
    assert_equal 3, I.most_marks(C.flash_with(C::HANG), C.our_file), "three in the sector that the file has one in"
  end

  def test_two_opening_marks_never_hang
    places = [0x100, 0x1100]
    ways = places.product((0...Rp2350RomSearch::WINDOW).step(I::FLASH_BYTES).to_a).map(&:sum)
    ways.product(ways) do |links|
      flash = C.flash_with(places.zip(links).to_h)
      refute_predicate Rp2350RomSearch.search(flash), :endless?, links.inspect
    end
  end

  # The end mark's value within a block is no end.
  def test_a_link_is_found_by_the_blocks_items
    file = C.our_file(items: [C::ARM, 0x000003FE, Rp2350RomSearch::END_MARK, 0])
    flash = C.flash_with({ 0x000 => 0xC000, 0xC000 => 0x000 }, at: 0x200000)
    assert_equal ["within the write of 0x000100"], I.outcome(flash, file, FILE_ORDER).hanging_torn
  end

  def uf2_block(address, number = 0, total = 1, family: 0xE48BFF59, flags: 0x2000, size: 256, ending: 0x0AB16F30)
    [0x0A324655, 0x9E5D5157, flags, address, size, number, total, family].pack("V8") +
      ("\x01".b * 476) + [ending].pack("V")
  end

  def any_address_page(address = 0x10FFFF00) = uf2_block(address, 0, 2, family: 0xE48BFF57, flags: 0xA000)

  def test_a_uf2_file_is_read_by_its_addresses
    file = any_address_page + uf2_block(0x10000000, 0, 2) + uf2_block(0x10000100, 1, 2)
    assert_equal [0x3FFF00, 0x000, 0x100], I.pages_of_uf2(file).keys
  end

  def test_what_is_refused_of_a_uf2_file
    page = uf2_block(0x10000000)
    { /at most/ => ["", page + "x"], /not a UF2 block/ => ["x" * 512, uf2_block(0x10000000, ending: 0)],
      /not for a chip's flash/ => [uf2_block(0x10000000, flags: 0x2001), uf2_block(0x10000000, flags: 0)],
      /not one page/ => [uf2_block(0x20000000), uf2_block(0x10000080), uf2_block(0x10000000, size: 128)],
      /twice/ => [uf2_block(0x10000000, 0, 2) + uf2_block(0x10000000, 1, 2),
                  uf2_block(0x10000000, 0, 2) + uf2_block(0x10400000, 1, 2)],
      /sector of the page/ => [any_address_page + uf2_block(0x103FF000)],
      /one firmware/ => [
        any_address_page, uf2_block(0x10000000, family: 0xE48BFF56),
        uf2_block(0x10000000, 0, 2) + uf2_block(0x10000100, 1, 2, family: 0xE48BFF5A),
        uf2_block(0x10000000, 0, 2) + uf2_block(0x10000100, 0, 2), # one number twice
        uf2_block(0x10000000, 0, 1) + uf2_block(0x10000100, 1, 1), # a number past the total
        uf2_block(0x10000000, 0, 2) + uf2_block(0x10000100, 1, 3), # another total
        uf2_block(0x10000000, 0, 2) + any_address_page + uf2_block(0x10000100, 1, 2)
      ] }.each do |message, files|
      files.each { |bytes| assert_match(message, assert_raises(I::Refused) { I.pages_of_uf2(bytes) }.message) }
    end
  end

  def test_a_damaged_uf2_file_is_read_or_refused
    whole = uf2_block(0x10000000, 0, 2) + uf2_block(0x10000100, 1, 2)
    random = Random.new(2)
    500.times do
      bytes = whole.dup
      3.times { bytes.setbyte(random.rand(bytes.bytesize), random.rand(256)) }
      assert I.pages_of_uf2(bytes).keys.all? { |offset| offset.between?(0, I::FLASH_BYTES - I::PAGE) }
    rescue I::Refused => e
      refute_empty e.message
    end
  end

  # A file whose block is no firmware hangs nothing, and is not taken.
  def test_a_file_that_the_rom_does_not_take_does_not_pass
    outcome = I.outcome(I.erased_flash, C.our_file(items: [C::RP2040]), FILE_ORDER)
    refute_predicate outcome, :hangs?
    refute_predicate outcome, :passes?
  end
end
