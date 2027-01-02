# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Host cases of the check of a board's rows through the loader (rp2040_rows.rb): over a
# flash that is a string, with the commands that smlm's own code makes, by the program
# rows_board that the first argument names.

require "minitest/autorun"
require_relative "rp2040_rows"

class TestRp2040Rows < Minitest::Test
  PROGRAM = File.expand_path(ARGV.fetch(0))
  PLACES = Rp2040Rows::Places.new(slot: 0x1010_0000, store: 0x1014_1000, rows: 0x1015_1000, units: 173, unit_bytes: 4096,
                                          page_bytes: 256)
  FROM = 0x1000_0000

  # The board in its loader behind a run of the firmware, and picotool over its flash.
  class Board < Rp2040Rows::Run
    attr_reader :flash, :sent, :logs
    attr_accessor :spoils

    def initialize(**rest)
      super(rows_board: PROGRAM, places: PLACES, check: ->(_) {}, **rest, elf: "none.elf", logs: Dir.mktmpdir("rows"),
            config: Rp2040::Config.new(picotool: "picotool"), tool: method(:picotool))
      @seen = Data.define(:bus, :address).new(bus: 2, address: 7)
      @flash = "\0".b * (Rp2040Rows::FLASH_END - FROM)
      @sent = []
      PLACES.units.times { |unit| put(unit, Rp2040Rows.numbered(unit, PLACES)) }
    end

    def done = FileUtils.remove_entry(@logs)
    def put(unit, bytes) = @flash[PLACES.rows - FROM + (unit * 4096), bytes.bytesize] = bytes

    # What stands beside the range, and what is wrong behind it all.
    public :beside, :looked_at

    private

    def one_board = @seen

    def picotool(argv, _seconds, inherit:)
      @sent << argv[1..]
      from, to = argv[3, 2].map { Integer(_1, 16) - FROM }
      raise "another device" unless inherit.empty? && argv[-4..] == %w[--bus 2 --address 7]

      case argv[1]
      when "save" then File.binwrite(argv[5], @flash[from...to])
      when "erase" then @flash[from...to] = "\xFF".b * (to - from)
      else raise "a command that changes the board: #{argv}"
      end
      @spoils&.call(argv)
      ToolRun::Outcome.new(argv:, status: 0, timed_out: false, missing: false, output: "".b, truncated: false)
    end
  end

  def setup = @board = Board.new
  def teardown = @board.done

  def check
    wrong = nil
    @said, = capture_io { wrong = Rp2040Rows.pages_check(@board) }
    wrong
  end

  def test_the_numbered_range
    assert_nil check
    assert_match(/\Athe whole range, 708608 bytes, .*\nunit 172 erased .*\nunit 171 erased .*\n\z/, @said)
    assert_equal(%w[0x10151000 0x101fe000], @board.sent.first[2, 2])
    assert_equal([%w[0x101fd000 0x101fe000], %w[0x101fc000 0x101fd000]], @board.sent.select { _1[0] == "erase" }.map { _1[2, 2] })
    assert_equal "\0".b * 8192, @board.flash[-8192..]
  end

  def test_a_changed_byte
    @board.put(90, "\1".b)
    assert_equal "unit 90 does not hold what the firmware wrote", check
    assert_equal 1, Dir.glob(File.join(@board.logs, "*-range.bin")).size
  end

  def test_an_erase_that_takes_more
    @board.spoils = ->(argv) { @board.put(170, "\xFF".b * 4096) if argv[1] == "erase" }
    assert_equal "an erase changed another unit", check
  end

  def test_a_short_read
    @board.spoils = ->(argv) { File.truncate(argv[5], 4096 * 80) if argv[1] == "save" }
    assert_equal "the range was not read whole", check
  end

  # What rows_board says of a range whose first units are full.
  def self.lines_of(units)
    rows = Array.new(Rp2040Rows.rows_in(units * 15)) { |n| "1,#{n},0,#{n},#{n % 240 == 15 ? 45_000 : 400}" }
    ["table board pauses number held_us", *rows, "passed over 0"]
  end

  def test_the_numbered_rows
    assert_equal [1, 3, 7, 15, 31], (1..5).map { Rp2040Rows.rows_in(_1) }
    assert_equal 41_471, Rp2040Rows.rows_in(173 * 15)
    assert_nil Rp2040Rows.numbered_rows(self.class.lines_of(173), 173)
    assert_equal "41231 rows, not 41471", Rp2040Rows.numbered_rows(self.class.lines_of(172), 173)
    assert_equal 'row 7 reads [1, 7, 1, 7, 400]', Rp2040Rows.numbered_rows(self.class.lines_of(3).tap { _1[8] = "1,7,1,7,400" }, 3)
    assert_match(/\Athe range says/, Rp2040Rows.numbered_rows(self.class.lines_of(3).tap { _1[-1] = "passed over 1" }, 3))
  end

  # The rows of the units that a clear left, each time as many as are not erased.
  def test_the_rows_behind_a_cut_clear
    said = []
    @board.define_singleton_method(:rows_of) do |bytes, name|
      said << name
      TestRp2040Rows.lines_of(bytes.scan(/.{4096}/mn).count { _1 != "\xFF".b * 4096 })
    end
    wrong = nil
    text, = capture_io { wrong = Rp2040Rows.rows_check(@board) }
    assert_nil wrong
    assert_equal %w[full cleared], said
    assert_match(/^41471 rows, each in its place$/, text)
    assert_match(/^173 erases: 45000 us the shortest, 45000 the median, 45000 the longest$/, text)
  end

  def test_an_empty_range_has_no_rows
    assert_equal ["passed over 0"], @board.rows_of("\xFF".b * (173 * 4096), "empty")
    assert_nil @board.rows_of("\xFF".b * 4096, "short")
  end

  # A board whose firmware, and then whose check, changes a byte at those addresses.
  def beside_behind(firmware: nil, check: nil, **rest)
    change = ->(board, at) { board.flash.setbyte(at - FROM, 1) if at }
    board = Board.new(check: ->(run) { change.call(run, check) && nil }, **rest)
    before = board.beside
    change.call(board, firmware)
    board.looked_at(before)
  ensure
    board.done
  end

  def test_the_flash_beside_the_range
    assert_nil beside_behind
    assert_equal "the firmware has changed the flash at slot", beside_behind(firmware: 0x1010_0000, writes_store: true)
    assert_equal "the firmware has changed the flash at store", beside_behind(firmware: 0x1015_0FFF)
    assert_nil beside_behind(firmware: 0x1014_1000, writes_store: true)
    assert_equal "the firmware has changed the flash at last", beside_behind(firmware: 0x101F_E000, writes_store: true)
    assert_match(/\Athe loader's commands have changed/, beside_behind(check: 0x1014_1000, writes_store: true))
  end

  def test_the_header_is_read
    text = "#define\tSMLM_SLOT_RP2040_HEADER_ADDRESS\t\t0x10100000\n" \
           "#define\tSMLM_SLOT_RP2040_STORE_ADDRESS\t\t0x10141000\n#define\tSMLM_SLOT_RP2040_ROWS_ADDRESS\t\t0x10151000\n" \
           "#define\tSMLM_SLOT_RP2040_ROWS_UNITS\t\t0xAD\n#define\tSMLM_SLOT_RP2040_ERASE_BYTES\t\t0x1000\n#define\tSMLM_SLOT_RP2040_WRITE_BYTES\t\t0x100\n"
    assert_equal PLACES, Rp2040Rows::Places.read(text)
  end
end
