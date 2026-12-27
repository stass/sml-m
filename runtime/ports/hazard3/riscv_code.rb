# frozen_string_literal: true

# SPDX-License-Identifier: BSD-2-Clause

module StackBound
  # The reader of a firmware's code for a 32-bit RISC-V core with the integer calling
  # convention, compressed instructions and the push and pop of the extension Zcmp,
  # as clang and lld write it, and of the port's own assembly.
  #
  # A function is read from its first instruction along every way through it (Walk),
  # with what it has taken of the stack there and the registers whose values the code
  # made.  A jump out of it must have released the frame, but for one of a function
  # that took a stack of its own, which counts as a call.  A jump through a register is
  # written alike whether it stays in its function, as a switch does and a computed
  # goto, or leaves it.  Where the code loads the address from a table that a
  # relocation names and that nothing writes, the table tells.  Elsewhere the jump is
  # read as either.  One that may stay goes on at each label of the function that the
  # image holds.  A way goes on behind a call, whether or not the callee returns.
  #
  # Where the compiler recorded a function's frame, the code must take at least that.
  #
  # The core stores nothing on a trap, so a handler's frame is all that it costs.  The
  # table of traps is code, a jump for each: an exception's first, and then an
  # interrupt's of each number.  A handler gets its interrupts masked and counts
  # once.  Nothing masks an exception, so its handler, which it can interrupt itself,
  # must take a stack of its own or none.
  #
  # A port may name one function as the entry of the interrupts of every line, with the
  # table of the lines' handlers (--interrupts).  It alone lets a higher priority in
  # while a handler runs, so it stands on the stack once for each priority.  That holds
  # of its instructions as a whole, so it is read as one form (InterruptsEntry) and not
  # by its ways.  Its handlers run with the interrupts let in and may mask them and let
  # them in again; only which are kept back is not theirs to say.  Each handler is a
  # function that it calls, and every other trap is an exception's.
  #
  #   undecoded_code      bytes of a function that the assembler notes as data or the
  #                       disassembler does not decode, or an instruction that is not
  #                       read here: a jump of another kind, a call that links in
  #                       another register than ra, and a write of the place that a
  #                       trap returns to;
  #   unowned_code        instructions in a section of code that lie in no function;
  #   unknown_stack_write a write of the stack pointer otherwise than by a constant,
  #                       or by the address of a stack before the one it came on is
  #                       used;
  #   unbounded_frame     a way that takes more of the stack each time round;
  #   unbalanced_stack    a release of more than the function took, or a return or a
  #                       jump out of it before it released all, or a use of what lies
  #                       below the part taken;
  #   return_elsewhere    a return, or a jump out, with another return address than the
  #                       caller's;
  #   wrong_return        a handler that ends as a function does, leaves through a
  #                       register or is called, a function that ends as a handler
  #                       does, one that returns from a handler's own stack, or a
  #                       function that leaves its own stack through a register;
  #   misread_frame       code that takes less than the compiler's record says;
  #   runs_on             a way that ends in no jump or return, but in what lies behind;
  #   unseen_address      an address made from the program counter of which the
  #                       assembler kept no relocation;
  #   misplaced_stack     a function that sets the stack pointer to another address than
  #                       the top of the stack that the port gives it, or does not set it;
  #   exception_stack     an exception's handler that uses the stack it came on;
  #   nested_handler      a function that a handler reaches may unmask the interrupts,
  #                       where the core masked them for the handler, or write a register
  #                       that says which of them are kept back;
  #   other_entry         the interrupts' entry is not of the one form that is read.
  class RiscvCode
    CORES = %w[rp2350-hazard3].freeze

    # The relocation kinds that put a symbol's address into the image.
    ADDRESS_WORD = 1 # R_RISCV_32
    ADDRESS_KINDS = Set[
      ADDRESS_WORD,
      # Two of the linker's own, cut to a byte in the ELF: the low part, in an addition or
      # a load and in a store, of an address within 2,048 bytes of 0, whose high part it
      # dropped: that of a function that is declared weak and not linked.
      2, 3,
      23, # R_RISCV_PCREL_HI20: the high part, by auipc
      26, # R_RISCV_HI20: the high part, by lui
      27, # R_RISCV_LO12_I: LOW_PART
      28  # R_RISCV_LO12_S: the low part, in a store
    ].freeze
    # Those of calls and jumps, which the disassembly shows; of the low part of what
    # auipc made, which names the auipc; and of nothing, once the linker has made its
    # code shorter.
    OTHER_KINDS = Set[
      0,  # R_RISCV_NONE
      16, # R_RISCV_BRANCH
      17, # R_RISCV_JAL
      18, # R_RISCV_CALL
      19, # R_RISCV_CALL_PLT
      24, # R_RISCV_PCREL_LO12_I
      25, # R_RISCV_PCREL_LO12_S
      43, # R_RISCV_ALIGN
      44, # R_RISCV_RVC_BRANCH
      45, # R_RISCV_RVC_JUMP
      51  # R_RISCV_RELAX
    ].freeze
    # Where this is defined, the linker can make an address from the global pointer, and
    # keeps no relocation that says so.
    GLOBAL_POINTER = "__global_pointer$"

    # The low part of an address that lui began, in an addition or a load.
    LOW_PART = 27
    # How the compiler names the table of a switch, which holds labels alone.
    SWITCH_TABLE = ".LJTI"

    # Those of what auipc makes: an address, or a call's.
    NEAR_KINDS = Set[23, 18, 19].freeze

    # The bytes of one jump of the table of traps, and its least number of them: the
    # highest interrupt that the core raises, an external one, has the number 11.
    TRAP_BYTES = 4
    EXTERNAL = 11
    TRAPS = EXTERNAL + 1

    Instruction = Data.define(:address, :size, :mnemonic, :operands) do
      def following = address + size
      def constant = Integer(operands.last, exception: false) || raise(Error, "#{self} has no constant")
      def registers = operands.join(" ").scan(/\b(?:ra|sp|gp|tp|t\d|s\d+|a\d)\b/)
      def target = operands.last.to_s[/\A0x(\h+)\z/, 1]&.to_i(16) || raise(Error, "#{self} has no target")
      def text = [mnemonic, operands.join(", ")].reject(&:empty?).join(" ")
      def to_s = "#{text} at 0x#{address.to_s(16)}"
    end

    # The instructions of a disassembly that shows each one's bytes.
    def self.instructions(text)
      lines = text.each_line.first(MAX_DISASSEMBLY_LINES + 1)
      raise Error, "disassembly exceeds #{MAX_DISASSEMBLY_LINES} lines" if lines.size > MAX_DISASSEMBLY_LINES

      lines.filter_map do |line|
        next unless line.chomp =~ /\A\s*(\h+):\s+(\h{4}|\h{8})\s+([a-z][a-z0-9.]*)(?:\s+(.*))?\z/

        address, raw, mnemonic, operands = Regexp.last_match.captures
        operands = operands.to_s.sub(/\s*<[^<]*>\z/, "").strip
        Instruction.new(address: address.to_i(16), size: raw.size / 2, mnemonic:,
                        operands: operands.split(/,\s*(?![^{]*\})/))
      end
    end

    # The address of a table that nothing writes, and what it holds: the least and the
    # greatest of a function's labels, or nil for the starts of functions.
    Table = Data.define(:address, :labels) do
      def functions? = labels.nil?
      def within?(function) = !functions? && labels.all? { |label| label > function.start && label < function.finish }
    end

    # One function, read along every way from its start.
    class Walk
      BRANCH = /\Ab(?:eq|ne|lt|ge|gt|le)(?:u|z)?\z/
      # The stores, by the bytes that each writes.
      STORES = { "sb" => 1, "sh" => 2, "sw" => 4 }.freeze
      # What is read of jumps rests on the disassembler, which decodes no other than
      # these for this core.  Those of UNREAD no code here has: a jump by the table of
      # the extension Zcmt, and a return to a mode that nothing runs in.
      UNREAD = /\A(?:cm\.j\w+|sret|uret|dret|mnret)\z/
      # The writes of a control register, but for those that clear bits of it alone.
      CONTROL_WRITE = /\Acsrr?[ws]i?\z/
      CONTROL_CLEAR = /\Acsrr?ci?\z/
      # The bit of mstatus that lets the core take an interrupt.
      INTERRUPTS = 8
      # The registers that say where an interrupt goes and which are kept back: mtvec, and
      # the controller's of priorities, the next line and thresholds.
      ORDER = Set["mtvec", "0xbe3", "0xbe4", "0xbe5"].freeze
      # The registers that a callee keeps, all of which a push and a pop can name.
      KEPT = /\As\d+\z/
      WORD = 4
      TIMES = { "sh1add" => 2, "sh2add" => 4, "sh3add" => 8 }.freeze
      # The most heights of the stack at which one instruction is read.
      MAX_HEIGHTS = 8
      # Where every jump to a label that the code does not name goes first, so that a
      # function of many such jumps and many labels is read once for each and not for
      # each pair.
      LABELS = :labels

      # Where the stack pointer stands: taken bytes below where the function got it, or
      # below the address stack that the function set it to.  half is whether only the
      # high part of that address is made yet.
      Height = Data.define(:stack, :taken, :half)
      # A number that the code made, with the table whose address it is, or nil; an
      # address in a table by an index that is not known; a word loaded from there; and
      # what mstatus was when the function looked.
      Made = Data.define(:number, :table)
      Element = Data.define(:table)
      Loaded = Data.define(:table)
      STATUS = :status
      # known is what is known of registers, each one of those above.  strayed is
      # whether the register of the return address holds another than the caller's, and
      # saved how far below where the function got the stack that one is stored, or nil.
      Registers = Data.define(:known, :strayed, :saved) do
        # What holds on both of two ways that meet.
        def |(other)
          with(known: known.select { |name, value| other.known[name] == value }, strayed: strayed || other.strayed,
               saved: (saved if saved == other.saved))
        end

        def drop(names) = with(known: known.except(*names))
        def make(name, value) = with(known: known.merge(name => value))
        def number(name) = known[name].then { |value| value.number if value.is_a?(Made) }
        def table(name) = known[name].then { |value| value.table if value.is_a?(Made) }
      end

      # frame is the most bytes that the function takes of one stack, stack the address
      # that it sets the stack pointer to, or nil, unmasks whether it may let the core
      # take an interrupt, reorders whether it may say which are kept back, returns the
      # instructions that it returns by, and ends the functions among calls that it goes
      # on to from a stack of its own.
      attr_reader :calls, :jumps, :register, :frame, :unmasks, :reorders, :returns, :ends

      def stack = @tops.first

      # record is the frame that the compiler noted, nil for assembly, labels the set of
      # the function's labels that the image holds, and tables the table whose address
      # an addition at a place makes, by the place.
      def initialize(function, code, starts:, labels:, tables:, record:)
        @function = function
        @code = code.to_h { |insn| [insn.address, insn] }
        @starts = starts
        @labels = labels
        @tables = tables
        @record = record
        @calls = Set[]
        @jumps = Set[]
        @register = Set[]
        @findings = Set[]
        @frame = 0
        @uses_first = false
        @unmasks = false
        @reorders = false
        @returns = Set[]
        @ends = Set[]
        @tops = Set[]
        @set_by = nil
        @states = Hash.new { |all, address| all[address] = {} }
        @waiting = []
        way_to(function.start, Height.new(stack: nil, taken: 0, half: false),
               Registers.new(known: {}, strayed: false, saved: nil))
        read(*@waiting.shift) until @waiting.empty?
        settle
      end

      def flow = Flow.new(calls: calls.to_a, jumps: jumps.to_a, register: register.to_a, findings: @findings.to_a)

      private

      def refuse(rule, what)
        @findings << Finding.new(rule:, detail: "#{@function.name}: #{what}")
        nil
      end

      # Goes on at an address, at a height of the stack.  What was stored below there
      # is not kept.
      def way_to(address, height, registers)
        registers = registers.with(saved: nil) if registers.saved && registers.saved > height.taken
        heights = @states[address]
        before = heights[height]
        met = before.nil? ? registers : before | registers
        return if met == before
        if before.nil? && heights.size == MAX_HEIGHTS
          return refuse(:unbounded_frame, "the stack grows on the ways to 0x#{address.to_s(16)}")
        end

        heights[height] = met
        @waiting << [address, height]
      end

      def read(address, height)
        registers = @states[address].fetch(height)
        return @labels.each { |label| way_to(label, height, registers) } if address == LABELS

        at = @code[address] or
          return refuse(:undecoded_code, "it goes to 0x#{address.to_s(16)}, where no instruction starts")
        @frame = [@frame, height.taken].max
        @tops << height.stack if height.stack && !(height.half && at.operands.first(2) == %w[sp sp])
        uses(height) if uses_stack?(at)
        if at.operands.any? { |place| place.match?(/\A-\w+\(sp\)\z/) }
          refuse(:unbalanced_stack, "#{at} uses the stack below what is taken")
        end
        ways(at, height, registers).each { |to, *state| go(at, to, *state) }
      end

      def go(at, to, height, registers)
        return way_to(to, height, registers) unless to == @function.finish && to == at.following
        return if @record && at.mnemonic.match?(/\Ajalr?\z/)

        refuse(:runs_on, "it ends with #{at}")
      end

      # Where the instruction leads, each with the height of the stack and the
      # registers there.
      def ways(at, height, registers)
        case at.mnemonic
        when "jal" then called(at, at.target, height, registers)
        when "j" then jumped(at, at.target, height, registers)
        when BRANCH then [[at.following, height, registers], *jumped(at, at.target, height, registers)]
        when "jalr", "jr" then through(at, height, registers)
        when "ret", "mret" then returned(at, height, registers)
        when UNREAD then refuse(:undecoded_code, "#{at} is not read") || []
        when "unimp" then []
        when /\Acm\./ then moved_by_list(at, height, registers)
        else
          control(at, registers)
          height = moved(at, height, registers) if at.operands.first == "sp" && !STORES.key?(at.mnemonic)
          height ? [[at.following, height, made(at, height, registers)]] : []
        end
      end

      # A copy of the stack pointer alone takes and touches nothing.
      def uses_stack?(at)
        return false if at.mnemonic == "mv" && at.operands.last == "sp"

        at.mnemonic.start_with?("cm.p") || (at.registers.include?("sp") && !(at.operands.first == "sp" && sets?(at)))
      end

      # Notes a use of the stack that the function came on.
      def uses(height) = @uses_first ||= height.stack.nil?

      # A call leaves the registers as they were that the convention has it keep, and in
      # ra the address behind it.
      def called(at, target, height, registers)
        if at.operands.size > 1 && at.operands.first != "ra"
          return refuse(:undecoded_code, "#{at} is not read") || []
        end

        return [] if target && own_start?(at, target)

        uses(height)
        if target.nil? then @register << :call
        elsif @starts.include?(target) then @calls << target
        else enters(target)
        end
        kept = registers.known.select { |name, _| name.match?(KEPT) }
        [[at.following, height, registers.with(known: kept, strayed: true)]]
      end

      # Whether a call goes to its own first instruction, as the linker writes one of a
      # function that is declared weak and not linked: round and round, and never on.
      def own_start?(at, target)
        first = @code[target]
        target == at.address || (first&.mnemonic == "auipc" && first.following == at.address)
      end

      # A jump within the function, or out of it to another's start.
      def jumped(at, target, height, registers)
        return [[target, height, registers]] if target.between?(@function.start, @function.finish - 1)

        leaves(at, height, registers)
        if !@starts.include?(target) then enters(target)
        else
          (released?(height) ? @jumps : @calls) << target
          @ends << target if height.stack
        end
        []
      end

      # Checks a jump out of the function: what it goes on to returns for it.  A
      # function that set the stack pointer has no stack to give back.
      def leaves(at, height, registers)
        uses(height)
        return if height.stack

        refuse(:unbalanced_stack, "#{at} leaves with #{height.taken} bytes held") unless released?(height)
        strays(at) if registers.strayed
      end

      def strays(at) = refuse(:return_elsewhere, "#{at} leaves with another return address")

      def enters(target) = refuse(:branch_into_function, "it enters 0x#{target.to_s(16)}, which is no function's start")
      def released?(height) = height.stack.nil? && height.taken.zero?

      # A call or a jump through a register.  It goes to the address that the code made
      # in it, on every way there alike; or by a table of the function's labels or of
      # functions; or it is not known, and leaves a function that has no label.
      def through(at, height, registers)
        offset, base = at.operands.last.to_s.match(/\A(?:(-?\w+)\()?(\w+)\)?\z/)&.captures
        base or raise Error, "#{at} has no register"
        value = registers.number(base)
        target = (value + Integer(offset || 0)) & 0xffffffff if value
        return called(at, target, height, registers) if at.mnemonic == "jalr"
        return jumped(at, target, height, registers) if target

        table = registers.known[base].then { |held| held.table if held.is_a?(Loaded) && offset.nil? }
        # Whether what it goes on to returns, onto a stack that is not its own, would
        # not be known.
        if height.stack && !table&.within?(@function)
          refuse(:wrong_return, "#{at} leaves a stack of the function's own through a register")
        end
        if @labels.empty? || table&.functions?
          leaves(at, height, registers)
          @register << (released?(height) ? :jump : :call)
          return []
        end
        uses(height)
        strays(at) if registers.strayed && released?(height) && !table&.within?(@function)
        @register << if table&.within?(@function) then :goto
                     elsif released?(height) then :either
                     else :either_held
                     end
        [[LABELS, height, registers]]
      end

      def returned(at, height, registers)
        @returns << at.mnemonic
        held = height.stack ? "on a stack of its own" : "with #{height.taken} bytes held"
        refuse(:unbalanced_stack, "#{at} returns #{held}") unless released?(height)
        refuse(:return_elsewhere, "#{at} returns to an address that the code made or moved") if registers.strayed
        []
      end

      # A push or a pop of a list of registers, and the moves of two.
      def moved_by_list(at, height, registers)
        behind = registers.drop(registers.known.keys.grep(KEPT))
        return [[at.following, height, behind.drop(%w[a0 a1])]] if at.mnemonic.start_with?("cm.mv")

        unless at.mnemonic.match?(/\Acm\.(?:push|pop|popretz?)\z/)
          return refuse(:undecoded_code, "#{at} is not read") || []
        end

        before = height
        height = shift(at, height, at.constant)
        return [] if height.nil?

        # The registers lie below the higher end, ra lowest.
        slot = [before.taken, height.taken].min + WORD * listed(at)
        behind = if at.mnemonic == "cm.push" then behind.with(saved: (slot unless registers.strayed))
                 else behind.drop(["ra"]).with(strayed: registers.saved != slot)
                 end
        return returned(at, height, behind) if at.mnemonic.start_with?("cm.popret")

        [[at.following, height, behind]]
      end

      # How many registers a list names: ra, and those from s0 up to its last.
      def listed(at) = 1 + (at.operands.first[/s(\d+)\}\z/, 1]&.then { |last| Integer(last) + 1 } || 0)

      # The height behind a write of the stack pointer, nil for one that is refused.
      def moved(at, height, registers)
        case at.mnemonic
        when "auipc", "lui" then set(at, height, high_part(at), half: true)
        when "li" then set(at, height, at.constant, half: false)
        when "addi", "mv"
          offset = at.mnemonic == "addi" ? at.constant : 0
          return refuse(:unknown_stack_write, at.to_s) unless at.operands[1] == "sp"
          return shift(at, height, offset) unless height.half

          height.with(stack: (height.stack + offset) & 0xffffffff, half: false)
        else
          change = added(at, registers)
          change ? shift(at, height, change) : refuse(:unknown_stack_write, at.to_s)
        end
      end

      # The stack pointer is set to an address, which one instruction of a function
      # does, before the function takes any of the stack that it came on.
      def set(at, height, address, half:)
        @set_by ||= at
        return refuse(:unknown_stack_write, at.to_s) if @set_by != at || (height.stack.nil? && height.taken.positive?)

        Height.new(stack: address & 0xffffffff, taken: 0, half:)
      end

      def sets?(at) = %w[auipc lui li].include?(at.mnemonic)

      def shift(at, height, change)
        taken = height.taken - change
        return refuse(:unbalanced_stack, "#{at} releases more than was taken") if taken.negative?

        height.with(taken:, half: false)
      end

      # The constant that an addition of a register to the stack pointer adds, or nil.
      def added(at, registers)
        first, second = at.operands.drop(1)
        case at.mnemonic
        when "add"
          return unless [first, second].include?("sp")

          signed(registers.number(first == "sp" ? second : first))
        when "sub" then signed(registers.number(second))&.then { |value| -value } if first == "sp"
        when *TIMES.keys
          signed(registers.number(first))&.then { |value| TIMES.fetch(at.mnemonic) * value } if second == "sp"
        end
      end

      def signed(word) = word && word >= 1 << 31 ? word - (1 << 32) : word
      def high_part(at) = (at.mnemonic == "auipc" ? at.address : 0) + (at.constant << 12)

      # The registers behind an instruction that goes on.  One that makes a value noted
      # here writes no other register, and any other leaves nothing known in those that it
      # names.
      def made(at, height, registers)
        to, from = at.operands
        slot = slot(from, height)
        return stored(at, slot, registers) if STORES.key?(at.mnemonic)

        value = value_of(at, registers) unless %w[zero sp].include?(to)
        behind = value ? registers.make(to, value) : registers.drop(at.registers)
        # What is no load may write there: an atomic.
        writes = !at.mnemonic.start_with?("l") && at.operands.any? { |place| place.end_with?("(sp)") }
        behind = behind.with(saved: nil) if writes
        if to == "ra"
          behind = behind.with(strayed: at.mnemonic != "lw" || slot.nil? || slot != registers.saved)
        end
        behind
      end

      # How far a place by the stack pointer lies below where the function got the stack.
      def slot(place, height)
        offset = place.to_s[/\A(-?\w+)\(sp\)\z/, 1]
        height.taken - Integer(offset) if offset
      end

      # A store of the caller's return address is noted, and one over it ends that.
      def stored(at, slot, registers)
        return registers if slot.nil?
        return registers.with(saved: slot) if at.mnemonic == "sw" && at.operands.first == "ra" && !registers.strayed

        bytes = STORES.fetch(at.mnemonic)
        over = registers.saved && slot.between?(registers.saved - WORD + 1, registers.saved + bytes - 1)
        over ? registers.with(saved: nil) : registers
      end

      def value_of(at, registers)
        _, first, second = at.operands
        case at.mnemonic
        when "li" then number(at.constant)
        when "lui", "auipc" then number(high_part(at))
        when "addi" then registers.number(first)&.then { |base| number(base + at.constant, at) }
        # An addition of nothing is written so too.
        when "mv"
          base = registers.number(first) if @tables[at.address]
          base ? number(base, at) : registers.known[first]
        when "add" then (registers.table(first) || registers.table(second))&.then { |table| Element.new(table:) }
        when "sh2add" then registers.table(second)&.then { |table| Element.new(table:) }
        when "lw" then loaded(registers, first)
        when "csrr", "csrrci" then STATUS if first == "mstatus"
        when "andi" then STATUS if registers.known[first] == STATUS
        end
      end

      def number(value, at = nil)
        value &= 0xffffffff
        table = @tables[at.address] if at
        Made.new(number: value, table: (table if table&.address == value))
      end

      # An offset can say that the index does not count from the table's start, and then
      # the word may lie elsewhere.
      def loaded(registers, place)
        base = place[/\A0x0\((\w+)\)\z/, 1]
        element = registers.known[base]
        Loaded.new(table: element.table) if element.is_a?(Element)
      end

      # A write of mstatus may unmask the interrupts, but for one that puts back what the
      # function found there; and one of the order of interrupts may let any in.
      def control(at, registers)
        return unless at.mnemonic.match?(CONTROL_WRITE) || at.mnemonic.match?(CONTROL_CLEAR)

        refuse(:undecoded_code, "#{at} is not read") if at.operands.include?("mepc")
        @reorders ||= at.operands.any? { |operand| ORDER.include?(operand) }
        return unless at.mnemonic.match?(CONTROL_WRITE) && at.operands.include?("mstatus")

        @unmasks ||= if at.mnemonic.end_with?("i") then at.constant.anybits?(INTERRUPTS)
                     else registers.known[at.operands.last] != STATUS
                     end
      end

      # What only the whole of the function shows.
      def settle
        if @record && frame < @record
          refuse(:misread_frame, "its code takes #{frame} bytes of the stack, and its record says #{@record}")
        end
        return unless (stack && @uses_first) || @tops.size > 1

        refuse(:unknown_stack_write, "it sets the stack pointer to an address, and does not use that stack alone")
      end
    end

    # The interrupts' entry, held to one sequence of instructions, in which nothing but
    # the bytes that it holds below its push is free.  With interrupts masked by the
    # core it stores what a handler may change, and takes into registers that a handler
    # keeps the three that the next trap overwrites: the place to return to, mstatus and
    # the controller's thresholds.  It takes the next line, by an access that raises the
    # threshold to above that line's priority, and lets interrupts in only while the
    # line's handler runs.  So it is entered again only for a higher priority than the
    # one that it serves, and it puts everything back with interrupts masked.
    class InterruptsEntry
      PUSH = "{ra, s0-s2}"
      PUSHED = 16
      WORD = 4
      SAVED = %w[t0 t1 t2 a0 a1 a2 a3 a4 a5 a6 a7 t3 t4 t5 t6].freeze
      THRESHOLDS = "0xbe5" # meicontext
      TAKE_LINE = "csrrsi a0, 0xbe4, 0x1" # meinext

      attr_reader :findings, :frame, :calls

      # code is the entry's instructions, table the address of the table of handlers, and
      # handlers their starts.
      def initialize(function, code, table:, handlers:)
        held = code[1]&.operands&.last.to_s[/\A-0x(\h+)\z/, 1].to_i(16)
        @frame = PUSHED + held
        @calls = handlers.to_set
        wrong = difference(code.map(&:text), form(held, table, code))
        unless (held % 16).zero? && held >= SAVED.size * WORD
          wrong ||= ["a frame of #{held} bytes", "whole sixteens with room for what it stores"]
        end
        @findings = wrong ? [finding(function, *wrong)] : []
      end

      def flow = Flow.new(calls: calls.to_a, jumps: [], register: [], findings:)
      def jumps = Set[]
      def ends = Set[]
      def returns = Set["mret"]
      def unmasks = false
      def reorders = false
      def stack = nil

      private

      def finding(function, found, due)
        Finding.new(rule: :other_entry, detail: "#{function.name} has #{found || 'its end'} " \
                                                "where the entry's form has #{due || 'its end'}")
      end

      # The first instruction that is another than the form's, a branch by where it goes
      # only when all else is alike, since one too many moves every place behind it.
      def difference(found, due)
        size = [found.size, due.size].max
        pairs = Array.new(size) { |i| [found[i], due[i]] }
        pairs.find { |pair| pair.map { |text| text&.sub(/\A(b\w+ \w+), .*/, '\1') }.uniq.size > 1 } ||
          pairs.find { |text, other| text != other }
      end

      # The whole of the form.  Its labels are places in the code itself.
      def form(held, table, code)
        store, load = %w[sw lw].map do |by|
          SAVED.each_with_index.map { |name, i| "#{by} #{name}, 0x#{(WORD * i).to_s(16)}(sp)" }
        end
        low = (table & 0xfff ^ 0x800) - 0x800
        begins = ["cm.push #{PUSH}, -#{PUSHED}", "addi sp, sp, -0x#{held.to_s(16)}", *store,
                  "csrr s0, mepc", "csrr s1, mstatus", "csrr s2, #{THRESHOLDS}", TAKE_LINE]
        serves = ["csrsi mstatus, 0x8", "lui a1, 0x#{(table - low >> 12).to_s(16)}", low_part(low),
                  "add a0, a0, a1", "lw a0, 0x0(a0)", "jalr a0", "csrci mstatus, 0x8", TAKE_LINE]
        serving = begins.size + 1
        ended = serving + serves.size + 1
        [*begins, "bltz a0, #{label(code, ended)}", *serves, "bgez a0, #{label(code, serving)}",
         "csrw #{THRESHOLDS}, s2", "csrw mstatus, s1", "csrw mepc, s0", *load,
         "addi sp, sp, 0x#{held.to_s(16)}", "cm.pop #{PUSH}, #{PUSHED}", "mret"]
      end

      # An addition of nothing is written as a move.
      def low_part(low)
        low.zero? ? "mv a1, a1" : "addi a1, a1, #{'-' if low.negative?}0x#{low.abs.to_s(16)}"
      end

      def label(code, index) = "0x#{code[index]&.address.to_i.to_s(16)}"
    end

    attr_reader :functions, :frames, :flows, :findings, :addresses

    def initialize(options, elf_path, elf)
      if elf.symbol(GLOBAL_POINTER)
        raise Error, "the image defines #{GLOBAL_POINTER}, from which the linker makes addresses unseen"
      end

      @elf = elf
      records = elf.frames
      # Assembly has no symbol that names its file, so none is known for it.
      @functions = elf.functions.map { |f| records.key?(f.start) ? f : f.with(file: nil) }
      @starts = functions.to_set(&:start)
      text = StackBound.run(options.fetch(:objdump), "-d", "-z", "--mcpu=#{options.fetch(:mcpu)}", elf_path)
      all = RiscvCode.instructions(text)
      @code = StackBound.instructions_by_function(all, functions)
      @interrupts, @handlers = interrupts(options)
      @addresses = held_addresses
      @walks = walk_all(records)
      @findings = unowned(all) + undecoded + unseen + marked_data
      @frames = @walks.transform_values(&:frame)
      @flows = @walks.transform_values(&:flow)
      @stacks = @walks.transform_values(&:stack).compact
    end

    # How the core enters the firmware: at the ELF's entry, and by the jumps of the
    # table of traps.  The core stores nothing on the stack for a trap; the interrupts'
    # entry does, before each handler that it calls.
    def entries(vectors)
      table = functions.find { |f| f.name == vectors } || raise(Error, "the table of traps #{vectors} is no function")
      raise Error, "the ELF's entry 0x#{@elf.entry.to_s(16)} is no function's start" unless @starts.include?(@elf.entry)

      exception, *lines = @code.fetch(table.start, []).each_with_index.map do |at, i|
        whole = at.mnemonic == "j" && at.address == table.start + i * TRAP_BYTES
        next at.target if whole && @starts.include?(at.target)

        raise Error, "#{at} in the table of traps #{vectors} is no jump to a function"
      end
      raise Error, "the table of traps #{vectors} has fewer than #{TRAPS} jumps" if lines.size < TRAPS - 1

      common = { stack_top: nil, reset: @elf.entry, exceptions: [exception] }
      return Entries.new(**common, lines:, ways: [table.start]) if @interrupts.nil?

      others = lines.each_with_index.reject { |start, i| start == (i == EXTERNAL - 1 ? @interrupts : exception) }
      raise Error, "the table of traps #{vectors} has another handler than the interrupts' entry" if others.any?

      Entries.new(**common, lines: @elf.words(@handlers), line_frame: frames.fetch(@interrupts),
                  ways: [table.start, @interrupts])
    end

    # The tables beside the vectors that hold the addresses of handlers.
    def handler_tables = [@handlers].compact

    # What the ways into the firmware show beside its graph.  tops is the top of the
    # stack of each function that the port says takes one, by the function's start.
    def entry_findings(entries, program, tops)
      trapped = @interrupts ? entries.exceptions + [@interrupts] : entries.handlers - [entries.reset]
      masked = trapped - [@interrupts]
      misplaced_stacks(tops) + exception_stacks(entries, program, tops) +
        nested_handlers(trapped, program, &:reorders) + nested_handlers(masked, program, &:unmasks) +
        wrong_returns(trapped, program, entries.ways)
    end

    private

    def name(start) = functions.find { |f| f.start == start }.name

    # The start of the interrupts' entry and the table of the lines' handlers, by the
    # names that the port gives.
    def interrupts(options)
      names = options[:interrupts] or return
      entry = functions.find { |f| f.name == names.first }
      raise Error, "the interrupts' entry #{names.first} is no function" if entry.nil?

      handlers = @elf.fetch_symbol(names.last)
      raise Error, "the table of handlers #{names.last} is no constant" unless @elf.constant?(handlers)

      stray = @elf.words(handlers).find { |start| !@starts.include?(start) }
      raise Error, "the table of handlers holds 0x#{stray.to_s(16)}, which is no function's start" if stray

      [entry.start, handlers]
    end

    def walk_all(records)
      all = addresses.select(&:label).map(&:value).uniq.sort
      tables = tables_made(all.to_set)
      functions.to_h do |f|
        if f.start == @interrupts
          entry = InterruptsEntry.new(f, @code.fetch(f.start, []), table: @handlers.value,
                                      handlers: @elf.words(@handlers))
          next [f.start, entry]
        end

        from = all.bsearch_index { |label| label > f.start } || all.size
        labels = all.drop(from).take_while { |label| label < f.finish }.to_set
        [f.start, Walk.new(f, @code.fetch(f.start, []), starts: @starts, labels:, tables:, record: records[f.start])]
      end
    end

    # The tables whose addresses the code makes, by the place of the addition.
    def tables_made(labels)
      words = @elf.relocations.select { |r| r.kind == ADDRESS_WORD }.sort_by(&:place)
      tables = Hash.new { |all, symbol| all[symbol] = table_at(symbol, words, labels) }
      low = @elf.relocations.select { |r| r.kind == LOW_PART && r.addend.zero? }
      low.to_h { |r| [r.place, tables[r.symbol]] }.compact
    end

    # The table that a symbol names, or nil for one that something writes or that holds
    # anything else than labels or the starts of functions, but for zeros.
    def table_at(symbol, words, labels)
      return unless @elf.constant?(symbol)

      switch = symbol.name.start_with?(SWITCH_TABLE)
      return unless switch || (symbol.type == Elf::OBJECT && (symbol.size % 4).zero?)

      size = switch ? 4 : symbol.size
      from = words.bsearch_index { |word| word.place >= symbol.value } || words.size
      held = words.drop(from).take_while { |word| word.place < symbol.value + size }
      held = held.map { |word| @elf.resolved_word(word) }
      return if held.empty? || !(switch || @elf.words(symbol).count(&:nonzero?) == held.size)
      return Table.new(address: symbol.value, labels: held.minmax) if held.all? { |address| labels.include?(address) }

      Table.new(address: symbol.value, labels: nil) if held.all? { |address| @starts.include?(address) }
    end

    # The compiler names a label by a symbol of its own, or by the section's.
    def held_addresses
      @elf.relocations.reject { |r| OTHER_KINDS.include?(r.kind) }.map do |r|
        raise StackBound.unclassified(r) unless ADDRESS_KINDS.include?(r.kind)

        named = r.symbol.name.start_with?(".L") || @elf.section_symbol?(r.symbol)
        Address.new(place: r.place, symbol: r.symbol, value: (r.symbol.value + r.addend) & 0xffffffff,
                    label: named && r.kind == ADDRESS_WORD && @elf.code?(r.symbol))
      end
    end

    def unowned(all)
      locate = StackBound.locator(functions)
      stray = all.find { |at| !%w[unimp nop].include?(at.mnemonic) && locate.call(at.address).nil? }
      stray ? [Finding.new(rule: :unowned_code, detail: "#{stray} lies in no function")] : []
    end

    # The functions of which instructions do not cover every byte.
    def undecoded
      functions.filter_map do |f|
        at = @code.fetch(f.start, []).reduce(f.start) { |reached, insn| insn.address == reached ? insn.following : reached }
        next if at == f.finish

        Finding.new(rule: :undecoded_code, detail: "#{f.name}: nothing is decoded at 0x#{at.to_s(16)}")
      end
    end

    def marked_data
      locate = StackBound.locator(functions)
      @elf.data_in_code.filter_map do |address|
        function = locate.call(address) or next
        Finding.new(rule: :undecoded_code, detail: "#{function.name}: data stands at 0x#{address.to_s(16)}")
      end
    end

    # An address that the assembler made whole, within one section of assembly, has
    # no relocation, and the graph is not told of it.  A call's shows itself.
    def unseen
      noted = @elf.relocations.select { |r| NEAR_KINDS.include?(r.kind) }.to_set(&:place)
      functions.flat_map do |f|
        @code.fetch(f.start, []).each_cons(2).filter_map do |at, behind|
          next if at.mnemonic != "auipc" || noted.include?(at.address)
          next if %w[jalr jr].include?(behind.mnemonic) && behind.operands.last.match?(/\b#{at.operands.first}\b/)

          Finding.new(rule: :unseen_address, detail: "#{f.name}: #{at} makes an address that no relocation names")
        end
      end
    end

    def misplaced_stacks(tops)
      (tops.keys | @stacks.keys).reject { |start| tops[start] == @stacks[start] }.map do |start|
        set = @stacks[start]&.then { |to| "sets the stack pointer to 0x#{to.to_s(16)}" } || "sets no stack pointer"
        due = tops[start]&.then { |to| "its stack's top is 0x#{to.to_s(16)}" } ||
              "the port gives it no stack of its own"
        Finding.new(rule: :misplaced_stack, detail: "#{name(start)} #{set}, and #{due}")
      end
    end

    def exception_stacks(entries, program, tops)
      using = entries.exceptions.reject { |start| tops.key?(start) || program.depth(start).zero? }
      using.map do |start|
        Finding.new(rule: :exception_stack, detail: "#{name(start)} uses the stack that an exception came on")
      end
    end

    # A finding for each function reached from the handlers of which the block holds.
    def nested_handlers(handlers, program)
      reached = program.reached(handlers)
      reached.keys.select { |start| yield @walks.fetch(start) }.map do |start|
        way = program.way(reached, start).join(" > ")
        Finding.new(rule: :nested_handler, detail: "a handler may let the core take another interrupt: #{way}")
      end
    end

    # Only a handler, and what it goes on to by jumps, returns as a trap does, and
    # nothing else calls it or goes on to it but ways, those by which the core does.
    # What one goes on to from a stack of its own does not return.
    def wrong_returns(handlers, program, ways)
      handling = onward(handlers) { |walk| walk.jumps }
      ending = onward(handling.flat_map { |start| @walks.fetch(start).ends.to_a }) { |walk| walk.jumps + walk.ends }
      called = @walks.values.flat_map { |walk| walk.calls.to_a }.to_set
      functions.flat_map do |f|
        away = (handling | ending).include?(f.start) && program.flow(f.start).register.include?(:jump)
        wrong = away ? ["ends a handler and leaves through a register"] : []
        entered = @walks.fetch(f.start).jumps.any? { |to| handlers.include?(to) }
        wrong << "goes on to a handler and is none" if entered && !(handling + ways).include?(f.start)
        wrong += @walks.fetch(f.start).returns.filter_map do |how|
          if ending.include?(f.start) then "returns by #{how} from a handler's own stack"
          elsif how == "mret" && !handling.include?(f.start) then "is no handler and returns by mret"
          elsif how == "mret" && called.include?(f.start) then "is a handler and is called"
          elsif how != "mret" && handling.include?(f.start) then "is a handler and returns by #{how}"
          end
        end
        wrong.map { |what| Finding.new(rule: :wrong_return, detail: "#{f.name} #{what}") }
      end
    end

    # The functions at starts and those that a way of leaving goes on to from them.
    def onward(starts)
      found = Set[]
      waiting = starts.dup
      while (start = waiting.shift)
        waiting.concat(yield(@walks.fetch(start)).to_a) if found.add?(start)
      end
      found
    end
  end
end
