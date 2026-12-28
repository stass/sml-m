#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Names the files that install the ready-made firmware on the boards that Zephyr runs
# on, by the release and the board that each firmware's identity line states:
#
#   ruby tools/board/firmware_hex.rb --from DIR --out OUT
#
# DIR holds the files as Zephyr's build left them, checked, each NAME.hex of FILES beside
# the directory NAME of its build. The files that OUT held before go first. OUT/MAPS
# then has a line for each file: its name, a tab, and the linker's map of its firmware.

require "fileutils"
require "optparse"
require_relative "elf_image"
require_relative "firmware_file"

module FirmwareHex
  # The board that each build's identity line has to name, and the file's word for it.
  # Two builds for one board have one identity, so only the build tells them apart.
  FILES = {
    "microbit_ready" => ["micro:bit-V2", "microbit"],
    "microbit_bluetooth" => ["micro:bit-V2", "microbit-bluetooth"],
    "nrf54l15_ready" => ["nRF54L15-PDK", "nrf54l15-pdk"],
    "dongle_ready" => ["nRF52840-Dongle", "nrf52840-dongle"],
  }.freeze
  IDENTITY = "smlm_ready_identity"
  # Far above any address that these chips' flash has, and what is read of a firmware.
  FLASH = (0...0x200000)

  module_function

  # The file's name for the firmware elf that the build called name made.
  def named(name, elf)
    wanted, word = FILES.fetch(name)
    range = elf.extent(IDENTITY)
    address = elf.load_address(IDENTITY, range.size)
    release, board = FirmwareFile.identity(elf.loaded(FLASH)[address, range.size].b)
    return "smlmicro-#{release}-#{word}.hex" if board == wanted

    raise FirmwareFile::Refused, "#{name} is a firmware of the #{TargetText.new(board)}, not of the #{wanted}"
  end

  def make(from, out)
    FileUtils.mkdir_p(out)
    FileUtils.rm_f([FirmwareFile::MAPS, *Dir.glob("smlmicro-*.hex", base: out)].map { File.join(out, _1) })
    made = FILES.keys.to_h do |name|
      built = File.join(from, name, "zephyr", "zephyr")
      to = File.join(out, named(name, ElfImage.new(File.binread("#{built}.elf"))))
      FileUtils.cp(File.join(from, "#{name}.hex"), to)
      [to, "#{built}.map"]
    end
    FirmwareFile.list(out, made)
    made.keys
  end

  def main(argv)
    options = {}
    OptionParser.new { |o| %i[from out].each { |name| o.on("--#{name} DIR") { options[name] = _1 } } }.parse!(argv)
    abort "usage: firmware_hex.rb --from DIR --out OUT" unless options.size == 2 && argv.empty?

    make(options[:from], options[:out]).each { puts "#{_1}: #{File.size(_1)} bytes" }
    0
  rescue FirmwareFile::Refused, ElfImage::Malformed, SystemCallError => e
    warn "firmware_hex.rb: #{e.message}"
    1
  end
end

exit FirmwareHex.main(ARGV) if $PROGRAM_NAME == __FILE__
