# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require "pty"
require_relative "serial_console"

# The console over a pseudo-terminal: stty sets the port that it is handed, and an
# opening that fails leaves none open. That a second opening is refused shows on a
# board's port alone, since not every system holds a pseudo-terminal to that.
class TestSerialConsole < Minitest::Test
  def with_terminal
    PTY.open do |board, terminal|
      path = terminal.path
      yield board, path
    end
  end

  def test_the_opened_port_is_raw
    with_terminal do |board, path|
      console = SerialConsole.open(path)
      board.write("a line\r\n\x03")
      heard = +""
      heard << console.read(1) until heard.size >= 9
      assert_equal "a line\r\n\x03", heard
      console.write("one\ntwo\n")
      assert_equal "one\ntwo\n", board.readpartial(64)
    ensure
      console&.close
    end
  end

  def test_a_failed_opening_closes_the_port
    with_terminal do |_board, path|
      handed = nil
      failing = lambda do |argv, _seconds, input:|
        handed = input
        ToolRun::Outcome.new(argv:, status: 1, timed_out: false, missing: false, output: "", truncated: false)
      end
      assert_raises(BoardRun::Refusal) { SerialConsole.open(path, tool: failing) }
      assert_predicate handed, :closed?
    end
  end
end
