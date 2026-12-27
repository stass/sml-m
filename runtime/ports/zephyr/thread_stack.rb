# frozen_string_literal: true

# SPDX-License-Identifier: BSD-2-Clause
#
# The bound of the engine thread's stack in a linked Zephyr firmware:
#
#   ruby thread_stack.rb --objdump PATH --nm PATH --mcpu CPU --code SECTIONS
#       [--archive LIBRARY]... [--rom IMAGE,BASE] --targets FILE... --report FILE
#       ELF [IR...]
#
# The graph and its rules are those of the M-profile firmwares' whole-program
# bound (arm-m/stack_bound.rb), over the functions that the engine thread's
# entry reaches and no others.  What each function takes and calls, and where the
# image holds an address, is read by the core's own reader (CODES).  A call through
# a register needs a table that the IR shows or a line of a target file, and a
# function of the runtime's compiler whose address the image takes needs a line
# that names it as a target.  So a name gone stale is refused, unless another
# line still names the function: the first line's caller then loses it unseen.  The
# kernel's own functions whose addresses are taken are not held to that: the
# lines for its callers rest on reading them.
# Beside the deepest path the thread's stack holds the frame of the kernel's
# function that calls the entry, and what one interrupt saves there: handlers run
# on a stack of their own.
# On a core without a stack limit register the thread cannot use the lowest bytes
# of the stack: the kernel guards them, or the glue looks for a write to them.  The
# glue gives their count as a symbol.
# The board's reset is not followed: the thread makes it before an engine exists, from
# near the top of its stack, and nothing runs behind it.

require_relative "arm_code"
require_relative "xtensa_code"

module ThreadStack
  S = StackBound
  CALLER = "z_thread_entry"
  ENTRY = "engine_thread"
  RESET = "smlm_zephyr_reset_now"
  STACK = "_k_thread_stack_smlmicro"
  GUARD = "smlm_zephyr_stack_guard"

  # The reader of a core's code and the machine of its ELF, by the name of the core;
  # any other is an Arm core.
  CODES = { "esp32s3" => [XtensaCode, S::Elf::XTENSA] }.freeze

  module_function

  def targets(flow, function, indirect)
    return [] unless flow.register.intersect?(%i[call jump])

    indirect.targets(function) || []
  end

  # The functions that the one at start reaches, itself among them.
  def reached(start, flows, by_start, indirect)
    seen = Set[start]
    queue = [start]
    until queue.empty?
      at = queue.shift
      flow = flows.fetch(at)
      (flow.calls + flow.jumps + targets(flow, by_start.fetch(at), indirect)).each { queue << _1 if seen.add?(_1) }
    end
    seen
  end

  # The places that hold the address of each recorded function: by its symbol, or by
  # what the place holds, where that is no other symbol's.
  def taken(code)
    code.addresses.each_with_object({}) do |address, places|
      start = case address.symbol&.type
              when S::Elf::FUNC then address.symbol.value & ~1
              when S::Elf::SECTION, nil then address.value && (address.value & ~1)
              end
      (places[start] ||= []) << address.place if code.recorded.include?(start)
    end
  end

  # A finding for each function with a record whose address is taken outside the
  # dispatch tables and that no line of a target file names.
  def unnamed(code, by_start, indirect, declared)
    tables = indirect.dispatch_tables.map { _1.value...(_1.value + _1.size) }
    named = declared.values.flatten.to_set
    taken(code).filter_map do |start, places|
      name = by_start.fetch(start).name
      next if named.include?(name) || places.all? { |at| tables.any? { |table| table.cover?(at) } }

      S::Finding.new(rule: :undeclared_target, detail: "the address of #{name} is taken, but no line of a target file names it")
    end
  end

  # The unlikely part of a function that its compiler placed apart is entered by a
  # jump with the function's frame still held, which a jump here is taken to have
  # released.  One that it split off to inline the rest, named .part, is a function
  # that is called as any other.
  def parts(functions)
    functions.select { _1.name.match?(/\.cold\b/) }
             .map { S::Finding.new(rule: :part_of_a_function, detail: "#{_1.name} runs in the frame of another") }
  end

  # The findings, the bound and the stack's size.
  def check(options, elf_path, ir_paths)
    reader, machine = CODES.fetch(options.fetch(:mcpu), [ArmCode, S::Elf::ARM])
    elf = S::Elf.new(S.read(elf_path), code: options.fetch(:code), machine:)
    code = reader.new(options, elf_path, elf)
    functions = code.functions
    by_start = functions.to_h { [_1.start, _1] }
    # A firmware without a run format resets nothing, and has no such function.
    flows = code.flows.merge(functions.select { _1.name == RESET }.to_h { [_1.start, code.flows.fetch(_1.start).with(calls: [], jumps: [])] })
    declared = S.merged(options[:targets]) { S.targets(_1) }
    indirect = S::IndirectCalls.new(elf:, functions:, flows:, ir: S.merged(ir_paths) { S.ir_functions(_1) }, declared:, addresses: code.addresses)
    entry = elf.fetch_symbol(ENTRY).value & ~1
    seen = reached(entry, flows, by_start, indirect)
    within = flows.slice(*seen)
    # A computed goto stays in its function, as the same archive's bare-metal
    # check has shown.
    entered = functions.select { seen.include?(_1.start) }
    program = S::Program.new(functions: entered, frames: code.frames, flows: within, indirect:,
                             labels: within.select { |_, flow| flow.register.include?(:goto) }.keys.to_set)
    refused = program.findings + parts(entered) + unnamed(code, by_start, indirect, declared)
    return [refused, nil, nil] unless refused.empty?

    bound = code.frames.fetch(elf.fetch_symbol(CALLER).value & ~1) + program.depth(entry) + code.interrupted_bytes
    size = elf.fetch_symbol(STACK).size - (elf.symbol(GUARD)&.value || 0)
    findings = []
    findings << S::Finding.new(rule: :stack_below_bound, detail: "the engine thread's stack holds #{size} bytes, below its bound of #{bound}") if bound > size
    [findings, bound, size]
  end

  def main(argv)
    options, elf, ir = S.arguments(argv) do |o, given|
      o.on("--report FILE") { given[:report] = _1 }
      o.on("--rom IMAGE,BASE", Array) { given[:rom] = _1 }
    end
    findings, bound, size = check(options, elf, ir)
    unless findings.empty?
      warn findings.uniq.join("\n")
      return 1
    end
    File.write(options.fetch(:report), "engine thread's stack: bound #{bound} bytes, configured #{size}\n")
    puts File.read(options.fetch(:report))
    0
  rescue S::Error, KeyError, OptionParser::ParseError, SystemCallError => e
    warn "thread_stack: #{e.message}"
    2
  end
end

exit ThreadStack.main(ARGV) if $PROGRAM_NAME == __FILE__
