# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Host cases of the model of the RP2350's search for a firmware
# (rp2350_rom_search.rb): each rule of the ROM by a flash on which it decides,
# and lists made at random against a walk of their links alone.

require "minitest/autorun"
require_relative "rp2350_flash_cases"

class TestRp2350RomSearch < Minitest::Test
  C = Rp2350FlashCases
  S = Rp2350RomSearch
  FOUR_MB = Rp2350Installation::FLASH_BYTES

  def lists(flash, **) = S.search(flash, **).lists.map { |list| [list.ending, list.why, list.blocks.map(&:offset)] }
  def first(blocks, **) = lists(C.flash_with(blocks, **)).first

  # A list of a first block at 0x200 and a second at 0x400, with one word of the
  # second changed.
  def with_word_of_second(index, value)
    flash = C.flash_with({ 0x200 => 0x400, 0x400 => 0x200 })
    flash[0x400 + index * 4, 4] = [value].pack("V")
    lists(flash).first
  end

  def test_a_list_ends_at_its_first_block
    assert_equal [:none, nil, []], lists(Rp2350Installation.erased_flash).first
    assert_equal [:closed, nil, [0x200]], first({ 0x200 => 0x200 })
    assert_equal [:closed, nil, [0x138, 0x50A38]], first({ 0x138 => 0x50A38, 0x50A38 => 0x138 })
    assert_equal [:closed, nil, [0x200, 0x3000, 0x240]], first({ 0x200 => 0x3000, 0x3000 => 0x240, 0x240 => 0x200 })
  end

  def test_a_list_that_closes_on_a_later_block_never_ends
    ending, _, offsets = first(C::HANG)
    assert_equal :endless, ending
    assert_equal [0x000, 0x100, 0x200, 0x100], offsets.first(4)
    assert_equal :endless, first({ 0 => 0x20000, 0x20000 => 0x31000, 0x31000 => 0x20000 }).first
    assert_equal 1, lists(C.flash_with(C::HANG)).size, "the second place is never reached"
  end

  def test_the_later_revision_gives_a_list_up_by_its_number_of_blocks
    chain = ->(count) { Array.new(count) { |i| [0x40 * i, 0x40 * ((i + 1) % count)] }.to_h }
    assert_equal :closed, lists(C.flash_with(chain.call(300))).first.first
    bound = S::A4_BLOCKS
    assert_equal :closed, lists(C.flash_with(chain.call(255)), bound:).first.first
    assert_equal [:refused, "too many blocks"], lists(C.flash_with(chain.call(256)), bound:).first.first(2)
    assert_equal [:refused, "too many blocks"], lists(C.flash_with(C::HANG), bound:).first.first(2)
  end

  def test_what_is_refused_of_a_link
    assert_equal [:refused, "a later block that leads to itself", [0x200]], first({ 0x200 => 0x400, 0x400 => 0x400 })
    assert_equal [:refused, "a link below the first block", [0x200]], first({ 0x200 => 0x400, 0x400 => 0x100 })
    assert_equal [:refused, "no block where the link leads", [0x200]], first({ 0x200 => 0x300 })
    assert_equal [:refused, "a read outside the window", [0x200]], first({ 0x200 => S::WINDOW })
    assert_equal [:refused, "a later block that leads to itself", [0x200]], with_word_of_second(3, 3), "a link in words"
  end

  def test_what_is_refused_of_a_block
    assert_equal [:refused, "a size that its items do not have", [0x200]], with_word_of_second(2, 0x000002FF)
    assert_equal [:refused, "an item of no size", [0x200]], with_word_of_second(1, 0x000000FE)
    assert_equal [:refused, "no end mark", [0x200]], with_word_of_second(4, 0)
    assert_equal [:refused, "a later block is not whole", [0x200]], with_word_of_second(1, 0x0000FFFE)
  end

  def test_where_a_list_may_begin
    assert_equal [0xFF0], first({ 0xFF0 => 0xFF0 }).last
    assert_equal [[:none, nil, []], [:closed, nil, [0x1000]]], lists(C.flash_with({ 0x1000 => 0x1000 }))
    assert_equal [[:none, nil, []], [:none, nil, []]], lists(C.flash_with({ 0x2000 => 0x2000 }))
  end

  # An opening word with no block behind it makes the ROM read on, past the 4 KB.
  def test_an_opening_word_near_the_end_of_the_place_widens_the_search
    flash = C.flash_with({ 0x1010 => 0x1010 })
    assert_equal [], lists(flash).first.last
    flash[0xFE0, 8] = [S::START_MARK, 0x0000FFFE].pack("V2")
    assert_equal [0x1010], lists(flash).first.last
  end

  def test_the_second_place_is_read_unless_the_first_gave_a_firmware
    { [C::ARM] => 1, C::RISCV => 1, [C::RP2040] => 2, [C::NOTHING] => 2,
      [C::ARM, 0x01000247, 0] => 2, [C::ARM, 0x01000406, 0, 0, 0] => 2 }.each do |items, places|
      search = S.search(C.flash_with({ 0x138 => 0x138 }, items:))
      assert_equal places, search.lists.size, items.map { |item| "%08x" % item }.join(" ")
      assert_equal places == 1, !search.firmware.nil?
    end
  end

  # A block at 0x200 that leads 4 MB up is read there again, and again above.
  def test_a_small_flash_answers_again_beyond_its_end
    expected = [0x200, 0x400200, 0x800200, 0xC00200]
    assert_equal [:refused, "a read outside the window", expected], first({ 0x200 => 0x200 + FOUR_MB })
    hang = { 0x000 => 0x100, 0x100 => 0x200 + FOUR_MB, 0x200 => 0x100 - FOUR_MB }
    assert_equal :endless, first(hang).first
  end

  def test_what_is_not_modeled_is_said
    flash = C.flash_with({ 0x138 => 0x138 }, items: [0x0100020A, 0])
    assert_match(/partition table/, assert_raises(S::Unmodeled) { S.search(flash) }.message)
    flash = C.flash_with({ 0 => 0x1000, 0x1000 => 0 })
    flash[0x1000, 128 * 4] = [S::START_MARK, 125 << 8 | 0xFE, *Array.new(124, 0), 125 << 8 | 0xFF, 0].pack("V*")
    assert_match(/where the buffer does/, assert_raises(S::Unmodeled) { S.search(flash) }.message)
  end

  # Blocks far apart, with links at random among them: what the links alone say.
  def test_random_lists_end_as_their_links_say
    random = Random.new(35)
    seen = Hash.new(0)
    600.times do
      offsets = [0x40, *Array.new(5) { random.rand(1..40) * 0x400 }].uniq
      links = offsets.to_h { |from| [from, random.rand(8).zero? ? 0x20000 : offsets.sample(random:)] }
      expected = ending_by_links(links, offsets.min)
      seen[expected] += 1
      assert_equal expected, first(links).first, links.inspect
    end
    assert_equal %i[closed endless refused], seen.keys.sort
    assert_operator seen.values.min, :>, 30
  end

  def ending_by_links(links, first)
    passed = []
    at = first
    loop do
      passed << at
      to = links.fetch(at)
      return :closed if to == first
      return :refused if to == at || !links.key?(to)
      return :endless if passed.include?(to)

      at = to
    end
  end
end
