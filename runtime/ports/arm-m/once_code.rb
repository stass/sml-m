# frozen_string_literal: true

# SPDX-License-Identifier: BSD-2-Clause
#
# The code of a firmware that no engine and no interrupt reaches, and the
# constants that no other code reads: what runs only at the start, once an image,
# to check and load it, or between two runs of the engine.  A port that copies its
# code to RAM leaves these in flash.  Nothing declares them: they are what is left
# when everything is taken away that the functions named as running and every
# handler but the reset's can reach in the stack bound's graph (stack_bound.rb),
# which knows the targets of the calls through a pointer or refuses the firmware.
# So no code between two polls of a stop is fetched from flash.
#
# What a handler enters by one of the functions that --seldom names with it, and in no
# other way, is taken for code that no interrupt reaches: work so rare that the handler
# may wait for flash.  While flash cannot be read, the line of that handler must be masked.
#
# With --write it writes two parts of a memory script, which name the input
# section of each such function, and of each such constant of the firmware's
# archives.
# They come from a link that places all code in RAM, and serve the
# firmwares that the port gives them to; the stack bound refuses one that runs any of the
# functions while an engine runs (running_from_flash).  With --placed it refuses a
# firmware that has such a function outside the sections named:
#
#   once_in_ram   a function that nothing running reaches lies in RAM;
#   flash_in_handler  with --constants, a function that a handler reaches holds the
#                 address of a constant of an archive in one of the sections named,
#                 which lie in flash, so that no interrupt waits for flash, nor
#                 comes where flash cannot be read.  Neither the text that the
#                 linker merges is seen here nor a constant whose address the start
#                 hands on in a variable.
#
# The graph is as good as the lines of the target file: one that leaves out a
# target of a call hides it from both checks.
#
# A constant stays in RAM when running code, or data that stays, holds its
# address.  One that the start hands to running code in a variable is left in
# flash and read there as an image's bytes are: no graph of calls shows it, and
# nothing refuses it.  Data that every link leaves in flash, in the sections that
# --constants names, does not stay: what a board's table alone holds, as the
# functions of its devices' operations, is read behind the table and lies beside it.
#
# Not seen: the constants of the firmware's own objects and the code of the
# run-time library, which stay in RAM, a function that shares its input section
# with one that runs, and the text that the linker merges.
#
# The map is the linker's, of the same link.  Every input is untrusted, as in the
# stack bound.
#
# Usage: once_code.rb --objdump PATH --mcpu CPU --nm PATH --vectors SYM
#   [--interrupts ENTRY,TABLE] --code SECTION,... [--boundaries SYMBOL,...] [--targets FILE]...
#   [--archive FILE]... --running FUNCTION,... --map FILE
#   [--spared PREFIX,...] [--seldom HANDLER:FUNCTION,...]
#   [--constants SECTION,...]
#   (--write FILE --write-constants FILE | --placed SECTION,...) ELF [IR...]

require_relative "stack_bound"

