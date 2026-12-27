# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "board_run"

# What a firmware's ELF is for, by its own word: the RP2040, or the RP2350 on
# its Arm or on its RISC-V cores; and what the runner needs to know of each.
module Rp2Chips
  # machine: the ELF's processor; image: the kind that the block at the front
  # of an RP2350's image gives, nil without one; bootsel, running: the USB
  # products of its loader and of its firmware's console; asks_for_flash:
  # whether the configuration must allow a load into the board's flash.
  Target = Data.define(:name, :machine, :image, :bootsel, :running, :flash, :sram, :asks_for_flash)

  RP2040 = Target.new(name: "RP2040", machine: ElfImage::ARM, image: nil, bootsel: 0x0003, running: 0x000A,
                      flash: (0x1000_0000...0x1080_0000), sram: (0x2000_0000...0x2004_2000), asks_for_flash: false)
  # The flash is the smallest of its boards'.
  RP2350_ARM = Target.new(name: "RP2350 on its Arm cores", machine: ElfImage::ARM, image: 0x1021_0142, bootsel: 0x000F, running: 0x0009,
                          flash: (0x1000_0000...0x1040_0000), sram: (0x2000_0000...0x2008_2000), asks_for_flash: true)
  RP2350_RISCV = RP2350_ARM.with(name: "RP2350 on its RISC-V cores", machine: ElfImage::RISCV, image: 0x1101_0142)
  TARGETS = [RP2040, RP2350_ARM, RP2350_RISCV].freeze
  MACHINES = TARGETS.map(&:machine).uniq.freeze

  # The word that opens a block, and the bytes at an image's front that the
  # boot ROM looks for the first one in.
  BLOCK = [0xFFFF_DED3].pack("V").freeze
  WINDOW = 4096

  module_function

  def elf(path) = BoardRun.elf(path, machine: MACHINES)

  def of(path)
    file = elf(path)
    image = image_of(file)
    TARGETS.find { _1.machine == file.machine && _1.image == image } or
      raise BoardRun::Refusal, "the ELF #{path} is for no chip of this runner's: machine #{file.machine}, #{image ? format('image %08x', image) : 'no block'}"
  rescue ElfImage::Malformed => e
    raise BoardRun::Refusal, "the ELF #{path}: #{e.message}"
  end

  # The kind that the first block at the image's front gives, or nil.
  def image_of(file)
    front = file.front(WINDOW)
    at = front.index(BLOCK)
    front.byteslice(at + 4, 4).unpack1("V") if at
  end

  # Whether the ELF is loaded into flash, all of it, and not into SRAM, all of
  # it; any other is refused.
  def into_flash?(path, target)
    file = elf(path)
    return false unless file.stray(loads: [target.sram], runs: [target.sram])

    stray = file.stray(loads: [target.flash], runs: [target.flash, target.sram]) or return true
    raise BoardRun::Refusal, "the ELF #{path}: #{stray} lies outside flash and SRAM, or it is loaded into both"
  end
end
