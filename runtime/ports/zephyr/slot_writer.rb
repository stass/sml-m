# SPDX-License-Identifier: BSD-2-Clause
#
# frozen_string_literal: true

# Holds a linked ready-made firmware whose slot is flash that Zephyr's driver writes to one
# writer of that flash: the slot's (glue/slot.c).  That only a start without an engine
# calls it is the matter of a check of our sources (zephyr_slot).  The engine reads the program from the slot for as long as it lives.
#
#   ruby slot_writer.rb ELF
#
# The firmware is linked with --emit-relocs.  Zephyr's flash map is its functions, a
# record of each range of flash that the firmware names, and a table of all of them where
# something asks for it.  Refused is a place of the loaded image, in code or in a table,
# that refers to
#
#   * the map, from outside it, unless it is in the slot's writer;
#   * the device of the flash, which a range's record names, unless it is in the map or
#     in the kernel's list of what it starts.
#
# What finds the device by its name or in the kernel's list of devices, calls the vendor's
# routines for the controller, or writes its registers itself, is not seen.

require_relative "../arm-m/stack_elf"

module SlotWriter
  RECORD = /\A(default_flash_map|global_\w+_partition_ORD_\d+)\z/
  MAP = /\Aflash_area_|#{RECORD}/
  WRITER = /\Asmlm_zephyr_slot_(erase|write)\z/
  STARTED = "initlevel"

  # A function, or a record of the map, with the addresses that it takes.
  Holder = Data.define(:name, :range)

  module_function

  def holders(elf)
    records = elf.relocations.filter_map(&:symbol).select { _1.name.match?(RECORD) }.uniq
    (elf.functions.map { [_1.name, _1.start, _1.size] } + records.map { [_1.name, _1.value, _1.size] })
      .map { |name, start, size| Holder.new(name:, range: start...start + size) }
  end

  def findings(elf)
    holders = holders(elf)
    referring = elf.relocations.select(&:symbol).map do |r|
      [holders.find { _1.range.cover?(r.place) }&.name ||
         elf.section_at(r.place) || format("%08x", r.place), r.symbol.name]
    end
    devices = referring.filter_map { |by, name| name if by.match?(RECORD) }.grep(/\A__device_/).uniq
    raise StackBound::Error, "the flash map names #{devices.size} devices, not one" unless devices.one?

    referring.uniq.filter_map do |by, name|
      refused = (name.match?(MAP) && !by.match?(MAP) && !by.match?(WRITER)) ||
                (devices.include?(name) && !by.match?(MAP) && by != STARTED)
      "#{by} refers to #{name}" if refused
    end
  end

  def main(argv)
    raise ArgumentError, "usage: slot_writer.rb ELF" unless argv.one?

    found = findings(StackBound::Elf.new(File.binread(argv.first), code: %w[text]))
    found.each { warn "slot_writer: #{_1}" }
    puts "slot writer: the one writer of flash" if found.empty?
    found.empty? ? 0 : 1
  rescue StackBound::Error, ArgumentError, SystemCallError => e
    warn "slot_writer: #{e.message}"
    1
  end
end

exit SlotWriter.main(ARGV) if $PROGRAM_NAME == __FILE__