module OnceCode
  # An input section as the linker placed it: the object it came from, as a
  # memory script names it, with a colon before one of an archive; its name, and
  # its addresses.
  Input = Data.define(:object, :name, :start, :size) do
    def cover?(address) = address >= start && address < start + size
    def constant? = name.start_with?(".rodata.")
    def archived? = object.start_with?(":")
    def pattern = "*#{object}(#{name})"
  end

  # A line of the map: address, load address, size, alignment, and for an input
  # section its archive, object and name, here a function's or a constant's.
  LINE = /\A\s*(\h+)\s+\h+\s+(\h+)\s+\d+\s+(\S+)\(([\w.+-]+)\):\((\.(?:text|rodata)\.[\w.$]+)\)\s*\z/

  # The same for a function of an object that is in no archive.
  OWN = /\A\s*(\h+)\s+\h+\s+(\h+)\s+\d+\s+\S*(\/[\w.+-]+):\((\.text\.[\w.$]+)\)\s*\z/

  # The same for a section that holds the functions of a whole object.
  WHOLE = /\A\s*\h+\s+\h+\s+(\h+)\s+\d+\s+(\S+)\(([\w.+-]+)\):\(\.text\)\s*\z/

  # The sections of one function each that the map places, and of one constant each
  # from archives, but for the run-time library's.
  def self.inputs(map, library)
    found = map.each_line.filter_map do |line|
      match = line.match(LINE) || line.match(OWN) or next
      start, size, *archive, object, name = match.captures
      next if library.include?(archive.first) || size.to_i(16).zero?

      Input.new(object: archive.empty? ? object : ":#{object}", name:, start: start.to_i(16), size: size.to_i(16))
    end
    raise StackBound::Error, "the map places no function of an archive" if found.none?(&:archived?)

    whole = map.each_line.filter_map { |line| line.match(WHOLE) }.find { |m| m[1].to_i(16).positive? && !library.include?(m[2]) }
    raise StackBound::Error, "#{whole[3]} has one section for all its functions: a build directory configured with other flags?" if whole

    found.sort_by(&:start)
  end

  # The input section that holds an address, or nil.
  def self.holder(inputs, address)
    after = inputs.bsearch_index { |input| input.start > address } || inputs.size
    found = inputs[after - 1] if after.positive?
    found if found&.cover?(address)
  end

  # The sections of functions that nothing running reaches.
  def self.once(firmware, inputs, running)
    held = firmware.code.functions.group_by { |function| holder(inputs, function.start) }
    inputs.select { |input| held.key?(input) && held[input].none? { |function| running.key?(function.start) } }
  end

  # The places that hold the address of a constant of an archive, each with the
  # constant's section.
  def self.held(firmware, constants)
    firmware.code.addresses.filter_map do |address|
      raise StackBound::Error, "the address made at 0x#{address.place.to_s(16)} is not known" if address.value.nil?

      constant = holder(constants, address.value)
      [address.place, constant] if constant
    end
  end

  # The sections of constants whose addresses nothing holds that stays in RAM:
  # running code, a constant that is held itself, or data of no archive's
  # constants, but for what the sections named hold.
  def self.unread(firmware, inputs, running, left)
    locate = StackBound.locator(firmware.code.functions)
    constants = inputs.select(&:constant?)
    held_by = Hash.new { |hash, key| hash[key] = [] }
    held(firmware, constants).each do |place, constant|
      next if left.include?(firmware.elf.section_at(place))

      held_by[holder(constants, place) || locate.call(place)&.start || :data] << constant
    end
    read = held_by.flat_map { |place, held| place == :data || running.key?(place) ? held : [] }.uniq
    read.each { |constant| read.concat(held_by.fetch(constant, []) - read) }
    constants - read
  end

  # The constants in the sections named whose addresses functions hold that a
  # handler reaches, each with the function's way from the handler.
  def self.flash_in_handler(firmware, inputs, options)
    handled = StackBound.running(firmware, options.merge(running: []))
    locate = StackBound.locator(firmware.code.functions)
    held(firmware, inputs.select(&:constant?)).filter_map do |place, constant|
      next unless (function = locate.call(place)) && handled.key?(function.start)
      next unless options.fetch(:constants, []).include?(firmware.elf.section_at(constant.start))

      "flash_in_handler: #{constant.pattern}: #{firmware.program.way(handled, function.start).join(' > ')}"
    end.uniq
  end

  def self.write(path, inputs)
    File.write(path, inputs.map(&:pattern).uniq.sort.map { |pattern| "#{pattern}\n" }.join)
  end

  def self.main(argv)
    options, elf, ir = StackBound.arguments(argv) do |o, given|
      o.on("--map FILE") { |v| given[:map] = v }
      o.on("--write FILE") { |v| given[:write] = v }
      o.on("--write-constants FILE") { |v| given[:write_constants] = v }
      o.on("--placed SECTIONS", Array) { |v| given[:placed] = v }
      o.on("--constants SECTIONS", Array) { |v| given[:constants] = v }
    end
    firmware = StackBound.firmware(options, elf, ir)
    unless firmware.findings.empty?
      warn firmware.findings.uniq.map { |finding| "#{elf}: #{finding}" }
      return 1
    end
    inputs = inputs(StackBound.read(options.fetch(:map)), options[:archives])
    running = StackBound.running(firmware, options)
    once = once(firmware, inputs, running)
    if options[:placed]
      in_ram = once.reject { |input| options[:placed].include?(firmware.elf.section_at(input.start)) }
      warn in_ram.map { |input| "#{elf}: once_in_ram: nothing that runs reaches #{input.pattern}, #{input.size} bytes" }
      from_flash = flash_in_handler(firmware, inputs, options)
      warn from_flash.map { |found| "#{elf}: #{found}" }
      return in_ram.empty? && from_flash.empty? ? 0 : 1
    end
    write(options.fetch(:write), once)
    write(options.fetch(:write_constants), unread(firmware, inputs, running, options.fetch(:constants, [])))
    0
  rescue StackBound::Error, OptionParser::ParseError, KeyError => e
    warn "#{elf || 'once_code.rb'}: #{e.message}"
    2
  end
end

exit OnceCode.main(ARGV) if $PROGRAM_NAME == __FILE__
