# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Holds the linked ready-made firmware of the ESP32-S3 to what a load rests on: nothing
# of it changes flash once the vendor's start is over, nothing programs an eFuse or puts
# the chip to sleep, and the chip's second USB controller is left alone.
#
#   ruby esp32s3_code.rb --objdump OBJDUMP --objcopy OBJCOPY --list LIST... --header HEADER
#                        --image IMAGE ELF
#
# HEADER is the generated smlm_slot.h, which has the places of the slot and of the line.
# The LISTs name the vendor's routines that the firmware may have, each line a word and a name:
#
#   root NAME    a function of the start's, which no other function calls or names: the
#                chip's first code, or one that a table of the kernel's has for its start
#   flash NAME   a function that reaches flash code below a root
#   efuse NAME   a function that reads the eFuses' registers, or a table of their addresses
#   memory NAME  a function whose name says that it erases or programs and that was read to
#                copy memory alone: its name does not count, and all else of it does
#
# Flash code is a function that holds the address of a register of the two flash
# controllers, or of a routine of the ROM for SPI or flash, a table that holds one, a
# function whose name says that it erases or programs, and then whatever calls or keeps
# the address of flash code, in code or in a table.  Refused is
#
#   * flash code that the list does not name, and a name of the list that is none;
#   * a root that a function calls or names;
#   * the address of an eFuse register in a function or a table that the list does not name,
#     and a routine of the ROM that programs an eFuse, wherever it is named;
#   * the address of a register of the second USB controller, in code or in a table;
#   * a routine that starts a sleep;
#   * a boot image, IMAGE, that reaches the slot or has the identity line at another
#     place.
#
# An address is one that a function loads whole from beside its code or that a table has as
# a word.  One that is made by arithmetic is not seen, and nor is a table that is reached
# from within: a round address can be made of a small number by a shift, and no register
# of these is in the firmware that way.  This holds the firmware's own build to its rules; code that means to hide an
# address from it can.

require "open3"
require "optparse"
require "tempfile"

