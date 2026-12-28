# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Holds a linked firmware of the Bangle.js 2 to what the way back to the maker's loader
# rests on. The loader is the watch's only door: what writes over it or over the chip's
# configuration memory, keeps the watchdog fed or switches the chip off, loses the watch.
#
#   ruby banglejs2_code.rb --objdump OBJDUMP --feeds COUNT ELF
#
# COUNT is 1, or 0 for a firmware that never feeds. Refused is
#
#   * a byte outside the firmware's range of flash;
#   * a start that branches or calls before it has called the first code;
#   * the address of a register of the flash controller or of the watchdog, wherever it
#     is formed or kept, but in the first code and in the feeder; there, an access to
#     any register but those that each is for;
#   * a write of the watchdog's reload register more or less often than COUNT;
#   * an access to the register that switches the chip off;
#   * a write of the slow clock's source, since the watchdog keeps that clock running;
#   * a call to the maker's Bluetooth stack, which is an instruction svc.
#
# A value that the next use of its register adds a constant to is a step on the way to
# an address, and none itself.
#
# An address is found by following the constants that each register can hold, over every
# path of every function and into the functions that are called with it by name. A
# constant is lost that goes through memory, comes back from a function, goes into one
# that is called through a pointer, or is one of more than MOST_VALUES in one place. So
# the flash controller and the watchdog are refused where their address is formed or
# kept; the switch and the clock's source, whose base many drivers use, are refused
# where they are used, and a use behind such a loss is not seen. This holds the
# firmware's own build to its rules; code that means to hide an address from it can.

require "open3"
require "optparse"
require "tempfile"
require_relative "../../../tools/board/elf_image"

