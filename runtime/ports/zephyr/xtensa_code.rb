# frozen_string_literal: true

# SPDX-License-Identifier: BSD-2-Clause

require "tempfile"
require_relative "../arm-m/stack_bound"

module ThreadStack
  # The code of a linked firmware for an Xtensa core with register windows, and that
  # of the chip's ROM behind it, for the bound of a thread's stack.
  #
  # A function is read from its first instruction along every way through it, so
  # what lies between functions, the words that they load among it, is never taken
  # for code.  A jump is followed as the function's own code, wherever it leads: the
  # frame stays.  That frame is what the function's one entry instruction takes, and
  # any other write of the stack pointer is refused.
  #
  # A call names its function, or loads the function's address from a word near the
  # code and calls through the register.  So the reader follows which such words a
  # register can hold, and a call through a register that holds one is a call of that
  # function.  A word that is used for anything else, that is left in a register
  # which a callee or the caller sees, or that is lost where two ways meet, is an
  # address that the code hands on.
  #
  #   undecoded_code      an instruction that the disassembler could not decode, and
  #                       one that enters or leaves a function without a window or
  #                       turns the window itself;
  #   no_single_entry     a function without an entry instruction, or with two;
  #   unknown_stack_write a write of the stack pointer behind the entry.
  class XtensaCode
    S = StackBound

    # An address in a word, be it data or loaded by a function.  The other kinds in
    # what is loaded are of instructions, which the code itself shows, or of nothing.
    ADDRESS_WORD = 1 # R_XTENSA_32
    OTHER_KINDS = Set[
      0,  # R_XTENSA_NONE
      11, # R_XTENSA_ASM_EXPAND
      12, # R_XTENSA_ASM_SIMPLIFY
      20  # R_XTENSA_SLOT0_OP
    ].freeze

    # Zephyr's switch to another thread, which saves the thread's registers as an
    # interrupt does, below its own frame, and goes on on the other thread's stack.
    SWITCH = "xtensa_switch"
    # The bytes of such a save, from the port's glue.
    CONTEXT = "smlm_zephyr_stack_context"

    # size is the bytes that the instruction takes.
    Instruction = Data.define(:address, :size, :mnemonic, :operands) do
      def following = address + size
      def registers = operands.join(" ").scan(/\ba(\d+)\b/).map { _1.first.to_i }
      def register(at) = operands.fetch(at, "")[/\Aa(\d+)\z/, 1]&.to_i
      # A negative constant comes as it is or as the word that it makes.
      def constant
        value = Integer(operands.last, exception: false) || raise(S::Error, "#{self} has no constant")
        value >= 1 << 31 ? value - (1 << 32) : value
      end

      def target = operands.last.to_s[/\A(?:0x)?(\h+)(?: |\z)/, 1]&.to_i(16) || raise(S::Error, "#{self} has no target")
      def to_s = "#{mnemonic} #{operands.join(", ")} at 0x#{address.to_s(16)}"
    end

    # The instructions of a disassembly by address.
    def self.instructions(text)
      lines = text.each_line.first(S::MAX_DISASSEMBLY_LINES + 1)
      raise S::Error, "disassembly exceeds #{S::MAX_DISASSEMBLY_LINES} lines" if lines.size > S::MAX_DISASSEMBLY_LINES

      lines.filter_map do |line|
        next unless line.chomp =~ /\A\s*(\h+):\t(\h+)\s+([a-z][\w.]*)(?:\s+(.*))?\z/

        address, raw, mnemonic, operands = Regexp.last_match.captures
        Instruction.new(address: address.to_i(16), size: raw.size / 2, mnemonic:, operands: operands.to_s.strip.split(/,\s*/))
      end.to_h { [_1.address, _1] }
    end

    # The bytes that lie from an address on, and the instructions among them.  known is
    # those that a disassembly of the whole showed.  A word or a byte of padding among
    # the code throws such a reading out of step, or an ELF's note takes code for
    # data, so at any other address the disassembler is given the bytes alone, from
    # there on.
    class Bytes
      PIECE_BYTES = 1024

      def initialize(objdump, base, bytes, known = {})
        @base = base
        @bytes = bytes
        @file = Tempfile.new("smlm-code", binmode: true).tap { |file| file.write(bytes) && file.flush }
        @reading = [objdump, "-D", "-b", "binary", "-m", "xtensa", "--adjust-vma=#{base}"]
        @code = known
      end

      def cover?(address) = address.between?(@base, @base + @bytes.bytesize - 1)

      def word_at(address)
        raise S::Error, "the word at 0x#{address.to_s(16)} is cut off" unless cover?(address + 3)

        @bytes.byteslice(address - @base, 4).unpack1("V")
      end

      # The instruction at an address, or nil where the bytes are none.
      def instruction(address)
        read(address) unless @code.key?(address)
        @code[address]
      end

      private

      def read(from)
        text = S.run(*@reading, "--start-address=#{from}", "--stop-address=#{from + PIECE_BYTES}", @file.path)
        XtensaCode.instructions(text).each { |address, instruction| @code[address] ||= instruction }
      end
    end

    # One function, read along every way from its start.
    #
    # The state of a way is what each register and each word of the frame may hold: a
    # set of the instructions that loaded a word from beside the code, of constants
    # and of OTHER, which is what one holds of which nothing is noted.  The frame's
    # words matter since the compiler keeps a loaded word there while it is short of
    # registers.  What was read back from there has the word's slot in its set too.  A
    # word that the function never reads back, or that lies in the open part of the
    # frame, is for somebody else, who may have written another there.  A function that
    # takes an address in its frame opens all of the frame, since the address can be the
    # end of an object below it.  In one of the runtime's compiler the frame is open
    # from the lowest such address on: that compiler forms an object's own address
    # first and keeps its own words below the objects.  Nothing checks that it does.
    class Walk
      Constant = Data.define(:value)
      Slot = Data.define(:offset)
      OTHER = Set[:other].freeze
      # Where every jump to a label that the code does not name goes first, so that a
      # function of many such jumps and many labels is read once for each and not for
      # each pair.
      LABELS = :labels

      CALL = /\Acall(?:x)?(4|8|12)\z/
      BRANCH = /\Ab(?!reak)[a-z0-9]+(?:\.[a-z]+)?\z/
      LOOP = /\Aloop(?:nez|gtz)?\z/
      RETURN = /\Aretw(?:\.n)?\z/
      # A call and a return that turn no window, a return from a handler, and what turns
      # the window by itself.
      WINDOWLESS = /\A(?:callx?0|ret(?:\.n)?|rf(?:de|[em]e|e|i|w[ou])|rotw|[wx]sr\.window\w+)\z/
      # The instructions that write their first operand and read the others, and
      # those that write no register.  Any other counts as reading and writing each
      # register that it names.
      WRITES_FIRST = /\A(?:l8ui|l16[us]i|l32a?i|neg|abs|addi|addmi|(?:add|sub)(?:x[248])?|and|or|xor|extui|slli|srli|srai|sll|srl|sra|src|nsau?|mul\w+|quo[us]|rem[us]|minu?|maxu?|sext|saltu?|rsil|rsr\.\w+|rur\.\w+|rfr)(?:\.n)?\z/
      STORE = /\A(?:s8i|s16i|s32r?i|ssi)(?:\.n)?\z/
      WRITES_NONE = /\A(?:lsi|[ls]sx|ssai|ss[lr]|wfr|wsr\.\w+|wur\.\w+)\z/

      # calls is the addresses called, register whether a call goes through a
      # register that may hold no loaded word, loads the place of the word that each
      # instruction loads, and handed_on those whose word the code hands on.
      attr_reader :calls, :register, :findings, :loads, :handed_on

      def initialize(code, function)
        @code = code
        @function = function
        @calls = Set[]
        @register = Set[]
        @findings = Set[]
        @loads = {}
        @handed_on = Set[]
        @called_through = Set[]
        @left = Set[]
        @kept = Hash.new { |all, slot| all[slot] = Set[] }
        @read_back = Set[]
        @open_from = Float::INFINITY
        @entries = {}
        @loops = {}
        @states = {}
        @waiting = []
        way_to(function.start, {})
        read(@waiting.shift) until @waiting.empty?
        settle
        refuse(:no_single_entry, "it has #{@entries.size}") unless @entries.size == 1
      end

      # The bytes that the function takes of the stack.
      def frame = @entries.values.sum

      private

      def refuse(rule, what)
        @findings << S::Finding.new(rule:, detail: "#{@function.name}: #{what}")
      end

      # Goes on at an address, where a register may hold what it does on any way there.
      def way_to(address, state)
        before = @states[address]
        met = before.nil? ? state : (before.keys | state.keys).to_h { |key| [key, before.fetch(key, OTHER) | state.fetch(key, OTHER)] }
        return if met == before

        @states[address] = met
        @waiting << address
      end

      # Reads the instructions from an address on that follow each other, up to one
      # behind which the way parts or meets another.
      def read(address)
        return labels.each { way_to(_1, @states[LABELS]) } if address == LABELS

        state = @states[address].dup
        loop do
          at = @code.instruction(address)
          return refuse(:undecoded_code, "nothing is decoded at 0x#{address.to_s(16)}") if at.nil?

          following = ways(at, state)
          following << @loops[at.following] if @loops.key?(at.following)
          address = at.following
          return following.each { way_to(_1, state) } if following != [address] || @states.key?(address)
        end
      end

      def loaded(held) = held.grep(Integer)
      def hand_on(held) = @handed_on.merge(loaded(held || []))
      def values(held) = held.grep(Constant).map(&:value) + loaded(held).map { @code.word_at(@loads.fetch(_1)) }
      def known?(held) = held.none? { _1 == :other || _1.is_a?(Slot) }

      # What the instruction does to the state, and the addresses that it goes on at.
      def ways(at, state)
        case at.mnemonic
        when CALL
          called(at, state, at.mnemonic[CALL, 1].to_i)
          # The function ends with a call that does not come back.
          return [] if at.following == @function.finish
        when "j" then return [at.target]
        when "jx" then return jumped(at, state)
        when BRANCH then return [at.following, at.target]
        when LOOP
          @loops[at.target] = at.following
          return [at.following, at.target]
        when RETURN
          (2..5).each { @left << state[_1] if state.key?(_1) }
          return []
        when /\Aill/ then return []
        when WINDOWLESS
          refuse(:undecoded_code, "#{at} does not keep to the windows of calls")
          return []
        else writes(at, state)
        end
        [at.following]
      end

      # A callee has the registers from the window's turn on: the first two are the
      # call's own, and its arguments are in the others.  It leaves nothing there.
      def called(at, state, turn)
        through = at.register(0)
        if through.nil? then @calls << at.target
        else
          held = state.fetch(through, OTHER)
          @register << :call if held.include?(:other)
          @called_through.merge(held)
          @calls.merge(values(held))
        end
        state.keys.select { _1.is_a?(Integer) && _1 >= turn }.each do |register|
          left = state.delete(register)
          hand_on(left) if register >= turn + 2
        end
      end

      # A jump through a register goes to a word that was loaded, or to a label of the
      # function, as a switch does and a computed goto.
      def jumped(at, state)
        held = state.fetch(at.register(0), OTHER)
        return values(held) if known?(held)

        refuse(:unknown_goto_targets, "the image holds the address of no label of it, for #{at}") if labels.empty?
        [LABELS, *values(held)]
      end

      def labels = @labels ||= @code.labels(@function)

      def writes(at, state)
        to = at.register(0)
        case at.mnemonic
        when "entry" then return entered(at)
        when "l32r"
          @loads[at.address] = at.target
          held = Set[at.address]
        when /\Amovi(?:\.n)?\z/ then held = Set[Constant.new(value: at.constant)]
        when /\Amov(?:\.n)?\z/ then held = at.register(1) == 1 ? address_in_frame(0) : state[at.register(1)]
        when STORE then return stored(at, state)
        when WRITES_NONE then return at.registers.each { hand_on(state[_1]) }
        when WRITES_FIRST then held = computed(at, state)
        else
          at.registers.each { hand_on(state.delete(_1)) }
          return stack_write(at) if at.registers.include?(1)
        end
        return stack_write(at) if to == 1

        held ? state[to] = held : state.delete(to)
      end

      # What a load from the frame reads back; of any other result nothing is noted.
      def computed(at, state)
        from = at.registers.drop(1)
        if at.mnemonic.match?(/\Al(?:8|16|32)/) && from == [1]
          slot = Slot.new(offset: at.constant & ~3)
          @read_back << slot
          return at.mnemonic.start_with?("l32") ? state.fetch(slot, OTHER) | Set[slot] : nil
        end
        from.each { hand_on(state[_1]) }
        return unless from.include?(1) && at.register(0) != 1

        other = from.find { _1 != 1 }
        offsets = case at.mnemonic
                  when /\Aadd(?:i|mi)(?:\.n)?\z/ then Set[Constant.new(value: at.constant)]
                  when /\Aadd(?:\.n)?\z/ then state.fetch(other, OTHER)
                  else OTHER
                  end
        address_in_frame(known?(offsets) ? values(offsets).min : 0)
      end

      def address_in_frame(offset)
        @open_from = @code.recorded.include?(@function.start) ? [@open_from, offset].min : 0
        nil
      end

      def stored(at, state)
        value = at.register(0)
        if at.register(1) == 1
          slot = Slot.new(offset: at.constant & ~3)
          held = at.mnemonic.start_with?("s32") ? state[value] : nil
          @kept[slot].merge(held || [])
          held ? state[slot] = held : state.delete(slot)
          return address_in_frame(0) if value == 1
        else
          at.registers.each { hand_on(state[_1]) }
          address_in_frame(0) if value == 1
        end
      end

      # What only the whole of the function shows.  A returning function gives its
      # caller what its first registers hold; a word there through which it called is
      # taken to be left over from that.
      def settle
        @left.each { |held| hand_on(held - @called_through) }
        @kept.each { |slot, held| hand_on(held) unless @read_back.include?(slot) && slot.offset < @open_from }
        @register << :call if @called_through.grep(Slot).any? { _1.offset >= @open_from }
      end

      def entered(at)
        at.register(0) == 1 ? @entries[at.address] = at.constant : refuse(:unknown_stack_write, at.to_s)
      end

      # The kernel's compiler writes one that changes nothing, as padding.
      def stack_write(at)
        refuse(:unknown_stack_write, at.to_s) unless at.mnemonic == "or" && at.registers.all?(1)
      end
    end

    # recorded is the starts of the functions that the runtime's compiler built.
    attr_reader :functions, :recorded, :frames, :flows, :addresses

    def initialize(options, elf_path, elf)
      @elf = elf
      objdump = options.fetch(:objdump)
      known = XtensaCode.instructions(S.run(objdump, "-d", elf_path))
      @pieces = elf.code_contents.map { |base, bytes| Bytes.new(objdump, base, bytes, known) }
      image, base = options[:rom]
      @pieces << Bytes.new(objdump, Integer(base, exception: false) || raise(S::Error, "--rom needs IMAGE,BASE"), S.read(image)) if image
      @words = address_words
      @recorded = elf.frames.keys.to_set
      walks = walk_all(elf.functions)
      @functions = walks.keys
      @frames = walks.to_h { |function, walk| [function.start, frame(function, walk)] }
      @flows = walks.to_h { |function, walk| [function.start, flow(function, walk)] }
      @addresses = held_addresses(walks.values)
    end

    # What an interrupt saves on the stack of the thread that it interrupts.  Its
    # first 16 bytes are those below the deepest frame, in which the core stores
    # registers of the frame above when it runs out of windows.  It is one context: the
    # entry of an interrupt masks every other of the levels that Zephyr's drivers use,
    # until the handler is on a stack of its own.
    def interrupted_bytes = @elf.fetch_symbol(CONTEXT).value

    def instruction(address) = piece(address)&.instruction(address)

    def word_at(address) = (piece(address) || @elf).word_at(address)

    # The labels whose addresses the image holds in a function and in the parts that a
    # compiler can put apart from it, which are named after it.
    def labels(function)
      @labels ||= @words.values.uniq.sort
      parts = @elf.functions.select { _1.name.start_with?("#{function.name}.cold") }
      [function, *parts].flat_map do |part|
        from = @labels.bsearch_index { _1 >= part.start } || @labels.size
        @labels.drop(from).take_while { _1 < part.finish } - [function.start]
      end
    end

    private

    def piece(address) = @pieces.find { _1.cover?(address) }

    # The words of what is loaded that hold an address, by place.
    def address_words
      @elf.relocations.filter_map do |relocation|
        next if OTHER_KINDS.include?(relocation.kind)
        unless relocation.kind == ADDRESS_WORD
          raise S::Error, "relocation kind #{relocation.kind} at #{S.place(relocation)} is not one the stack bound classifies"
        end

        [relocation.place, @elf.resolved_word(relocation)]
      end.to_h
    end

    # Every function's walk, those among them that only a call shows: one that an
    # assembler wrote without saying that it is a function, and one of the ROM.
    def walk_all(functions)
      walks = {}
      known = functions.to_set(&:start)
      waiting = functions.dup
      until waiting.empty?
        function = waiting.shift
        walk = walks[function] = Walk.new(self, function)
        (walk.calls - known).each do |start|
          known << start
          waiting << S::Function.new(name: @elf.name_at(start) || "0x#{start.to_s(16)}", start:, size: 0)
        end
      end
      walks
    end

    def switch?(function) = function.name == SWITCH

    def frame(function, walk) = switch?(function) ? instruction(function.start).constant + interrupted_bytes : walk.frame

    def flow(function, walk)
      calls, register, findings = switch?(function) ? [[], [], []] : [walk.calls, walk.register, walk.findings].map(&:to_a)
      S::Flow.new(calls:, jumps: [], shares: [], register:, derived_frame: 0, findings:)
    end

    # The addresses that the image holds: in data, at the word's place, and in a
    # word of the code, at each instruction that hands it on.
    def held_addresses(walks)
      loads = Hash.new { |all, place| all[place] = Set[] }
      walks.each { |walk| walk.loads.each { |at, place| loads[place] << at } }
      handed_on = walks.map(&:handed_on).reduce(Set[], :|)
      @words.flat_map do |place, value|
        places = loads.key?(place) ? loads[place] & handed_on : [place]
        symbols = @elf.objects_at(value)
        places.to_a.product(symbols.empty? ? [nil] : symbols).map { |at, symbol| S::Address.new(place: at, symbol:, value:) }
      end
    end
  end
end
