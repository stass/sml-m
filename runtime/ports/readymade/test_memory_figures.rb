# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require_relative "memory_figures"

# The two linkers' maps, and the rules that no firmware of a port breaks: a source with
# no line, one that keeps less than its line, and a kind whose code stays behind.
class TestMemoryFigures < Minitest::Test
  LLD = <<~MAP
             VMA              LMA     Size Align Out     In      Symbol
        20000bd0         1001a000    17e40     8 .text
        20000bd0         1001a000       40     4         lib/libengine.a(i2c.c.obj):(.text.start)
        20000bd1         1001a001        0     1                 start
        20000c14         20000c14      1e0     4         lib/libengine.a(i2c.c.obj):(.bss.parts)
        20000df4         20000df4        8     4         ports/a.dir/board_x.c.obj:(.bss.led_words)
  MAP

  GNU = <<~MAP
    Discarded input sections

     .bss.gone      0x00000000       0x10 app/libapp.a(gone.c.obj)

    Linker script and memory map

    bss             0x20003618     0x52f2
     .bss.short     0x20003618        0x4 app/libapp.a(port.c.obj)
                    0x20003618                short
     .bss.a_name_that_takes_a_line
                    0x2000361c       0x20 zephyr/libzephyr.a(port.c.obj)
     *fill*         0x2000363c        0x2 
    a_section_that_takes_a_line
                    0x20003640       0x10 load address 0x00046164
  MAP

  def placed(text) = MemoryFigures::LinkMap.inputs(text).map { [_1.source, _1.variable, _1.address, _1.bytes] }

  def test_the_map_of_lld
    assert_equal [["i2c.c", "", 0x20000bd0, 0x40], ["i2c.c", "parts", 0x20000c14, 0x1e0], ["board_x.c", "led_words", 0x20000df4, 8]],
                 placed(LLD)
  end

  def test_the_map_of_gnu_ld
    assert_equal [["port.c", "short", 0x20003618, 4], ["port.c", "a_name_that_takes_a_line", 0x2000361c, 0x20]], placed(GNU)
  end

  Section = Data.define(:addr, :size, :flags)
  Image = Data.define(:loaded_sections)

  CODE = Section.new(addr: 0x20000bd0, size: 0x40, flags: 6)
  DATA = Section.new(addr: 0x20000c14, size: 0x1e8, flags: 3)
  ARENA = [0x20000e00, 0x1000].freeze

  # The link of the first map: a section of code, one of data, and an arena behind them.
  def link(text: LLD, data: DATA, arena: ARENA, behind: [])
    MemoryFigures::Link.new(Image.new([CODE, data, *behind]), MemoryFigures::LinkMap.inputs(text), arena)
  end

  def found(list, without = nil, of: link)
    MemoryFigures.findings(of, MemoryFigures::DriverData.new(list), without).map { _1[/\A\w+: \S+/] }
  end

  WHOLE = "i2c 480 i2c.c\nleds 8 board_*.c:led_*\n"

  def test_a_source_keeps_what_its_line_states
    assert_empty found(WHOLE)
    assert_empty found("i2c - lib/*\nleds 8 board_x.c\n")
    assert_equal ["driver_data: i2c.c"], found(WHOLE.sub("480", "481"))
    assert_equal ["driver_data: i2c.c"], found(WHOLE.sub("480", "479"))
  end

  # A source whose data is gone still has its line's bytes to take back.
  def test_a_source_that_keeps_nothing_of_its_line_is_refused
    assert_equal ["driver_data: i2c.c"], found("i2c 5 i2c.c\n", of: link(text: LLD.lines[2], data: DATA.with(size: 4), arena: [0x20000c18, 8]))
  end

  # Room that a linker script makes, an arena behind the gap of an aligned section, and
  # a map that says nothing.
  def test_memory_that_no_source_has_is_refused
    assert_equal ["unplaced: 4104"], found(WHOLE, of: link(data: DATA.with(size: 0x11e8), arena: [0x20001e00, 8]))
    assert_equal ["unplaced: 4104"], found(WHOLE, of: link(arena: [0x20001e00, 8]))
    assert_equal ["unplaced: 496"], found(WHOLE, of: link(text: ""))
  end

  def test_an_arena_within_a_section_is_no_part_of_the_figure
    arena = [DATA.addr + 0x10, 0x20]
    assert_equal CODE.size + 4 + DATA.size - 0x20, link(arena:).outside
    behind = [Section.new(addr: DATA.addr + DATA.size, size: 0x10, flags: 3)]
    assert_equal link(arena:).outside + 0x10, link(arena:, behind:).outside
    assert_raises(MemoryFigures::Error) { link(arena: [DATA.addr + 0x10, 0x1000]) }
  end

  def test_a_source_with_no_line_is_refused
    assert_equal ["unlisted_data: board_x.c"], found("i2c 480 i2c.c\nleds 8 board_*.c:strip_*\n")
  end

  def test_a_kind_left_out_leaves_no_byte
    assert_equal ["left_out: the"], found(WHOLE, "i2c")
    assert_empty found(WHOLE, "pwm")
  end

  def test_a_list_that_says_nothing_sure_is_refused
    ["i2c many i2c.c\n", "i2c 1 i2c.c\ni2c 2 i2c.c\n"].each do |list|
      assert_raises(MemoryFigures::Error) { MemoryFigures::DriverData.new(list) }
    end
  end
end
