# frozen_string_literal: true

# SPDX-License-Identifier: BSD-2-Clause

module StackBound
  # What the instructions of an M-profile core say, one function at a time, and which
  # addresses the linker's relocations put into an image for it.
  module Thumb
    # The largest frame a core stacks on exception entry: 8 basic words and the
    # 4-byte alignment pad on Armv6-M; on Armv8-M without a change of security
    # state also 18 floating-point words and 16 more when FPCCR.TS is set.  An
    # Armv7-M core's has no more than the 18, and is given the larger.
    ARMV6M_FRAME_BYTES = 8 * 4 + 4
    ARMV8M_FRAME_BYTES = (8 + 18 + 16) * 4 + 4
    ARMV6M_CORES = %w[cortex-m0 cortex-m0plus].freeze

    def self.armv6m?(mcpu) = ARMV6M_CORES.include?(mcpu)
    def self.exception_frame_bytes(mcpu) = armv6m?(mcpu) ? ARMV6M_FRAME_BYTES : ARMV8M_FRAME_BYTES

    CONDITION = /(?:eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)?/
    CALL = /\Abl#{CONDITION}\z/
    BRANCH = /\A(?:b#{CONDITION}(?:\.[nw])?|cbn?z)\z/
    REGISTER_CALL = /\Ablx#{CONDITION}\z/
    REGISTER_JUMP = /\Abx#{CONDITION}\z/
    TARGET = /0x(\h+)/
    # The linker's thunk for a branch out of range.  Armv6-M's pushes two
    # registers, writes its last word, a function's address, over one, and pops
    # it into the program counter.  Armv7-M's and Armv8-M's puts the address
    # into a register by movw and movt and jumps there, or is one branch where
    # that reaches.
    THUNK = /\A__(?:Thumb|ARM)\w*Thunk_/
    WORD_THUNK = /\A__Thumbv6MABSLongThunk_/

    # The relocation kinds that put a symbol's address into the image.
    ADDRESS_KINDS = Set[
      2,  # R_ARM_ABS32: a data word
      3,  # R_ARM_REL32: a word relative to its place, which code adds back
      38, # R_ARM_TARGET1: a data word, as a static link resolves it
      47, # R_ARM_THM_MOVW_ABS_NC: the low half, by movw
      48  # R_ARM_THM_MOVT_ABS: the high half, by movt
    ].freeze
    # The relocation kinds of calls and branches: the disassembly reads them
    # as edges, and none hands an address on.
    BRANCH_KINDS = Set[
      10, # R_ARM_THM_CALL: bl
      30, # R_ARM_THM_JUMP24: b.w
      51  # R_ARM_THM_JUMP19: a conditional b.w
    ].freeze

    # The relocation kind of a word that holds an address.
    ADDRESS_WORD = 2 # R_ARM_ABS32

    # The relocation kind of a movw that takes the low half of an address.
    ADDRESS_MOVW = 47 # R_ARM_THM_MOVW_ABS_NC

    def self.addresses(elf)
      elf.relocations.select { |r| ADDRESS_KINDS.include?(r.kind) }.map do |r|
        value = case r.kind
                when ADDRESS_WORD then elf.resolved_word(r)
                when ADDRESS_MOVW then movw_address(elf, r) unless elf.section_symbol?(r.symbol)
                else r.symbol.value unless elf.section_symbol?(r.symbol)
                end
        # The compiler names a label by its section's symbol and an offset, which
        # the linked word has added up.
        Address.new(place: r.place, symbol: r.symbol, value:, label: r.kind == ADDRESS_WORD && elf.section_symbol?(r.symbol))
      end
    end

    # Refuses an image with a relocation that is neither an address nor a branch.
    def self.check_kinds(elf)
      other = elf.relocations.find { |r| !ADDRESS_KINDS.include?(r.kind) && !BRANCH_KINDS.include?(r.kind) }
      raise StackBound.unclassified(other) if other
    end

    # The address whose low half a movw takes.  Its distance from a symbol that is no
    # section is a signed number of 16 bits, so the linked half tells it.
    def self.movw_address(elf, relocation)
      word = elf.resolved_word(relocation)
      half = (word & 0xf) << 12 | (word >> 10 & 1) << 11 | (word >> 28 & 7) << 8 | (word >> 16 & 0xff)
      symbol = relocation.symbol.value
      symbol + ((half - symbol + 0x8000) & 0xffff) - 0x8000
    end

    # The control flow of one function, with shares, the functions of the run-time
    # library that it branches into, and, for a function whose frame is read from
    # its code, that frame.  A table branch over the table behind it (tbb, tbh from
    # pc) is a switch, whose targets the compiler placed in the function, and so is
    # a jump to an entry of a table of branches; on Armv6-M, which has neither, the
    # switch adds twice an entry of the table to pc.
    Reading = Data.define(:calls, :jumps, :shares, :register, :derived_frame, :findings) do
      def flow = Flow.new(calls:, jumps:, register:, findings:)
    end
    BL_BYTES = 4

    # Armv6-M has no branch longer than 2 KB but bl, so a bl to a place inside
    # its own function, not its start, is a jump there.  Its compiled code moves
    # sp by constants alone, so any other write of sp is refused.
    #
    # A Thumb-2 link turns the call of a weak function that it lacks into a bl to
    # the next instruction, so nothing is entered.
    #
    # A function of ours enters another only at its start.  The run-time
    # library's assembly shares code by branching into the middle of other
    # functions, by bl too; for such a function, a branch to another counts as sharing
    # its code, and the functions that share code are one region (see
    # regions), whatever part of it runs.
    def self.reading(function, instructions, locate, derive:, armv6m:)
      calls = []
      jumps = []
      shares = []
      register = []
      frame = 0
      findings = []
      instructions.each_with_index do |insn, at|
        case insn.mnemonic
        when "<unknown>"
          findings << Finding.new(rule: :undecoded_code, detail: "#{function.name} at 0x#{insn.address.to_s(16)}")
        when CALL, BRANCH
          to = target(insn)
          own = to >= function.start && to < function.finish
          next if own && (insn.mnemonic.match?(BRANCH) || (armv6m && to != function.start))
          next if own && to == insn.address + BL_BYTES

          callee = locate.call(to)
          if callee.nil? || (callee.start != to && !derive)
            findings << Finding.new(rule: :branch_into_function, detail: "#{function.name} at 0x#{insn.address.to_s(16)} enters 0x#{to.to_s(16)}")
          elsif derive && (insn.mnemonic.match?(BRANCH) || callee.start != to)
            shares << callee.start
          elsif insn.mnemonic.match?(CALL)
            calls << callee.start
          else
            jumps << callee.start
          end
        when REGISTER_CALL
          register << :call
        when REGISTER_JUMP
          register << :jump unless insn.operands == "lr" || (derive && within?(instructions, at))
        when /\Amov/
          register << :goto if insn.operands.match?(/\Apc,(?! lr\z)/) && !branch_table?(instructions, at)
        when /\A(?:ldr|add)/
          register << :jump if insn.operands.start_with?("pc,") && !insn.operands.match?(/\Apc, \[sp\], #(?:0x)?[48]\z/) &&
                               !(armv6m && switch?(instructions, at))
        when /\Atb[bh]/
          register << :jump unless insn.operands.start_with?("[pc,")
        end
        frame += stack_decrement(function, insn, findings) if derive
        findings << stack_write(function, insn) if armv6m && !derive && insn.mnemonic.match?(/\A(?:mov|add|msr)/) && writes_sp?(insn)
      end
      Reading.new(calls: calls.uniq, jumps: jumps.uniq, shares: shares.uniq, register: register.uniq, derived_frame: frame, findings:)
    end

    # Whether the addition to pc at an index is a switch's: the register added
    # was last given twice itself, an entry of the table.
    def self.switch?(instructions, index)
      register = instructions[index].operands[/\Apc, (r\d+)\z/, 1]
      from = instructions.first(index).reverse.find { |insn| insn.operands.start_with?("#{register},") }
      !register.nil? && from&.mnemonic == "lsls" && from.operands.match?(/\A#{register}, #{register}, #0x1\z/)
    end

    # Whether the move to pc at an index is a switch's over a table of branches:
    # the register holds the table's address, which adr gives, plus four times the
    # register switched on.  Each entry is read as the branch that it is.
    def self.branch_table?(instructions, index)
      register = instructions[index].operands[/\Apc, (r\d+)\z/, 1]
      entry, before = last_given(instructions.first(index), register)
      base = entry.operands[/\A#{register}, (r\d+), r\d+, lsl #(?:0x)?2\z/, 1] if entry&.mnemonic == "add.w"
      table, = last_given(before, base) if base
      return false unless table&.mnemonic&.match?(/\Aadr(?:\.w)?\z/)

      at = (table.address + 4 & ~3) + Integer(table.operands[/#(-?\w+)\z/, 1])
      instructions.any? { |insn| insn.address == at && insn.mnemonic == "b.w" }
    end

    # The last of the instructions that names the register, and those before it, if
    # the register is its first operand; nil where it is another, or where a call or
    # an instruction with a list of registers, which may write it, comes after.
    def self.last_given(instructions, register)
      at = instructions.rindex do |insn|
        insn.operands.match?(/\b#{register}\b|\{/) || insn.mnemonic.match?(CALL) || insn.mnemonic.match?(REGISTER_CALL)
      end
      [instructions[at], instructions.first(at)] if at && instructions[at].operands.start_with?("#{register},")
    end

    # Whether the jump at an index of a run-time library function returns or
    # stays in it: its register was popped, as a core without a pop of lr
    # returns; or it came, through moves and added or subtracted constants, from
    # the address of a place there (adr), as the unrolled division is entered.
    def self.within?(instructions, index)
      register = instructions[index].operands
      instructions.first(index).reverse_each do |insn|
        return true if insn.mnemonic == "pop" && insn.operands.match?(/\b#{register}\b/)

        return false if insn.mnemonic.match?(CALL) || insn.mnemonic.match?(REGISTER_CALL) || insn.mnemonic.start_with?("ldm")

        to, from, = insn.operands.split(", ")
        next if to != register || insn.mnemonic.match?(/\A(?:cmp|cmn|tst|str)/)
        return true if insn.mnemonic == "adr"

        case insn.mnemonic
        when "mov", "movs" then register = from
        when "adds", "subs" then return false unless insn.operands.match?(/\A(\w+), (?:\1, )?#0x\h+\z/)
        else return false
        end
      end
      false
    end

    def self.target(insn)
      match = insn.operands.match(TARGET) || raise(Error, "#{insn.mnemonic} at 0x#{insn.address.to_s(16)} has no target")
      match[1].to_i(16)
    end

    # What one instruction of a run-time library function takes from the
    # stack: a push, a fixed subtraction or a pre-decrementing store.  A
    # release (pop, fixed addition, post-incrementing load) takes nothing;
    # any other write of sp is refused.
    def self.stack_decrement(function, insn, findings)
      ops = insn.operands
      taken = case insn.mnemonic
              when /\Apush(?:\.w)?\z/ then 4 * registers(ops)
              when /\Astmdb(?:\.w)?\z/ then 4 * registers(ops) if ops.start_with?("sp!")
              when /\Avpush\z/ then registers(ops) * (ops.include?("{d") ? 8 : 4)
              when /\Asub(?:w|\.w)?\z/ then ops[/\Asp, (?:sp, )?#0x(\h+)\z/, 1]&.to_i(16)
              when /\Astr/ then ops[/, \[sp, #-(0x\h+|\d+)\]!\z/, 1]&.then { Integer(_1) }
              end
      return taken if taken

      findings << stack_write(function, insn) if writes_sp?(insn) || insn.mnemonic.match?(/\Av?push/)
      0
    end

    def self.stack_write(function, insn)
      Finding.new(rule: :unknown_stack_write,
                  detail: "#{function.name} at 0x#{insn.address.to_s(16)}: #{insn.mnemonic} #{insn.operands}")
    end

    def self.writes_sp?(insn)
      ops = insn.operands
      return false if insn.mnemonic.match?(/\A(?:pop|vpop)(?:\.w)?\z/)
      return false if insn.mnemonic.match?(/\Aadd(?:w|\.w)?\z/) && ops.match?(/\Asp, (?:sp, )?#0x\h+\z/)
      return false if insn.mnemonic.start_with?("ldm") && ops.start_with?("sp!")
      return false if insn.mnemonic.start_with?("ldr") && ops.match?(/\A(?!sp,)\w+, \[sp\], #(?:0x)?\h+\z/)

      ops.match?(/\Asp[,!]|\[sp, #-?(?:0x)?\h+\]!|\bsp\}/) ||
        (insn.mnemonic.start_with?("msr") && ops.match?(/\A(?:msp|psp)\b/))
    end

    def self.registers(list)
      body = list[/\{([^}]*)\}/, 1] || raise(Error, "register list expected in #{list}")
      body.split(",").sum do |item|
        first, last = item.strip.split("-")
        last.nil? ? 1 : last[/\d+/].to_i - first[/\d+/].to_i + 1
      end
    end

    # The flows with each thunk's jump to its function: a jump, since it has let
    # go of its frame.
    def self.thunked(elf, flows, functions, by_function)
      starts = functions.to_set(&:start)
      flows.merge(functions.select { |f| f.name.match?(THUNK) }.to_h do |thunk|
        flow = flows.fetch(thunk.start)
        code = by_function.fetch(thunk.start, [])
        next [thunk.start, flow] if code.size == 1 && code.first.mnemonic == "b.w"

        to = (thunk.name.match?(WORD_THUNK) ? elf.word_at(thunk.finish - 4) : built_target(thunk, code)) & ~1
        raise Error, "#{thunk.name} goes to 0x#{to.to_s(16)}, which is no function's start" unless starts.include?(to)

        [thunk.start, flow.with(jumps: flow.jumps + [to], register: [])]
      end)
    end

    # The address that a thunk's movw and movt put into the register it jumps to.
    def self.built_target(thunk, code)
      names = code.map(&:mnemonic)
      halves = code.first(2).map { |insn| insn.operands.match(/\A(\w+), #0x(\h{1,4})\z/)&.captures }
      registers = [*halves.map { |half| half&.first }, code.last&.operands]
      raise Error, "#{thunk.name} is no jump that the stack bound reads" unless names == %w[movw movt bx] && registers.uniq.size == 1

      low, high = halves.map { |_, half| half.to_i(16) }
      (high << 16) | low
    end

    # The run-time library's functions that share code, by branches between
    # them, joined into regions: each member takes the region's frame (every
    # stack decrement of its code, each pushed once, so a bound of any path
    # through it) and the region's calls.  A branch from the library to the
    # start of a function of ours is a jump.  Writes each frame into frames.
    def self.regions(flows, derived, frames)
      region = derived.to_h { |start| [start, start] }
      find = ->(start) { region[start] == start ? start : (region[start] = find.call(region[start])) }
      flows.each do |start, flow|
        flow.shares.select { |to| derived.include?(to) }.each { |to| region[find.call(to)] = find.call(start) }
      end
      members = derived.group_by { |start| find.call(start) }
      flows.to_h do |start, flow|
        next [start, flow] unless derived.include?(start)

        group = members.fetch(find.call(start)).map { |m| flows.fetch(m) }
        frames[start] = group.sum(&:derived_frame)
        jumps = group.flat_map { |g| g.jumps + g.shares.reject { |to| derived.include?(to) } }.uniq
        [start, flow.with(calls: group.flat_map(&:calls).uniq, jumps:, shares: [],
                          register: group.flat_map(&:register).uniq)]
      end
    end

    # The functions of the archives of the options, by name.
    def self.archive_functions(options)
      options[:archives].flat_map do |archive|
        StackBound.run(options.fetch(:nm), "--defined-only", "--format=just-symbols", archive).split
      end.to_set
    end
  end

  # The reader of an M-profile firmware's code.  Its frames are from .stack_sizes, but
  # for those of the run-time library and of the linker's thunks, which are read from
  # their code.
  #
  # Where a branch does not reach, the linker sends it through a jump of its own
  # (a thunk), whose target is read from its code: one more function of the
  # graph, so the call behind it is counted like any other.
  #
  # The compiler writes a computed goto as a move to the program counter, and a
  # jump that leaves the function as bx, so the two are told apart.  Inline assembly
  # that moves another address to the program counter is not seen as leaving.
  class ThumbCode
    attr_reader :functions, :frames, :flows, :findings, :addresses

    def initialize(options, elf_path, elf)
      @elf = elf
      mcpu = options.fetch(:mcpu)
      @exception_frame = Thumb.exception_frame_bytes(mcpu)
      @functions = elf.functions
      library = Thumb.archive_functions(options)
      text = StackBound.run(options[:objdump], "-d", "--no-show-raw-insn", "--mcpu=#{mcpu}", elf_path)
      by_function = StackBound.instructions_by_function(StackBound.instructions(text), functions)
      @frames = elf.frames
      derived, ours = functions.reject { |f| frames.key?(f.start) }.partition { |f| library.include?(f.name) || f.name.match?(Thumb::THUNK) }
      @findings = ours.map { |f| Finding.new(rule: :missing_stack_record, detail: "#{f.name} has no frame size in .stack_sizes") }
      ours.each { |f| frames[f.start] = 0 }
      @flows = read(by_function, derived.to_set(&:start), Thumb.armv6m?(mcpu))
      Thumb.check_kinds(elf)
      @addresses = Thumb.addresses(elf)
    end

    # The place in the vector table of the first interrupt line's handler.
    FIRST_LINE = 16

    # How the core enters the firmware, from the words of the vector table: the stack
    # pointer, the reset handler and the other handlers.
    def entries(vectors)
      words = @elf.words(@elf.fetch_symbol(vectors))
      raise Error, "vector table #{vectors} has fewer than two entries" if words.size < 2
      raise Error, "vector table #{vectors} has no reset handler" if words[1].zero?

      starts = functions.to_set(&:start)
      handlers = words.drop(1).map do |word|
        next if word.zero?
        next word & ~1 if starts.include?(word & ~1)

        raise Error, "vector table entry 0x#{word.to_s(16)} is not a function's start"
      end
      reset, *exceptions = handlers.first(FIRST_LINE - 1)
      Entries.new(stack_top: words.first, reset:, exceptions:, lines: handlers.drop(FIRST_LINE - 1),
                  exception_frame: @exception_frame)
    end

    # Only the vector table holds the addresses of handlers.
    def handler_tables = []

    # The vector table gives the stack pointer, and the interrupt controller lets a
    # handler be interrupted by its priority, whatever the handler does.
    def entry_findings(_entries, _program, _tops) = []

    private

    def read(by_function, derived, armv6m)
      locate = StackBound.locator(functions)
      readings = functions.to_h do |f|
        [f.start, Thumb.reading(f, by_function.fetch(f.start, []), locate, derive: derived.include?(f.start), armv6m:)]
      end
      Thumb.regions(Thumb.thunked(@elf, readings, functions, by_function), derived, frames).transform_values(&:flow)
    end
  end
end
