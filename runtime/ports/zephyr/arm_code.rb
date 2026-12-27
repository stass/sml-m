# frozen_string_literal: true

# SPDX-License-Identifier: BSD-2-Clause

require_relative "../arm-m/stack_bound"

module ThreadStack
  # The code of a linked firmware for an Arm core, for the bound of a thread's stack.
  # The runtime's compiler recorded the frames of its functions; those of what
  # Zephyr's compiler built are read from their code, the sum of all that it takes
  # from the stack, whichever way runs.
  class ArmCode
    S = StackBound
    T = S::Thumb

    # recorded is the starts of the functions that the runtime's compiler built.
    attr_reader :functions, :recorded, :frames, :flows, :addresses

    def initialize(options, elf_path, elf)
      @mcpu = options.fetch(:mcpu)
      @functions = elf.functions
      text = S.run(options.fetch(:objdump), "-d", "--no-show-raw-insn", "--mcpu=#{@mcpu}", elf_path)
      @frames = elf.frames
      @recorded = @frames.keys.to_set
      @flows = read(T.archive_functions(options), elf, S.instructions_by_function(S.instructions(text), @functions))
      @addresses = T.addresses(elf)
    end

    # One exception frame: a switch to another thread keeps the registers that it
    # saves elsewhere.
    def interrupted_bytes = T.exception_frame_bytes(@mcpu)

    private

    # The flow of every function, and in frames the frame of each that has no
    # record.
    def read(library, elf, by_function)
      locate = S.locator(functions)
      armv6m = T.armv6m?(@mcpu)
      reading = ->(f, derive) { T.reading(f, by_function.fetch(f.start, []), locate, derive:, armv6m:) }
      recorded, others = functions.partition { frames.key?(_1.start) }
      shared, compiled = others.partition { library.include?(_1.name) }
      readings = (recorded + compiled).to_h { [_1.start, reading.call(_1, false)] }
      compiled.each do |f|
        derived = reading.call(f, true)
        frames[f.start] = derived.derived_frame
        readings[f.start] = readings[f.start].with(findings: (readings[f.start].findings + derived.findings).uniq)
      end
      shared.each { readings[_1.start] = reading.call(_1, true) }
      veneers(T.regions(readings, shared.to_set(&:start), frames).transform_values(&:flow), elf)
    end

    # The flows with each jump that the linker put in to reach the loop, whose
    # last word is the address it goes to.
    def veneers(flows, elf)
      starts = functions.to_set(&:start)
      flows.merge(functions.select { _1.name.match?(/\A__\w+_veneer\z/) }.to_h do |veneer|
        to = elf.word_at(veneer.finish - 4) & ~1
        raise S::Error, "#{veneer.name} goes to 0x#{to.to_s(16)}, which is no function's start" unless starts.include?(to)

        [veneer.start, flows.fetch(veneer.start).with(jumps: [to], register: [], findings: [])]
      end)
    end
  end
end
