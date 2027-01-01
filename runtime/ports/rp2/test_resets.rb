# frozen_string_literal: true

# SPDX-License-Identifier: BSD-2-Clause
#
# A reset that the firmware makes finds the pads at rest.  Only the start, which is
# startup.c and each chip's chip_start.h, names what resets a chip: the watchdog, the
# power-on state machine, the core's request, and a reboot of the boot ROM's or pico-sdk's.
# In startup.c each way into a reset stands in the line behind the call that brings the
# pads to rest.  Test firmwares and tests are not read, nor pico-sdk's own sources.

require "minitest/autorun"

class TestResets < Minitest::Test
  RESETS = /watchdog_|WATCHDOG_|psm_|PSM_|AIRCR|SYSRESETREQ|SystemReset|reset_usb_boot|ROM_(?:FUNC_)?RE|rom_(?:func_)?reboot|enter_bootsel|enter_loader/
  # A read of the watchdog's control register is none.
  WAYS = /watchdog_hw->ctrl\b(?! & )|enter_bootsel|enter_loader/
  FIRST = /\A\s*smlm_chip_before_reset\(\);\s*\z/
  START = %w[startup.c rp2040/chip_start.h rp2350/chip_start.h].freeze
  CORES = %w[../arm-m ../cortex-m0plus ../cortex-m33 ../hazard3].freeze

  def elsewhere(rel, text)
    text.b.lines.each.with_index(1).filter_map { |line, number| "#{rel}:#{number}" if line.match?(RESETS) }
  end

  def unprepared(text)
    text.b.lines.each_cons(2).with_index(2).filter_map do |(before, line), number|
      number if line.match?(WAYS) && !before.match?(FIRST)
    end
  end

  def read(rel) = File.binread(File.join(__dir__, rel))

  def test_only_the_start_names_what_resets_a_chip
    sources = Dir.glob("{.,rp2040,rp2350,#{CORES.join(',')}}/*.{c,h,S}", base: __dir__).map { _1.delete_prefix("./") }
    sources = sources.reject { File.basename(_1).match?(/\A(?:port_)?test_/) } - START
    assert_operator sources.size, :>, 50
    assert_empty(sources.flat_map { |rel| elsewhere(rel, read(rel)) })
  end

  def test_each_way_into_a_reset_is_behind_the_rest_state
    start = read("startup.c")
    assert_empty unprepared(start)
    assert_equal 2, start.lines.each_cons(2).count { |before, line| before.match?(FIRST) && line.match?(WAYS) }
  end

  def test_another_way_is_found
    ["SCB->AIRCR = 0x05fa0004u;", "hw_set_bits(&watchdog_hw->ctrl, 1u << 31);", "watchdog_hw->load = 1;",
     "rom_func_lookup(ROM_FUNC_REBOOT);", "psm_hw->frce_off = 1;"].each { assert_equal ["pwm.c:1"], elsewhere("pwm.c", _1) }
    ["\tsmlm_chip_enter_loader(reason);\n", "\tenter_bootsel();\n", "\twatchdog_hw->ctrl = 1u << 31;\n",
     "\thw_set_bits(&watchdog_hw->ctrl, 1u << 31);\n",
     "\thw_set_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_TRIGGER_BITS);\n"].each do |way|
      assert_equal [2], unprepared("\t}\n#{way}")
      assert_empty unprepared("\tsmlm_chip_before_reset();\n#{way}")
    end
  end
end
