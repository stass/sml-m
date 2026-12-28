#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require_relative "firmware_hex"

# The names of the files that install the firmware on Zephyr's boards, from an identity
# line that a stand-in for the linked firmware has at a virtual address of its own.
class TestFirmwareHex < Minitest::Test
  AT = 0x2000

  Stand = Struct.new(:line) do
    def extent(_name) = 0x20000000...(0x20000000 + line.bytesize)
    def load_address(_name, _size) = AT
    def loaded(range) = ("\0".b * range.size).tap { _1[AT, line.bytesize] = line.b }
  end

  def named(build, board, release = "0.1") = FirmwareHex.named(build, Stand.new("smlmicro 00000002 #{release} #{board}\n\0"))

  def test_the_name
    assert_equal "smlmicro-0.1-microbit.hex", named("microbit_ready", "micro:bit-V2")
    assert_equal "smlmicro-0.1-dev-microbit-bluetooth.hex", named("microbit_bluetooth", "micro:bit-V2", "0.1-dev")
  end

  def test_what_gets_no_name
    wrong = assert_raises(FirmwareFile::Refused) { named("dongle_ready", "micro:bit-V2") }
    assert_equal "dongle_ready is a firmware of the micro:bit-V2, not of the nRF52840-Dongle", wrong.message
    assert_raises(FirmwareFile::Refused) { named("dongle_ready", "nRF52840-Dongle", "../0.1") }
  end
end