module Banglejs2Code
  class Error < StandardError; end

  FIRST_CODE = "soc_early_reset_hook"
  FEEDER = "smlm_banglejs2_feed"
  # The blocks of registers whose addresses are kept to those two. The access control's
  # registers lie in the flash controller's block.
  BLOCKS = {
    "the flash controller" => 0x4001E000...0x4001F000,
    "the watchdog" => 0x40010000...0x40011000
  }.freeze
  LAST_REGIONS = 0x4001E860...0x4001E880
  RELOAD = 0x40010600
  # The flash controller's register that takes the address of a page to erase.
  ERASE = 0x4001E508
  SWITCH_OFF = 0x40000500
  CLOCK_SOURCE = 0x40000518
  # How often a firmware may write the reload register, as an option says it.
  FEEDS = { "0" => 0, "1" => 1 }.freeze
  # The supervisor calls of Zephyr's own, by number.
  ZEPHYR_CALLS = 0..3

  # What a function may do with the blocks: the blocks whose address it may form, the
  # registers that it may write and read, and the pages of flash that it may write or
  # erase, each by its first address.
  Admission = Data.define(:blocks, :writes, :reads, :pages) do
    def initialize(blocks:, writes: [], reads: [], pages: []) = super

    def write?(address) = writes.any? { _1.cover?(address) }
    def read?(address) = reads.any? { _1.cover?(address) }
  end

  # What a linked file is held to: the range of flash that it fills, the function that
  # its start calls before any other, if one has to be, what functions are admitted to,
  # and whether it is what starts the slow clock for others.
  Rules = Data.define(:range, :first_code, :admitted, :clock_source)

  ADMITTED = {
    FIRST_CODE => Admission.new(blocks: BLOCKS.keys, writes: [LAST_REGIONS], reads: BLOCKS.values),
    FEEDER => Admission.new(blocks: ["the watchdog"], writes: [RELOAD..RELOAD])
  }.freeze
  WATCH = Rules.new(range: 0x26000...0x60000, first_code: FIRST_CODE, admitted: ADMITTED, clock_source: false)

  Instruction = Data.define(:address, :function, :name, :operands, :conditional, :following)

  CONDITIONS = %w[eq ne hs cs lo cc mi pl vs vc hi ls ge lt gt le].freeze
  NAMES = %w[
    mov movw movt mvn add addw sub subw orr orn eor bic and lsl lsr adr
    ldr ldrb ldrh ldrsb ldrsh ldrd ldrex ldm ldmdb ldmia str strb strh strd strex stm stmdb stmia
    b bl bx blx pop push cmp cmn tst teq
  ].freeze
  # Those that write no register, or none but the base that a store moves.
  READERS = %w[b bl bx blx cbz cbnz tbb tbh cmp cmn tst teq push str strb strh strd strex stm stmdb stmia].freeze
  REGISTER = /\A(?:r\d+|sp|lr|pc|ip|fp|sl|sb)\z/
  ARGUMENTS = %w[r0 r1 r2 r3].freeze
  LOST_IN_A_CALL = (ARGUMENTS + %w[r12 lr]).freeze
  # The most values followed in one register: a loop that counts would never end.
  MOST_VALUES = 16

  module_function

  # The name of an instruction without its width, its flags and its condition.
  def plain_name(text)
    name = text.sub(/\.[wn]\z/, "")
    return [name, false] if NAMES.include?(name)
    return ["b", true] if name.start_with?("b") && CONDITIONS.include?(name[1..])
    return [name.delete_suffix("s"), false] if NAMES.include?(name.delete_suffix("s"))
    return [name[0..-3], true] if CONDITIONS.include?(name[-2..]) && NAMES.include?(name[0..-3])

    [name, false]
  end

  # Every instruction of the firmware by its address. One that the disassembler does not
  # know is refused, since nothing says what it does.
  def instructions(text)
    function = nil
    found = text.each_line.filter_map do |line|
      if (header = line.match(/\A\h+ <(.+)>:/))
        function = header[1]
        next
      end
      match = line.chomp.match(/\A\s*(\h+):\s+([a-z]\S*)\s*(.*)\z/) or next
      raise Error, "#{function}: an unknown instruction at #{match[1]}" if line.include?("<unknown>")

      name, conditional = plain_name(match[2])
      [match[1].hex, function, name, operands(match[3]), conditional]
    end
    found.each_with_index.to_h do |fields, index|
      [fields.first, Instruction.new(*fields, found[index + 1]&.first)]
    end
  end

  def operands(text)
    text.sub(/\s*(@|;|<).*/, "").strip.scan(/\[[^\]]*\]!?|\{[^}]*\}|[^,\s][^,]*/).map(&:strip)
  end

  # The constants that each register can hold before each instruction, over every path.
  class Constants
    def initialize(instructions, word_at)
      @instructions, @word_at = instructions, word_at
      @by_function = instructions.values.group_by(&:function)
      @before = Hash.new { |all, address| all[address] = {} }
      follow
    end

    def before(address) = @before[address]

    # The values of an operand, a register or a number; none when they are not known.
    def values(state, operand)
      case operand
      when nil then []
      when /\A#(-?\w+)\z/ then [Integer($1) & 0xFFFFFFFF]
      else state.fetch(operand, [])
      end
    end

    # What the register that an instruction writes holds behind it; nil when it writes
    # none that is followed.
    def written(instruction, state)
      target, *rest = instruction.operands
      return if READERS.include?(instruction.name) || !target&.match?(REGISTER)

      [target, result(instruction, state, target, rest)]
    end

    # The addresses that a load or a store reaches; :unknown among them when it has a
    # known base and an index that is not.
    def reached(instruction, state)
      place = instruction.operands.find { _1.start_with?("[") }
      return blocks_reached(instruction, state) unless place

      base, index, shift = place.delete("[]!").split(",").map(&:strip)
      bases = values(state, base)
      return [] if bases.empty?
      return bases.flat_map { words(instruction, _1) } unless index

      by = values(state, index)
      return [:unknown] if by.empty?

      left = left_shift(shift)
      bases.product(by).flat_map { |b, i| words(instruction, (b + (i << left)) & 0xFFFFFFFF) }
    end

    private

    # The bits of "lsl #N", none where there is no shift.
    def left_shift(text) = Integer(text ? text[/#(\w+)/, 1] : 0)

    def words(instruction, address) = instruction.name.end_with?("d") ? [address, address + 4] : [address]

    # Of a load or a store of several registers.
    def blocks_reached(instruction, state)
      base, list = instruction.operands
      return [] unless list&.start_with?("{")

      count = list.split(",").size
      first = instruction.name.end_with?("db") ? -4 * count : 0
      values(state, base.delete("!")).flat_map { |b| Array.new(count) { b + first + (4 * _1) } }
    end

    def result(instruction, state, target, rest)
      left, right, shift = rest
      case instruction.name
      when "mov", "movw" then values(state, left)
      when "movt" then values(state, target).product(values(state, left)).map { |low, high| (low & 0xFFFF) | (high << 16) }
      when "mvn" then values(state, left).map { ~_1 & 0xFFFFFFFF }
      when "adr" then relative(instruction, left)
      when "ldr" then left.start_with?("[pc") ? relative(instruction, left.delete("[]").split(",").last.strip).filter_map(&@word_at) : []
      when "add", "addw", "sub", "subw", "orr", "eor", "bic", "and", "lsl", "lsr"
        left, right = target, left unless right
        combined(instruction.name, values(state, left), values(state, right), shift)
      else []
      end
    end

    def relative(instruction, offset) = values({}, offset).map { (((instruction.address + 4) & ~3) + _1) & 0xFFFFFFFF }

    def combined(name, lefts, rights, shift)
      return [] if shift && !shift.start_with?("lsl")

      by = left_shift(shift)
      lefts.product(rights.map { _1 << by }).map do |a, b|
        value = case name
                when "add", "addw" then a + b
                when "sub", "subw" then a - b
                when "orr" then a | b
                when "eor" then a ^ b
                when "bic" then a & ~b
                when "and" then a & b
                when "lsl" then b < 32 ? a << b : 0
                when "lsr" then b < 32 ? a >> b : 0
                end
        value & 0xFFFFFFFF
      end
    end

    # In rounds, each over the places whose state grew, in the order of their addresses:
    # what several ways bring to a place is passed on once. The jumps by table of a
    # function meet in one place, which bears the function's name and goes to each of its
    # instructions.
    def follow
      places = @instructions.keys + @by_function.keys
      grown = places.to_set
      until grown.empty?
        places.each do |place|
          next unless grown.delete?(place)

          ways(place).each { |to, state| grown << to if place?(to) && join(@before[to], state) }
        end
      end
    end

    def place?(place) = @instructions.key?(place) || @by_function.key?(place)

    def ways(place)
      instruction = @instructions[place]
      return behind(instruction, @before[place]) if instruction

      @by_function[place].to_h { [_1.address, @before[place]] }
    end

    # Adds a state to the one that is known at a place; whether that said more.
    def join(known, state)
      grew = false
      state.each do |register, values|
        had = known.fetch(register, [])
        both = (had | values).first(MOST_VALUES)
        next if both.size == had.size

        known[register] = both
        grew = true
      end
      grew
    end

    # The places that run behind an instruction, each with what the registers hold there.
    def behind(instruction, state)
      after = state.dup
      register, values = written(instruction, state)
      after[register] = instruction.conditional ? values | state.fetch(register, []) : values if register
      moved_base(instruction, state, after)
      target = instruction.operands.last.to_s[/\A0x\h+\z/]&.hex
      following = instruction.following

      case instruction.name
      when "bl" then { target => after.slice(*ARGUMENTS), following => after.except(*LOST_IN_A_CALL) }
      when "blx" then { following => after.except(*LOST_IN_A_CALL) }
      when "b" then instruction.conditional ? { target => after, following => after } : { target => after }
      when "cbz", "cbnz" then { target => after, following => after }
      when "bx" then instruction.conditional ? { following => after } : {}
      else
        return {} if instruction.operands.any? { _1.match?(/\A\{.*\bpc\}/) }

        { (jumps_by_table?(instruction) ? instruction.function : following) => after }
      end
    end

    # A base that a load or a store moves by a constant.
    def moved_base(instruction, state, after)
      place = instruction.operands.find { _1.start_with?("[") } or return
      base, index = place.delete("[]!").split(",").map(&:strip)
      by = place.end_with?("!") ? index : instruction.operands[instruction.operands.index(place) + 1]
      return unless by

      after[base] = values(state, base).product(values(state, by)).map { |b, i| (b + i) & 0xFFFFFFFF }
    end

    def jumps_by_table?(instruction)
      %w[tbb tbh].include?(instruction.name) || (instruction.operands.first == "pc" && !READERS.include?(instruction.name))
    end
  end

  # The words that the ELF loads, by where they run.
  def loaded_words(image, range)
    bytes = image.loaded(range)
    image.segments.each_with_object({}) do |segment, words|
      moved = segment.paddr - segment.vaddr
      first = (segment.vaddr + 3) & ~3
      first.step(segment.vaddr + segment.filesz - 4, 4) do |address|
        words[address] = bytes.unpack1("V", offset: address + moved - range.begin)
      end
    end
  end

  def block_of(value) = BLOCKS.find { |_name, range| range.cover?(value) }&.first

  # What the start does before it has called the first code.
  def start_findings(instructions, reset, first_code)
    address = reset & ~1
    address = instructions[address].following while instructions[address] && !leaves?(instructions[address])
    call = instructions[address]
    return [] if call&.name == "bl" && instructions[call.operands.last.hex]&.function == first_code

    ["the start leaves its first instructions before it has called #{first_code}"]
  end

  # Whether the next instruction may be another than the one behind it: a jump, a call,
  # and a load of the program counter, by itself or in a list.
  def leaves?(instruction)
    %w[b bl bx blx cbz cbnz tbb tbh].include?(instruction.name) || instruction.operands.first == "pc" ||
      instruction.operands.any? { _1.match?(/\A\{.*\bpc\}/) }
  end

  def store?(instruction) = instruction.name.start_with?("st")

  # What an instruction of a function does with the registers that are watched.
  def access_findings(instruction, reached, rules)
    function, store = instruction.function, store?(instruction)
    admitted = rules.admitted[function]
    reached.filter_map do |address|
      next "#{function}: an access to the register that switches the chip off" if address == SWITCH_OFF
      next "#{function}: a write of the slow clock's source" if store && address == CLOCK_SOURCE && !rules.clock_source
      next admitted && "#{function}: an access whose address is not read" if address == :unknown

      block = block_of(address) or next
      next if store ? admitted&.write?(address) : admitted&.read?(address)

      format("%s: %s %s at %08X", function, store ? "a write to" : "a read of", block, address)
    end
  end

  # A function that is admitted to pages of flash makes no store but to the registers
  # that it is admitted to and to those pages, and erases no other page.
  # While it runs the controller takes writes, so each address has to be known.
  def writer_findings(instruction, state, constants, reached, admitted)
    return [] if admitted.nil? || admitted.pages.empty? || !store?(instruction)
    return ["#{instruction.function}: a store whose address is not read"] if reached.empty?

    strange = reached.reject { _1 == :unknown || block_of(_1) || admitted.write?(_1) || admitted.pages.include?(_1) }
    return strange.map { format("%s: a store at %08X", instruction.function, _1) } unless strange.empty?
    return [] unless reached.include?(ERASE)

    pages = constants.values(state, instruction.operands.first)
    return [] if !pages.empty? && (pages - admitted.pages).empty?

    ["#{instruction.function}: an erase of another page than its own"]
  end

  # Whether a register's value is only a step to the next one: a constant that no single
  # instruction adds is added in several, and what the first leaves is no address. The
  # next instruction that has the register then adds to it, with no way out before, and
  # what it leaves is known, so that the sum is judged in its turn.
  def stage_of_a_sum?(instructions, constants, instruction)
    register = instruction.operands.first
    mentions = /\b#{register}\b/
    following = instructions[instruction.following]
    until following.nil? || leaves?(following) || following.operands.any? { mentions.match?(_1) }
      following = instructions[following.following]
    end
    return false if following.nil? || leaves?(following) || following.conditional

    target, *rest = following.operands
    source = rest.size == 1 ? target : rest.first
    %w[add addw sub subw].include?(following.name) && [target, source] == [register, register] && rest.last.start_with?("#") &&
      constants.written(following, constants.before(following.address)).last.any?
  end

  def findings(image, text, feeds:, rules: WATCH)
    instructions = instructions(text)
    words = loaded_words(image, rules.range)
    constants = Constants.new(instructions, words)
    entry = words.fetch(rules.range.begin + 4) { raise Error, "nothing is loaded where the range begins" }
    found = rules.first_code ? start_findings(instructions, entry, rules.first_code) : []
    reloads = 0
    instructions.each_value do |instruction|
      state = constants.before(instruction.address)
      reached = constants.reached(instruction, state)
      reloads += 1 if store?(instruction) && reached.include?(RELOAD)
      admitted = rules.admitted[instruction.function]
      found.concat(access_findings(instruction, reached, rules))
      found.concat(writer_findings(instruction, state, constants, reached, admitted))
      formed = (constants.written(instruction, state)&.last || []).filter_map { block_of(_1) }
      formed = [] if formed.any? && stage_of_a_sum?(instructions, constants, instruction)
      found.concat((formed - (admitted&.blocks || [])).map { "#{instruction.function}: the address of #{_1}" })
      number = instruction.operands.first.to_s[/\A#(\w+)/, 1]
      found << "#{instruction.function}: a call to the Bluetooth stack" if instruction.name == "svc" && !ZEPHYR_CALLS.cover?(Integer(number))
    end
    found.concat(kept_findings(image, instructions, words, rules.admitted))
    found << "#{reloads} writes of the watchdog's reload register, not #{feeds}" unless reloads == feeds
    found.uniq
  end

  # Addresses that stand in the firmware as data. The constants of a function lie within
  # its symbol's extent; whatever lies behind it, or in no function, is nobody's. A word
  # that begins with an instruction, or with the second half of one, is none.
  def kept_findings(image, instructions, words, admitted)
    functions = instructions.values.map(&:function).uniq & admitted.keys
    # A symbol of Thumb code is at an odd address, one behind the function's first.
    extents = functions.to_h { |name| [name, image.extent(name).then { (_1.begin & ~1)...(_1.end & ~1) }] }
    words.filter_map do |address, value|
      next if !(block = block_of(value)) || instructions.key?(address) || inside_one?(instructions, words, address)
      next if extents.any? { |name, extent| extent.cover?(address) && admitted[name].blocks.include?(block) }

      format("the address of %s stands at %08X", block, address)
    end
  end

  # Whether an instruction of four bytes begins two bytes before a word: its first half
  # is 0xE800 or above, which no instruction of two bytes is.
  def inside_one?(instructions, words, address)
    instructions.key?(address - 2) && words.fetch(address - 4, 0) >> 16 >= 0xE800
  end

  # A linked file and its findings. The file is read once, and what is disassembled is a
  # copy of what was read: a build that writes the file meanwhile changes neither.
  def judged(objdump, path, feeds:, rules: WATCH)
    bytes = File.binread(path)
    image = ElfImage.new(bytes)
    [image, findings(image, disassembly(objdump, bytes), feeds: feeds, rules: rules)]
  end

  def disassembly(objdump, bytes)
    Tempfile.create("linked", binmode: true) do |file|
      file.write(bytes)
      file.flush
      text, errors, status = Open3.capture3(objdump, "-d", "--no-show-raw-insn", "--mcpu=cortex-m4", file.path)
      raise Error, "#{objdump}: #{errors}" unless status.success?

      text
    end
  end

  def main(argv)
    given = {}
    OptionParser.new do |o|
      o.on("--objdump PROGRAM") { given[:objdump] = _1 }
      o.on("--feeds COUNT", FEEDS.keys) { given[:feeds] = FEEDS.fetch(_1) }
    end.parse!(argv)
    path, = argv
    raise Error, "give --objdump, --feeds and one ELF" unless given.size == 2 && argv.size == 1

    _, found = judged(given[:objdump], path, feeds: given[:feeds])
    found.each { warn "#{path}: #{_1}" }
    exit(1) unless found.empty?
  rescue Error, ElfImage::Malformed, OptionParser::ParseError, SystemCallError => e
    warn "banglejs2_code: #{e.message}"
    exit(1)
  end
end

Banglejs2Code.main(ARGV) if $PROGRAM_NAME == __FILE__
