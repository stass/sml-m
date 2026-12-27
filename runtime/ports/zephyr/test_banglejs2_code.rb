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
end