module Esp32s3Code
  class Error < StandardError; end

  FLASH = 0x60002000..0x60003FFF
  EFUSE = 0x60007000..0x60007FFF
  USB = 0x60080000..0x600BFFFF
  ROM = 0x40000000..0x4005FFFF

  # What the link script calls the beginning of the code.
  PLACES = %w[_stext _image_irom_vaddr].freeze
  ROM_FLASH = /spi|flash/i
  CHANGES_FLASH = /erase_(?:chip|sector|block|area|region)|(?:program_page|page_program)|write_encrypted|flash_(?:erase|write|program)/i
  ROM_PROGRAMS_EFUSE = /efuse.*(?:program|write|burn|set_timing)/i
  SLEEPS = /\A(?:esp_(?:light|deep)_sleep\w*start\w*|rtc_(?:deep_)?sleep\w*start|esp_sleep_start\w*)\z/

  IDENTITY = /\Asmlmicro \h{8} \S{1,48} [\x20-\x7e]{1,48}\n/n

  # A name, with what a compiler puts behind the parts of a function that it took apart.
  def self.plain(name) = name.sub(/\$(?:part|constprop|isra|cold)\$\d+.*\z|\.(?:part|constprop|isra|cold)\..*\z/, "")

  # The list: what each word names.
  def self.admitted(text)
    admitted = { "root" => [], "flash" => [], "efuse" => [], "memory" => [] }
    text.each_line(chomp: true) do |line|
      next if line.empty? || line.start_with?("#")

      word, name, *rest = line.split
      raise Error, "a line of the list is not understood: #{line.inspect}" unless admitted.key?(word) && name && rest.empty?

      admitted[word] << name
    end
    admitted
  end

  # Of a firmware: the symbols at each address, what each function refers to and what each
  # table of data holds.
  class Firmware
    attr_reader :names, :references, :tables

    # code is the disassembly, symbols objdump's table of them, and data the words that
    # are loaded beside the code, by address.
    def initialize(code, symbols, data)
      @names = Hash.new { |all, address| all[address] = [] }
      @objects = []
      symbols.each_line { take_symbol(_1.chomp) }
      @objects.sort_by!(&:first)
      @references = Hash.new { |all, name| all[name] = [] }
      take_code(code)
      @tables = Hash.new { |all, name| all[name] = [] }
      data.each { |address, word| (name = object_at(address)) && @tables[name] << word }
    end

    # The addresses that a name stands for.
    def addresses = @addresses ||= names.each_with_object(Hash.new { |all, name| all[name] = [] }) { |(at, all), out| all.each { out[_1] << at } }

    private

    def take_symbol(line)
      return unless line =~ /\A(\h{8}) (.{7}) (\S+)\t(\h{8})\s+(?:\.hidden )?(\S+)\z/

      address, flags, size, name = $1.to_i(16), $2, $4.to_i(16), $5
      return if flags[5, 2].include?("d") || $3 == "*ABS*" && !ROM.cover?(address)

      names[address] |= [name]
      @objects << [address, size, name] if flags[6] == "O" && size.positive?
    end

    def object_at(address)
      at = @objects.bsearch_index { |start, *| start > address } || @objects.size
      start, size, name = @objects[at - 1] unless at.zero?
      name if start && address < start + size
    end

    # Whether the code's first function is yet to come: here are the words that it loads.
    def words?(address) = names.key?(address) && (names[address] - PLACES).empty?

    # A call or a jump out of the function, and a word that it loads.
    def take_code(code)
      function = nil
      code.each_line do |line|
        if line =~ /\A(\h+) <(.+)>:\s*\z/
          function = words?($1.to_i(16)) ? nil : $2
          references[function] if function
        elsif line =~ /\t(?:call(?:4|8|12|0)|j)\t(\h+) </ || line =~ /\tl32r\ta\d+, \h+ (?:<[^>]*> )?\((\h+)/
          references[function] << $1.to_i(16) if function
        end
      end
    end
  end

  def self.names_of(firmware, address, pattern) = ROM.cover?(address) && firmware.names.fetch(address, []).grep(pattern).first

  # Each function and table with the addresses that it holds.
  def self.holders(firmware) = firmware.references.to_a + firmware.tables.to_a

  # Each function or table that is flash code, with the reason; the roots are the last.
  def self.flash_code(firmware, roots, memory)
    found = {}
    holders(firmware).each do |name, addresses|
      if (at = addresses.find { FLASH.cover?(_1) })
        found[name] ||= format("the register 0x%08x", at)
      elsif (rom = addresses.filter_map { names_of(firmware, _1, ROM_FLASH) }.first)
        found[name] ||= "the ROM's #{rom}"
      elsif firmware.references.key?(name) && name.match?(CHANGES_FLASH) && !memory.include?(plain(name))
        found[name] ||= "its name"
      end
    end
    waiting = found.keys
    users = users_of(firmware)
    until waiting.empty?
      name = waiting.shift
      next if roots.include?(plain(name))

      firmware.addresses[name].flat_map { users.fetch(_1, []) }.uniq.each do |user|
        next if found.key?(user)

        found[user] = name
        waiting << user
      end
    end
    found
  end

  # Who refers to an address, whether a function or a table.
  def self.users_of(firmware)
    [firmware.references, firmware.tables].each_with_object({}) do |all, users|
      all.each { |name, addresses| addresses.each { (users[_1] ||= []) << name } }
    end
  end

  def self.flash_findings(firmware, admitted)
    code = flash_code(firmware, admitted["root"], admitted["memory"]).reject { |name, _| firmware.tables.key?(name) && !firmware.references.key?(name) }
    known = admitted["root"] + admitted["flash"]
    code.filter_map { |name, why| "#{name} reaches flash code by #{why}, and the list does not name it" unless known.include?(plain(name)) } +
      (known - code.keys.map { plain(_1) }).map { "the list names #{_1}, which is no flash code of this firmware" }
  end

  def self.other_findings(firmware, admitted)
    readers = holders(firmware).select { |_, addresses| addresses.any? { EFUSE.cover?(_1) } }.map { |name, _| plain(name) }
    holders(firmware).flat_map { |name, addresses| addresses.uniq.filter_map { held(firmware, admitted, name, _1) } } +
      firmware.references.keys.grep(SLEEPS).map { "#{_1} puts the chip to sleep" } +
      roots_called(firmware, admitted["root"]) +
      (admitted["efuse"] - readers).map { "the list names #{_1}, which holds no address of an eFuse register" } +
      (admitted["memory"] - firmware.references.keys.map { plain(_1) }).map { "the list names #{_1}, which no function of this firmware is" }
  end

  # What is wrong with a function or a table that holds the address at.
  def self.held(firmware, admitted, name, at)
    if EFUSE.cover?(at)
      format("%s holds the address of the eFuse register 0x%08x, and the list does not name it", name, at) unless admitted["efuse"].include?(plain(name))
    elsif USB.cover?(at)
      format("%s holds the address of the second USB controller's register 0x%08x", name, at)
    elsif (rom = names_of(firmware, at, ROM_PROGRAMS_EFUSE))
      "#{name} holds the address of the ROM's #{rom}, which programs eFuses"
    end
  end

  def self.roots_called(firmware, roots)
    roots.flat_map do |root|
      addresses = firmware.addresses[root]
      firmware.references.filter_map { |name, held| "#{name} calls or names #{root}, which the start alone may" unless (held & addresses).empty? || name == root }
    end
  end

  def self.findings(firmware, admitted) = flash_findings(firmware, admitted) + other_findings(firmware, admitted)

  def self.image_findings(image, slot, identity)
    [("the boot image has #{image.bytesize} bytes, and the slot begins at #{slot}" if image.bytesize > slot),
     ("the boot image has no identity line at #{identity}" unless image.byteslice(identity, 128)&.match?(IDENTITY))].compact
  end

  def self.run(*argv)
    out, status = Open3.capture2(*argv, err: File::NULL)
    raise Error, "#{File.basename(argv.first)} failed on the firmware" unless status.success?

    out
  end

  # The disassembler cannot follow the records of the link, which the bound of the stack
  # reads, so it is given the firmware without them.
  def self.read(objdump, objcopy, elf)
    Tempfile.create("esp32s3-code") do |bare|
      run(objcopy, "--remove-relocations=*", elf, bare.path)
      Firmware.new(run(objdump, "-d", bare.path), run(objdump, "-t", bare.path), words(run(objdump, "-h", bare.path), File.binread(bare.path)))
    end
  end

  # The words of each loaded section that is no code.
  def self.words(headers, bytes)
    headers.scan(/^\s*\d+ \S+\s+(\h{8})\s+(\h{8})\s+\h{8}\s+(\h{8})\s+\S+\n\s+(.*)$/).flat_map do |size, address, offset, flags|
      flags = flags.split(", ")
      next [] unless (%w[CONTENTS ALLOC LOAD] - flags).empty? && !flags.include?("CODE")

      bytes.byteslice(offset.to_i(16), size.to_i(16)).unpack("V*").each_with_index.map { |word, i| [address.to_i(16) + 4 * i, word] }
    end
  end

  # A figure of the chip's in the generated header.
  def self.figure(header, name)
    Integer(header[/^#define\tSMLM_SLOT_ESP32S3_#{name}\t(0x\h+|\d+)$/, 1] || raise(Error, "the header has no #{name} of the ESP32-S3"))
  end

  def self.main(argv)
    given = {}
    OptionParser.new do |o|
      %i[objdump objcopy header image].each { |name| o.on("--#{name} PATH") { given[name] = _1 } }
      o.on("--list PATH") { (given[:lists] ||= []) << _1 }
    end.parse!(argv)
    abort "usage: ruby esp32s3_code.rb --objdump OBJDUMP --objcopy OBJCOPY --list LIST... --header HEADER --image IMAGE ELF" unless given.size == 5 && argv.size == 1

    firmware = read(given[:objdump], given[:objcopy], argv.first)
    raise Error, "#{argv.first} shows no code" if firmware.references.size < 100

    header = File.read(given[:header])
    found = findings(firmware, admitted(given[:lists].map { File.read(_1) }.join)) +
            image_findings(File.binread(given[:image]), figure(header, "HEADER_ADDRESS"), figure(header, "IDENTITY_ADDRESS"))
    abort found.map { "#{argv.first}: #{_1}" }.join("\n") unless found.empty?
    puts "#{argv.first}: flash changes in the vendor's start alone"
  rescue Error, OptionParser::ParseError, SystemCallError => e
    abort "esp32s3_code.rb: #{e.message}"
  end
end

Esp32s3Code.main(ARGV) if $PROGRAM_NAME == __FILE__
