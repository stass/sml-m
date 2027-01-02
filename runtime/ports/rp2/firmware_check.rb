# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# The link check of a firmware of the port, run on its linked ELF.  Its rules, beside
# the stack bound that the M-profile ports share (stack_bound.rb):
#
# no_flash_routine  The firmware links no flash routine: no symbol of
#   pico-sdk's or the boot ROM's flash code (a name holding "flash_") and
#   none of pico-sdk's generic boot ROM lookups, through which one could be
#   fetched.  The stage 2's setup stays the only flash command, so a loaded
#   image's bytes never change while the firmware runs.  One that its build names
#   as writing flash (--writes-flash) links the port's own operations (flash.h), whose
#   places all lie in the two ranges that the board keeps without power, and still no
#   other.
#
# flash_span  In such a firmware the function that runs while the flash answers no
#   read lies in SRAM, with every function that it calls by name, theirs too, and no
#   word of data among their code is an address in flash.  What it calls through a
#   register, the boot ROM's routines, and an address made by instructions are not seen.
#
# boot_calls  Phases 1 and 2 of startup run from flash before the copy to
#   SRAM, so the reset and HardFault vectors name code in .boot, and code
#   in .boot calls only code in .boot, the boot ROM, and the entry of phase
#   3, which runs after the copy.  A call through one of the linker's thunks
#   counts as a call of its target.  HardFault may name the entry of a fault's
#   record too, which only a test firmware links: a fault before the copy then
#   runs what SRAM holds, and the watchdog is all that ends it.  A RISC-V core enters
#   the image by its first bytes, in .vectors, which are held to the same.
#
# reset_stackless  The forced reset, which ends every fault, uses no stack: a fault at the
#   stack's end leaves none, and a second fault there would lock the core up with the
#   pads still driven.
#
# one_memory  An image that begins in SRAM puts nothing into flash.
#
# helper_origin  Every run-time ABI helper the firmware holds, and every
#   other name the run-time library defines, the memory functions aside,
#   comes from the library its build qualified the floating-point helpers of,
#   and the link wraps no helper: a helper of another library, or one of
#   pico-sdk's or the firmware's own, computes with code that no vector ran
#   through.
#
# memory_origin  On the RP2350 a firmware that links the port's engine has the memory
#   functions by words that the engine's library holds, and none of the C library's,
#   which is built for size and moves a byte at a time.  Which of the two a link takes
#   is the order of the libraries alone.
#
# app_slot  No firmware but a ready-made one links the start decision on the app
#   slot or the reader of the slot's header, so no other runs what it holds.
#
# A ready-made firmware, checked with SLOT, the generated header of the app slot's
# format, has these rules in that one's place:
#
# reaches_slot  Every byte that the firmware puts into flash, the next rule's
#   aside, lies below the slot's header.
#
# slot_header  The firmware puts erased bytes over the header's erase unit, that
#   unit whole and nothing past it, so a board that has just received the firmware
#   has no program.
#
# identity_place  The identity line of the format stands at its place in flash,
#   whole and within the line's bound.
#
# console_input, console_waits  The firmware links no function that reads what
#   the console received, and not the writer that waits for a reader.
#
#   ruby firmware_check.rb OBJDUMP NM FIRMWARE MAP LIBRARY CHIP [SLOT] [--writes-flash]
#
# OBJDUMP and NM are llvm-objdump and llvm-nm, MAP the linker's map of the
# firmware and LIBRARY the qualified run-time library as the link named it.
# CHIP is the chip's name in the slot's header.  Findings go to standard error, one
# per line, with exit 1.
module FirmwareCheck
  # The linker's range-extension thunk names its target.
  THUNK = /\A__Thumbv[67]\w*?LongThunk_(.+)\z/i
  FLASH_ROUTINE = /(\A|_)flash_|\Arom_(func|funcs|data|table)_lookup\z/
  FLASH_OPERATION = /\Asmlm_rp2_flash_(read|write|erase|perform)\z/
  FLASH_SPAN = "flash_span"
  WRITES_FLASH = "--writes-flash"
  RUNNING_CODE = ".text"
  HELPER = /\A(__wrap_)?__aeabi_/
  MEMORY = /\A(__aeabi_)?mem/
  START_DECISION = /\Asmlm_(ready_start|slot_read_header)\z/
  CONSOLE_INPUT = /\Asmlm_rp2_(console_(read|discard)|run_(begin|out|trace|end))\z|\Atud_cdc_n_(read|peek|available|read_flush)\z/
  CONSOLE_WAITS = "smlm_rp2_console_write"
  FLASH = (0x1000_0000...0x2000_0000)
  VECTORS = ".vectors"
  BOOT = [".boot", VECTORS].freeze
  PHASE_THREE = "phase_three"
  FORCED_RESET = "smlm_rp2_force_reset"
  FAULT_RECORD = "smlm_hard_fault"

  # A function of the disassembly: the functions it calls by name, the section that
  # holds it, and the words of data among its code.
  Function = Struct.new(:name, :callees, :section, :words)

  def self.symbols(nm, elf)
    out = run(nm, "--defined-only", elf)
    out.lines.filter_map do |line|
      address, type, name = line.split
      [name, Integer(address, 16), type] if name
    end
  end

  def self.all_names(nm, elf)
    run(nm, elf).lines.filter_map { |line| line.split.last }
  end

  # Each function of the disassembly, keyed by name.  A call through a
  # register names no function; the stack bound refuses those it does not know.
  def self.functions(objdump, elf)
    functions = {}
    current = nil
    section = nil
    run(objdump, "-d", "--no-show-raw-insn", elf).each_line do |line|
      if (m = line.match(/\ADisassembly of section (\S+):/))
        section = m[1]
      elsif (m = line.match(/\A\h+ <(.+)>:\s*\z/))
        current = functions[m[1]] = Function.new(m[1], [], section, [])
      elsif current && (m = line.match(/\A\s*\h+:\s+(?:bl|b|b\.w|jal|j|jalr|jr|beqz|bnez)\s.*<([^>+]+)>/))
        current.callees << m[1] unless m[1] == current.name
      elsif current && (m = line.match(/\A\s*\h+:.*\s\.word\s+0x(\h+)/))
        current.words << m[1].hex
      end
    end
    functions
  end

  # The calls out of .boot that are neither to .boot nor to the entry of
  # phase 3.
  def self.boot_calls(functions)
    functions.values.select { |f| BOOT.include?(f.section) }.flat_map do |function|
      function.callees.uniq.filter_map do |callee|
        target = callee[THUNK, 1] || callee
        next if target == PHASE_THREE || BOOT.include?(functions[target]&.section)

        "boot_calls: #{function.name} calls #{target}, which is not in #{BOOT.first}"
      end
    end
  end

  # The flash routines that the firmware links and may not.
  def self.flash_routines(names, writes)
    names = names.grep(FLASH_ROUTINE).map { _1[THUNK, 1] || _1 }.uniq
    names = names.grep_v(FLASH_OPERATION) - [FLASH_SPAN] if writes
    names.map { "no_flash_routine: the firmware links #{_1}" }
  end

  # What the span of an operation on the flash would read there.
  def self.flash_span(functions)
    return ["flash_span: the firmware has no #{FLASH_SPAN}"] unless functions.key?(FLASH_SPAN)

    reached = [FLASH_SPAN]
    reached.each do |name|
      callees = functions.fetch(name).callees.map { |callee| callee[THUNK, 1] || callee }
      reached.concat(callees.select { functions.key?(_1) } - reached)
    end
    reached.map { functions.fetch(_1) }.flat_map do |function|
      found = []
      found << "flash_span: #{function.name} lies in #{function.section}" unless function.section == RUNNING_CODE
      found + function.words.select { FLASH.cover?(_1) }
                      .map { format("flash_span: %s holds the address 0x%08x", function.name, _1) }
    end
  end

  # The first instruction of the forced reset that names the stack.
  def self.reset_stack(objdump, elf)
    code = run(objdump, "-d", "--no-show-raw-insn", "--disassemble-symbols=#{FORCED_RESET}", elf).lines.grep(/\A\s*\h+:\s/)
    return ["reset_stackless: the firmware has no #{FORCED_RESET}"] if code.empty?

    code.grep(/\bsp\b|push/).first(1).map { "reset_stackless: #{FORCED_RESET} uses the stack: #{_1.split.join(' ')}" }
  end

  # The vectors that run before the copy, reset and HardFault, when the
  # code they name is not in .boot.
  def self.boot_vectors(functions, entries, slot)
    entries.filter_map do |vector, name|
      next if BOOT.include?(functions[name]&.section) || (vector == "HardFault" && name == FAULT_RECORD && !slot)

      "boot_calls: the #{vector} vector names #{name}, which is not in #{BOOT.first}"
    end
  end

  # The names of the functions that the core may enter before the copy.  A RISC-V core
  # has the reset alone, whose own code says where a trap goes.
  def self.entries(objdump, elf, by_address)
    header = run(objdump, "-f", elf)
    if header.match?(/^architecture: riscv32$/)
      return { "reset" => by_address.fetch(Integer(header[/^start address: (0x\h+)$/, 1], 16)) }
    end

    reset, _, fault = vectors(objdump, elf, by_address)
    { "reset" => reset, "HardFault" => fault }
  end

  # The names of an Arm core's vector table's entries after the initial stack
  # pointer, in the table's order.
  def self.vectors(objdump, elf, by_address)
    words = run(objdump, "-s", "-j", VECTORS, elf).lines.flat_map do |line|
      m = line.match(/\A\s*\h+ ((?:\h{1,8} ?){1,4})/)
      m ? m[1].split.map { |word| [word].pack("H*").unpack1("V") } : []
    end
    words.drop(1).map { |address| by_address.fetch(address & ~1) }
  end

  # The helpers the map places from another input than the library.  A
  # line of the map states an address, a load address, a size, an alignment
  # and either an input section, "FILE:(SECTION)", or a symbol of the one
  # above it.
  def self.helper_origins(nm, elf, map, library)
    own = run(nm, "--defined-only", "--extern-only", library).lines.filter_map { |line| line.split[2] }.to_h { [_1, true] }
    held = all_names(nm, elf).uniq.select { own[_1.delete_prefix("__wrap_")] || _1.match?(HELPER) }.grep_v(MEMORY)
    origins = {}
    input = nil
    File.foreach(map, chomp: true) do |line|
      text = line[/\A *\h+ +\h+ +\h+ +\d+ +(\S.*)\z/, 1] or next
      if text.end_with?(")") then input = text[/\A(.+):\(.+\)\z/, 1]
      elsif held.include?(text) then origins[text] = input
      end
    end
    held.reject { from?(library, origins[_1]) }
        .map { "helper_origin: #{_1} comes from #{origins[_1] || 'no input of the map'}" }
  end

  # The C library's memory functions in the map of a firmware that has the engine.
  def self.memory_origins(map, chip)
    return [] unless chip == "rp2350"

    inputs = File.foreach(map).filter_map { _1[/([^\s\/]+\([^()]+\)):\(/, 1] }.uniq
    return [] unless inputs.any?(/\Alibsmlm_rp2_engine\.a\(/)

    inputs.grep(/\Alibc\.a\(mem(cpy|move|set)\./).map { "memory_origin: the firmware links #{_1}, which moves a byte at a time" }
  end

  # Whether an input of the map is a member of the library, which a link names by its
  # path or, where the build makes it, by the end of it from the build's directory on.
  def self.from?(library, input)
    path = input.to_s[/\A(.+)\([^()]+\)\z/, 1] or return false
    path == library || (!path.start_with?("/") && library.end_with?("/#{path}"))
  end

  # The constants of the generated header at path, by name without their prefix.
  def self.slot_constants(path)
    File.read(path).scan(/^#define\s+SMLM_SLOT_(\w+)\s+(0x\h+|"[^"]*")$/).to_h do |name, value|
      [name, value.start_with?('"') ? value[1..-2] : Integer(value, 16)]
    end
  end

  # The ranges of flash that the ELF's loadable segments fill.
  def self.flash_ranges(objdump, elf)
    run(objdump, "-p", elf).lines.each_cons(2).filter_map do |first, second|
      address = Integer(first[/\A\s*LOAD\b.*\bpaddr (0x\h+)/, 1] || next, 16)
      size = Integer(second[/\bfilesz (0x\h+)/, 1], 16)
      address...(address + size) if size.positive? && FLASH.cover?(address)
    end
  end

  def self.one_memory(objdump, elf)
    start, = section(objdump, elf, VECTORS)
    stray = FLASH.cover?(start) ? [] : flash_ranges(objdump, elf)
    stray.map { format("one_memory: an image in SRAM puts bytes at 0x%x", _1.begin) }
  end

  # The bytes of a section, and the address of the first.
  def self.section(objdump, elf, name)
    rows = run(objdump, "-s", "-j", name, elf).lines.filter_map { _1.match(/\A\s*(\h+) ((?:\h{1,8} ?){1,4})/) }
    [rows.first && Integer(rows.first[1], 16), rows.map { [_1[2].delete(" ")].pack("H*") }.join]
  end

  def self.ready_made(objdump, elf, names, slot, chip)
    findings = []
    header = slot.fetch("#{chip}_HEADER_ADDRESS")
    unit = header...(header + slot.fetch("#{chip}_ERASE_BYTES"))
    over, own = flash_ranges(objdump, elf).partition { _1 == unit }
    ends = own.map(&:end).max or abort "firmware_check.rb: #{elf} puts nothing into flash"
    findings << format("reaches_slot: the firmware ends at 0x%x, past the slot at 0x%x", ends, header) if ends > header
    unless over.one? && section(objdump, elf, ".slot_header") == [header, slot.fetch("ERASED_BYTE").chr * unit.size]
      findings << "slot_header: the firmware does not erase the slot's header"
    end
    at, bytes = section(objdump, elf, ".identity")
    line = bytes[/\A[ -~]+\n/] || ""
    unless at == slot.fetch("#{chip}_IDENTITY_ADDRESS") && line.start_with?("#{slot.fetch('IDENTITY_START')} ") &&
           line.size < slot.fetch("LINE_BYTES")
      findings << "identity_place: no identity line of the format at its place"
    end
    findings.concat(names.grep(CONSOLE_INPUT).map { "console_input: the firmware links #{_1}" })
    findings << "console_waits: the firmware links #{CONSOLE_WAITS}" if names.include?(CONSOLE_WAITS)
    findings
  end

  def self.slot_findings(objdump, elf, names, chip, slot)
    return ready_made(objdump, elf, names, slot_constants(slot), chip.upcase) if slot

    names.grep(START_DECISION).map { "app_slot: the firmware links #{_1}" }
  end

  def self.check(objdump, nm, elf, map, library, chip, slot = nil, writes: false)
    functions = functions(objdump, elf)
    findings = flash_routines(all_names(nm, elf), writes)
    findings += flash_span(functions) if writes
    by_address = symbols(nm, elf).select { |name, _, type| type.match?(/[TtWw]/) && functions.key?(name) }
                                 .to_h { |name, address, _| [address, name] }
    findings + boot_calls(functions) + boot_vectors(functions, entries(objdump, elf, by_address), slot) +
      reset_stack(objdump, elf) + one_memory(objdump, elf) + helper_origins(nm, elf, map, library) + memory_origins(map, chip) +
      slot_findings(objdump, elf, all_names(nm, elf).uniq, chip, slot)
  end

  def self.run(*argv)
    out = IO.popen(argv, &:read)
    abort "firmware_check.rb: #{argv.first} failed" unless $?.success?
    out
  end

  def self.main(argv)
    # The build passes an empty word for a firmware without a slot.
    argv = argv.reject(&:empty?)
    writes = !argv.delete(WRITES_FLASH).nil?
    abort "usage: ruby firmware_check.rb OBJDUMP NM FIRMWARE MAP LIBRARY CHIP [SLOT] [#{WRITES_FLASH}]" unless [6, 7].include?(argv.size)
    findings = check(*argv, writes: writes)
    findings.each { |finding| warn "#{argv[2]}: #{finding}" }
    exit(findings.empty? ? 0 : 1)
  end
end

FirmwareCheck.main(ARGV) if $PROGRAM_NAME == __FILE__
