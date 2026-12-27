# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require "pty"
require "stringio"
require "tmpdir"
require_relative "banglejs2_rehearsal"

# The rehearsal's runner over a stand-in for the Dongle, which answers a letter with the
# lines of the start behind the step, and for the person.
class TestBanglejs2Rehearsal < Minitest::Test
  IDLE = { "begun" => 0, "now" => "-", "ended" => "-", "reasons" => 0, "waited" => 0, "fault" => "none", "held" => 0,
           "noted" => 0, "status" => 0, "source" => 0, "asked" => 0 }.freeze
  # A file that has the number 0x1234 alone.
  FILE = ":041FFC0034120000BB\n:00000001FF\n"
  # How a step ends on a Dongle that does as it should, by the case and its seed.
  BACK = { "reasons" => 2, "waited" => 4990 }.freeze
  GIVEN_UP = { "reasons" => 4, "waited" => 15_000 }.freeze
  FAULT = { "reasons" => 4, "fault" => "bus" }.freeze
  STATES = { "a" => { "asked" => 0, "source" => 0, "status" => 0 }, "b" => { "asked" => 1, "source" => 0, "status" => 0x10000 },
             "c" => { "asked" => 1, "source" => 1, "status" => 0x10001 } }.freeze

  def self.sound(name, seed, letter)
    case [name, seed]
    in "hangs", false then { "g" => { "reasons" => 2 }, "j" => BACK.merge("fault" => "other") }.fetch(letter, BACK)
    in ["hangs" | "button", true] then GIVEN_UP
    in "button", false then BACK.merge("held" => 1, "noted" => letter == "b" ? 1 : 0)
    in "flash", false then FAULT
    in "flash", true then { "a" => { "reasons" => 4, "lower" => 0 }, "b" => { "reasons" => 4, "lower" => 0xFFFFFFFF } }.fetch(letter, FAULT)
    in "clock", _
      state = STATES.fetch(letter)
      source = seed ? 0 : state["source"]
      state.merge("host" => 0, "advertising" => 0, "calibrations" => 2, "source_now" => source, "status_now" => 0x10000 | source)
    end
  end

  # The board, which starts the file that the person was last told to write.
  class Board
    attr_reader :opened

    def initialize(person, &behavior)
      @person, @behavior = person, behavior
      @opened = 0
    end

    def open_loader = (@opened += 1).positive?
    def close = nil
    def forget = @lines = [spelled(@state)]

    # The next line; nothing for a time once each was heard, and then the last again.
    def line(_seconds)
      start if @person.file != @file
      return TargetText.new(@lines.shift) unless @lines.empty?

      @lines = [spelled(@state)]
      nil
    end

    def ask(letter)
      ended = @behavior.call(@name, @seed, letter) or return @lines = []
      begun = @state["begun"] + 1
      @lines = [spelled(@state.merge("begun" => begun, "now" => letter))] if @name == "button"
      @state = @state.merge(IDLE, ended, "begun" => begun, @name == "clock" ? "now" : "ended" => letter)
      @lines = [*(@lines if @name == "button"), "a line of another sort", spelled(@state), spelled(@state)]
    end

    private

    def start
      @file = @person.file
      _, @name, seed = *@file.match(/rehearsal_([a-z]+?)(_seed)?\.hex/)
      @seed = !seed.nil?
      @state = IDLE.merge(@name == "flash" ? { "lower" => 0xFFFFFFFF, "upper" => 0xFFFFFFFF } : {})
      @lines = [spelled(@state), spelled(@state)]
    end

    def spelled(state)
      fields = state.map { |name, value| "#{name}=#{Banglejs2Rehearsal::HEXADECIMAL.include?(name) ? value.to_s(16) : value}" }
      "rehearsal case=#{@name} seed=#{@seed ? 1 : 0} file=1234 #{fields.join(' ')}"
    end
  end

  class Hand
    attr_reader :file, :told, :waits

    def initialize(looks)
      @looks, @told, @waits = looks, [], []
    end

    def tell(text) = @told << text
    def saw?(_text) = @looks

    def wait(text)
      @waits << text
      @file = text[/\S+\.hex/] || @file
    end
  end

  # Runs the files over a board of that behavior; the verdict, the record and the hand.
  def rehearse(files: Banglejs2Rehearsal::FILES, looks: true, &behavior)
    behavior ||= self.class.method(:sound)
    Dir.mktmpdir do |directory|
      files.each { File.binwrite(_1.path(directory), FILE) }
      record = StringIO.new
      person = Hand.new(looks)
      board = Board.new(person, &behavior)
      seen = Banglejs2Rehearsal::Run.new(directory:, record:, board:, person:).all(files)
      [seen, record.string, person, board]
    end
  end

  def files(name, seed) = Banglejs2Rehearsal::FILES.select { _1.name == name && _1.seed == seed }

  def test_every_step_of_a_sound_board_is_seen
    seen, record, person, board = rehearse
    assert seen, record
    refute_match(/differs|not shown/, record)
    assert_equal 27, record.scan(/^\S+ step \w: seen$/).size
    assert_equal 1, person.told.count { _1.start_with?("Press RESET") }
    assert_equal 7, board.opened
    assert_equal 3, person.waits.count { _1.include?("Let go of SW1") }
  end

  # The board does in each case what its seed does, and in each seed what the case does.
  def test_a_fault_is_told_from_the_sound_case
    Banglejs2Rehearsal::FILES.each do |file|
      seen, record = rehearse(files: [file]) { |name, seed, letter| self.class.sound(name, !seed, letter) }
      refute seen, "#{file.title} takes the other's lines:\n#{record}"
    end
  end

  def test_a_page_that_changed_is_no_refusal
    seen, record = rehearse(files: files("flash", false)) { |*| FAULT.merge("lower" => 0) }
    refute seen
    assert_match(/step a: differs: both pages are as they were/, record)
  end

  def test_a_hang_that_came_back_early_differs
    _, record = rehearse(files: files("hangs", false)) { |*| BACK.merge("waited" => 900) }
    assert_match(/step a: differs: within its period after the last feed/, record)
  end

  def test_silence_is_not_shown_and_nobody_looking_is_said
    seen, record = rehearse(files: files("hangs", true)) { |*| nil }
    refute seen
    assert_match(/step e: not shown: no line came/, record)
    seen, record = rehearse(files: files("clock", false), looks: nil)
    refute seen
    assert_match(/nobody looked/, record)
  end

  # A crystal that did not start, a clock that nobody started where one was asked for,
  # and one that was started where the watchdog alone was to keep it.
  def test_a_state_that_the_registers_do_not_say_differs
    { "a" => { "asked" => 1 }, "b" => { "asked" => 0 }, "c" => { "status" => 0 } }.each do |wrong, registers|
      _, record = rehearse(files: files("clock", false)) do |name, seed, letter|
        self.class.sound(name, seed, letter).merge(letter == wrong ? registers : {})
      end
      assert_equal [wrong], record.scan(/step (\w): differs: the state is the one asked for$/).flatten
    end
  end

  def test_a_claim_that_told_the_program_nothing_differs
    _, record = rehearse(files: files("button", false)) { |*| BACK.merge("held" => 1) }
    assert_equal ["b"], record.scan(/step (\w): differs: the program was told of the press$/).flatten
  end

  def test_an_older_file_is_not_judged
    older = Banglejs2Rehearsal::FILES.first(1)
    Dir.mktmpdir do |directory|
      File.binwrite(older[0].path(directory), ":041FFC0035120000BA\n:00000001FF\n")
      record = StringIO.new
      person = Hand.new(true)
      board = Board.new(person) { |*given| self.class.sound(*given) }
      refute Banglejs2Rehearsal::Run.new(directory:, record:, board:, person:).all(older)
      refute_match(/: seen/, record.string)
    end
  end

  # The board under test is the one new port; a second one that comes before it spoke
  # leaves both alone, and one that comes later is no Dongle.
  def test_no_port_of_another_board_is_opened
    Dir.mktmpdir do |directory|
      dongle, later = %w[port.2 port.1].map { File.join(directory, _1) }
      with_a_port(dongle) do |device|
        board = Banglejs2Rehearsal::Dongle.new([], glob: "#{directory}/port.*")
        File.write(later, "")
        device.write("rehearsal case=hangs\n")
        assert_nil board.line(0.6)
        refute board.open_loader
        File.delete(later)
        assert_equal "rehearsal case=hangs", board.line(5).escaped
        File.write(later, "")
        device.write("rehearsal case=flash\n")
        assert_equal "rehearsal case=flash", board.line(5).escaped
        board.close
        File.delete(dongle)
        assert_nil board.line(0.6)
        refute board.open_loader
        assert_empty File.read(later)
      end
    end
  end

  def with_a_port(path)
    PTY.open do |device, terminal|
      File.symlink(terminal.path, path)
      yield device
    end
  end

  def test_only_whole_lines_of_the_firmware_are_read
    assert_nil Banglejs2Rehearsal.fields("rehearsal")
    assert_nil Banglejs2Rehearsal.fields("rehearsal case=hangs seed=x")
    assert_nil Banglejs2Rehearsal.fields('rehearsal case=hangs\x1B[2J')
    assert_equal({ "case" => "clock", "reasons" => 0x10002, "host" => -1 },
                 Banglejs2Rehearsal.fields("rehearsal case=clock reasons=10002 host=-1"))
  end
end
