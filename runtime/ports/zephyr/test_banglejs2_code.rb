# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require_relative "banglejs2_rehearsal"

# What the check of a linked firmware makes of single functions, as a disassembler
# writes them: those that no firmware has, and that the check has to refuse.
class TestBanglejs2Code < Minitest::Test
  # The writer of the rehearsal's flash case, for the address of a page and the place
  # that it is given to: the controller's register, or the page itself.
  def self.writer(name, page, place)
    <<~TEXT
      00002860 <#{name}>:
          2860:      \tmovw\tr3, #0xe000
          2864:      \tmovt\tr3, #0x4001
          2868:      \tmovs\tr2, #0x1
          286a:      \tstr.w\tr2, [r3, #0x504]
          286e:      \t#{page}
          2872:      \tmovs\tr1, #0x0
          2874:      \t#{place}
          2878:      \tbx\tlr
    TEXT
  end

  def refusals(text, rules)
    instructions = Banglejs2Code.instructions(text)
    constants = Banglejs2Code::Constants.new(instructions, {})
    instructions.each_value.flat_map do |instruction|
      state = constants.before(instruction.address)
      reached = constants.reached(instruction, state)
      admitted = rules.admitted[instruction.function]
      Banglejs2Code.access_findings(instruction, reached, rules) +
        Banglejs2Code.writer_findings(instruction, state, constants, reached, admitted)
    end
  end

  def flash(page, place, name: "smlm_rehearsal_erase_upper")
    refusals(self.class.writer(name, page, place), Banglejs2Rehearsal.firmware_rules("flash"))
  end

  # The first stage of the watch's firmware on the Dongle reads one register of the
  # controller, no other does, and no first stage writes one.
  def test_one_first_stage_reads_whether_the_cache_is_on
    access = lambda do |instruction|
      <<~TEXT
        00001124 <note_cache>:
            1124:      \tmovw\tr3, #0xe000
            1128:      \tmovt\tr3, #0x4001
            112c:      \t#{instruction}
            1130:      \tbx\tlr
      TEXT
    end
    found = ->(name, instruction) { refusals(access.call(instruction), Banglejs2Rehearsal.first_stage_rules(name)).join }
    assert_empty found.call("loads", "ldr.w\tr2, [r3, #0x540]")
    assert_match(/flash controller at 4001E504/, found.call("loads", "ldr.w\tr2, [r3, #0x504]"))
    assert_match(/a write to the flash controller at 4001E540/, found.call("loads", "str.w\tr2, [r3, #0x540]"))
    assert_match(/flash controller at 4001E540/, found.call("hangs", "ldr.w\tr2, [r3, #0x540]"))
  end

  def test_the_writer_has_its_own_page_alone
    erase = "str.w\tr2, [r3, #0x508]"
    assert_empty flash("mov.w\tr2, #0xc0000", erase)
    assert_match(/an erase of another page than its own/, flash("mov.w\tr2, #0xe0000", erase).join)
    assert_match(/an erase of another page than its own/, flash("mov.w\tr2, #0x60000", erase).join)
    assert_match(/an erase of another page than its own/, flash("ldr.w\tr2, [r0]", erase).join)
    assert_empty flash("mov.w\tr2, #0xc0000", "str\tr1, [r2]", name: "smlm_rehearsal_write_upper")
    assert_match(/a store at 000E0000/, flash("mov.w\tr2, #0xe0000", "str\tr1, [r2]").join)
    assert_match(/a store at 10001200/, flash("movw\tr2, #0x1200\n    2870:      \tmovt\tr2, #0x1000", "str\tr1, [r2]").join)
    assert_match(/a store whose address is not read/, flash("ldr.w\tr2, [r0]", "str\tr1, [r2]").join)
    assert_match(/a write to the flash controller at 4001E514/, flash("movs\tr2, #0x1", "str.w\tr2, [r3, #0x514]").join)
  end

  # The walk over the constants, with a count of the states that it joined.
  class CountedConstants < Banglejs2Code::Constants
    attr_reader :joins

    private

    def join(known, state)
      @joins = (@joins || 0) + 1
      super
    end
  end

  # An interpreter's shape: cases that each leave a value of their own behind and jump by
  # a table, of which any case is reached.
  def test_jumps_by_table_bring_every_value_to_every_case_at_a_bounded_cost
    cases = 100
    lines = Array.new(cases) do |index|
      at = 0x2000 + (12 * index)
      ["movs\tr#{index % 8}, ##{index % 16}", "adds\tr0, r0, #0x0", "ldr.w\tpc, [r9, r10, lsl #2]"].each_with_index.map do |line, step|
        format("    %x:      \t%s\n", at + (4 * step), line)
      end
    end
    instructions = Banglejs2Code.instructions("00002000 <steps>:\n#{lines.join}")
    constants = CountedConstants.new(instructions, {})
    # The cases that write one register leave one of two values in it.
    assert_equal [1, 9], constants.before(0x2000)["r1"].sort
    assert_equal [7, 15], constants.before(0x2000 + (12 * 50))["r7"].sort
    assert_operator constants.joins, :<, 20 * instructions.size
  end

  # Each case leaves another value in the register in which the last one forms an address:
  # more than are followed, of which the address's own first half is one all the same.
  def test_an_address_is_found_among_more_values_than_are_followed
    jump = "ldr.w\tpc, [r9, r10, lsl #2]"
    cases = Array.new(100) { |index| ["movs\tr3, ##{index}", jump] } + [["movw\tr3, #0x0", "movt\tr3, #0x4001", jump]]
    text = cases.flatten.each_with_index.map { |line, index| format("    %x:      \t%s\n", 0x2000 + (4 * index), line) }.join
    instructions = Banglejs2Code.instructions("00002000 <steps>:\n#{text}")
    constants = Banglejs2Code::Constants.new(instructions, {})
    formed = instructions.each_value.find { _1.name == "movt" }
    assert_includes constants.written(formed, constants.before(formed.address)).last, 0x40010000
  end

  # The first instruction's value, an address of the controller's, behind which the
  # lines come.
  def stage?(*lines)
    text = lines.each_with_index.map { |line, index| format("    %x:      \t%s\n", 0x2002 + (2 * index), line) }.join
    instructions = Banglejs2Code.instructions("00002000 <some>:\n    2000:      \tldr\tr0, [pc, #0x10]\n#{text}")
    constants = Banglejs2Code::Constants.new(instructions, { 0x2014 => 0x4001E504 })
    Banglejs2Code.stage_of_a_sum?(instructions, constants, instructions[0x2000])
  end

  def test_a_step_of_a_sum_is_none_that_is_used_or_handed_on
    assert stage?("add.w\tr0, r0, #0x1f8")
    assert stage?("movs\tr1, #0x2", "adds\tr0, #0x8")
    refute stage?("str\tr1, [r0]", "adds\tr0, #0x4")
    refute stage?("pop\t{r4, pc}", "adds\tr0, #0x4")
    refute stage?("ldm.w\tsp!, {r4, pc}", "adds\tr0, #0x4")
    refute stage?("bl\t0x3000 <other>", "adds\tr0, #0x4")
    refute stage?("bx\tlr", "adds\tr0, #0x4")
    refute stage?("add.w\tr1, r0, #0x4")
    refute stage?("add\tr0, r1")
    refute stage?("movs\tr1, #0x2")
  end

  # Halves of two instructions can read as an address together. A word of data behind
  # an instruction of two bytes is one, and one behind an instruction of four.
  def test_an_address_is_data_and_no_halves_of_instructions
    instructions = Banglejs2Code.instructions(<<~TEXT)
      00002860 <field>:
          2860:      \tnop
          2862:      \tubfx\tr0, r0, #0x0, #0x8
          2866:      \tands\tr1, r0
          2868:      \tnop
          286a:      \tbx\tlr
          286c:      \t.word\t0x40010600
          2870:      \tb.w\t0x2860
          2874:      \t.word\t0x4001e504
    TEXT
    words = { 0x2860 => 0xF3C0BF00, 0x2864 => 0x40010007, 0x2868 => 0x4770BF00, 0x286C => 0x40010600,
              0x2870 => 0xBFF6F7FF, 0x2874 => 0x4001E504 }
    assert_equal ["the address of the watchdog stands at 0000286C", "the address of the flash controller stands at 00002874"],
                 Banglejs2Code.kept_findings(nil, instructions, words, {})
  end
end
