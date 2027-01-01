#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require_relative "cut_power"

# The run of cuts over a rig of two boards that are played: the frames and lines of both
# firmwares, and a flash of bits whose operations a cut stops. Each fault of the flash or of
# the rig has to be told as what it is.
class CutPowerTest < Minitest::Test
  A = CutAccount
  BUILD = "0badcafe"

  # Both boards, as what stands behind the cutting board's console.
  class Boards
    attr_accessor :fault, :fall, :dies
    attr_reader :flash, :cuts

    PAGE = 400 # what operations take
    ERASE = 45_000

    def initialize(seed: 1)
      @random = Random.new(seed)
      @flash = Array.new(A::UNITS * A::PAGES) { @random.bytes(A::PAGE_BYTES) }
      @loose = {}
      @half = {} # what each page whose write was cut was to hold
      @untouched = [] # pages since an erase that ended
      @in = +"".b
      @out = +"".b
      @raw = 0
      @loaded = +"".b
      # What the supply takes to fall to 2.7, 2.0, 1.0 and 0.1 V, and to where the flash stops.
      @fall = [1500, 3000, 5000, 150_000]
      @dies = 3600
      @delay = nil
      @said = 0
      @cuts = 0
      @unit_in_front = 0x1234
    end

    def write(bytes)
      @in << bytes
      obey(@in.slice!(0, 32)) while @in.bytesize >= 32
    end

    def read(_seconds)
      @out.slice!(0..)
    end

    def obey(frame)
      return take_raw(frame) if @raw.positive?

      text = frame[0, 24].rstrip
      raise "a command without its check" unless frame[24..].hex == Zlib.crc32(frame[0, 24])

      numbers = text.split.drop(1).map(&:hex)
      case text[0]
      when "v" then own "* cut board 00000001 0"
      when "0" then off
      when "1" then on
      when "c" then @delay = numbers.first
      when "d"
        @raw = numbers.first
        @loaded = +"".b
      when "w", "e" then operate(text[0], numbers)
      when "t" then readings(numbers.first)
      when "p" then say "p #{look(numbers[0] * 16 + numbers[1]).unpack1('H*')}"
      when "g"
        @said = 0
        say "g 000000 00000001"
        say_ended
      end
    end

    def take_raw(frame)
      @loaded << frame
      say format("l %08x", Zlib.crc32(@loaded) ^ (@fault == :line ? 1 : 0)) if (@raw -= 1).zero?
    end

    def own(line) = @out << line << "\n"

    def say(line)
      @said += 1
      check = Zlib.crc32(line)
      line = line.sub(/.(?= )/) { _1 == "0" ? "1" : "0" } if @fault == :damaged && line.start_with?("t 05") && @cuts > 5
      @out << format("%s %08x\n", line, check)
    end

    def say_ended = say(format("ended %08x", @said))
    def off = own("* off 3")

    def on
      own "* on 3290"
      @out << "\0\n" # what the line read as before the Pico drove it
      say "hello #{BUILD} #{@fault == :no_cut ? 'other' : 'power'}" unless @fault == :dead && @cuts > 5
    end

    # A page of a unit whose erase was cut reads anew at every look.
    def look(place)
      return @flash[place] if !@loose[place / 16] || @flash[place] == @revived

      @flash[place].dup.tap { |page| page.setbyte(@random.rand(256), @random.rand(256)) }
    end

    def readings(count)
      return 9000.times { say "d 00 00 00000000" } if @fault == :endless

      first = nil
      @said = 0
      count.times do |i|
        now = @flash.each_index.map { Zlib.crc32(look(_1)) }
        now[@untouched.first] ^= 1 if @fault == :unsettled && i == 2 && @cuts > 20 && @untouched.any?
        if first
          now.each_index { |p| say format("d %02x %02x %08x", p / 16, p % 16, now[p]) if now[p] != first[p] }
        else
          first = now
          now.each_slice(16).with_index { |crcs, unit| say format("t %02x %s", unit, crcs.map { format("%08x", _1) }.join(" ")) }
        end
      end
      say format("o 140000 %08x", @unit_in_front)
      say "o 151000 00005678" unless @fault == :omits
      say_ended
    end

    def operate(kind, numbers)
      took = kind == "e" ? ERASE : PAGE * numbers[2]
      dies = @delay && @delay + @dies - CutPlan::LEAD_US
      done = dies ? (dies.to_f / took).clamp(0, 1) : 1
      if @fault != :ignored || @cuts < 10
        kind == "e" ? erase(numbers[0], done) : program(numbers[0] * 16 + numbers[1], done)
      end
      @out << "\x01\x02"
      if done == 1
        @out << "\x03"
        say format("%s %08x", right?(kind, numbers) ? "done" : "differs", took)
      else
        @out << "do" # the rest of the line died with the board
      end
      cut_line(done == 1 ? CutPlan::LEAD_US + took : nil) if @delay
      @delay = nil
    end

    def cut_line(ended)
      @cuts += 1
      @out << "\n"
      own "* cut #{[@delay, CutPlan::LEAD_US, ended || '-', *@fall.map { _1 + @delay }].join(' ')}"
      own "* off 3"
      damage
    end

    def damage
      return unless @cuts == 30

      case @fault
      when :spreads then @flash[@untouched.first] = "\0".b * 256
      when :beside then @unit_in_front = 1
      when :forges then @flash[@written] = A::Pages.page(99, 99)
      end
    end

    def right?(kind, numbers)
      return true if kind == "e"

      place = numbers[0] * 16 + numbers[1]
      @flash[place, numbers[2]].join == @loaded
    end

    def erase(unit, done)
      return if done.zero?

      @loose[unit] = done < 1
      @untouched -= (unit * 16...unit * 16 + 16).to_a
      @untouched += (unit * 16...unit * 16 + 16).to_a if done == 1
      16.times do |page|
        place = unit * 16 + page
        @flash[place] = done == 1 ? A::Pages::BLANK : @flash[place].bytes.map { _1 | @random.rand(256) }.pack("C*")
      end
      revive(unit) if @fault == :revives && done < 1
      (0...16).each { @half.delete(unit * 16 + _1) }
    end

    # A page of the unit that a cut write left torn holds all of that write.
    def revive(unit)
      place = (unit * 16...unit * 16 + 16).find { @half[_1] } or return
      @flash[place] = @revived = @half[place]
    end

    def program(place, done)
      @written = place
      wanted = @loaded.bytes
      @untouched -= (place...place + wanted.size / 256).to_a
      bytes = (wanted.size * done).to_i
      wanted.each_slice(256).with_index do |page, i|
        old = @flash[place + i].bytes
        @flash[place + i] = old.each_index.map { |b| i * 256 + b < bytes ? old[b] & page[b] : old[b] }.pack("C*")
        whole = page.pack("C*")
        @half[place + i] = whole if i * 256 < bytes && @flash[place + i] != whole
      end
    end
  end

  def run_on(boards, cuts, seed: 7)
    log = []
    ticks = 0.0
    rig = CutPower::Rig.new(boards, clock: -> { ticks += 0.01 })
    run = CutPower::Run.new(rig, log: log.method(:<<), say: ->(_) {}, seed:, build: BUILD)
    [run.call(cuts), log, run]
  end

  def with_fault(fault)
    boards = Boards.new
    boards.fault = fault
    run_on(boards, 60)
  end

  def test_a_memory_that_keeps_the_rules
    findings, log, run = run_on(Boards.new, 150)
    assert_empty findings
    assert_equal 150, log.count { _1.key?(:times) }
    left = log.filter_map { _1[:left] }.tally
    # Some cuts of every kind: in front of an operation, within it and behind it.
    assert_operator left.fetch(:part), :>, 45
    assert_operator left.fetch(:old), :>, 7
    assert_operator left.fetch(:new), :>, 7
    assert_empty run.unproved
    assert_match(/erase: \d+ cuts left a page half done, so fewer than 3 in \d+/, run.says.first)
  end

  def test_units_wear_alike
    log = run_on(Boards.new, 300)[1]
    erases = log.filter_map { _1[:uncut] || _1[:operation] }.select { _1[:kind] == :erase }.map { _1[:unit] }.tally
    assert_equal 16, erases.size
    assert_operator erases.values.max - erases.values.min, :<=, 3
  end

  def test_a_second_run_begins_where_the_first_one_left
    boards = Boards.new
    (1..4).each { |seed| assert_empty run_on(boards, 37, seed:).first }
  end

  # A flash that outlives every order writes what it was told to, and no cut met a write.
  def test_cuts_that_all_come_too_late_prove_nothing
    boards = Boards.new
    boards.dies = CutPlan::LEAD_US + 20_000
    findings, _, run = run_on(boards, 60)
    assert_empty findings
    assert_includes run.unproved, "write of 1"
    assert_includes run.unproved, CutPower::OVER_TORN
    _, err = capture_io { assert_equal 2, CutPower.no_breach(run) }
    assert_match(/nothing proved/, err)
  end

  def test_a_supply_that_falls_too_slowly_is_no_rig
    boards = Boards.new
    boards.fall = [20_000, 40_000, 60_000, 150_000]
    assert_match(/takes 60000 us to fall/, assert_raises(CutPower::Trouble) { run_on(boards, 10) }.message)
  end

  def test_an_answer_that_the_line_damaged_is_no_breach
    { damaged: /came damaged/, omits: /without every unit/, endless: /more than \d+ lines/ }.each do |fault, why|
      assert_match why, assert_raises(CutPower::Trouble) { with_fault(fault) }.message
    end
  end

  def test_what_is_under_way_is_written_down_before_the_cut
    _, log, = run_on(Boards.new, 20)
    log.each_cons(2) { |a, b| assert b.key?(:times) if a.key?(:cut) }
  end

  def test_a_change_elsewhere_is_not_confined
    findings, log, = with_fault(:spreads)
    assert_equal [:confined], findings.map(&:rule)
    assert_equal 256, log.last[:pages].size
  end

  def test_a_change_beside_the_range_is_not_confined
    assert_match(/\Aconfined: the unit at 0x140000/, with_fault(:beside).first.first.to_s)
  end

  def test_a_page_that_reads_two_ways_in_one_start
    findings = with_fault(:unsettled).first
    assert_equal [:confined], findings.map(&:rule)
  end

  def test_a_whole_page_that_nothing_wrote
    assert_includes with_fault(:forges).first.map(&:rule), :forged
  end

  def test_a_cut_erase_that_makes_a_torn_write_whole
    assert_equal [:revived], with_fault(:revives).first.map(&:rule)
  end

  def test_an_operation_that_ends_and_did_nothing
    assert_equal [:failed], with_fault(:ignored).first.map(&:rule).uniq
  end

  def test_a_start_that_follows_no_power_cut_ends_the_run
    assert_match(/no power cut/, assert_raises(CutPower::Trouble) { with_fault(:no_cut) }.message)
  end

  def test_a_pico_that_does_not_start_any_more
    assert_match(/on 3 starts/, assert_raises(CutPower::Trouble) { with_fault(:dead) }.message)
  end

  def test_a_byte_that_the_line_lost_is_no_breach
    assert_match(/did not reach the Pico/, assert_raises(CutPower::Trouble) { with_fault(:line) }.message)
  end

  # ---- the account alone ------------------------------------------------------

  def blank = Array.new(256, A::Pages::BLANK_CRC)

  # Pages are told apart by the CRC-32 of the whole of each.
  def test_no_two_pages_read_alike
    assert_equal 64, (1..4).flat_map { |seed| (0...16).map { crc(seed, _1) } }.uniq.size
    assert A::Pages.whole?(A::Pages.page(3, 4))
    refute A::Pages.whole?(A::Pages::BLANK)
  end

  # An account whose units were all erased, which reads so.
  def erased
    account = A::Account.new
    A::UNITS.times { account.ended(A::Operation.erase(_1)) }
    assert_empty account.judge([blank] * 3)
    account
  end

  def crc(seed, place) = Zlib.crc32(A::Pages.page(seed, place))

  def test_a_cut_write_settles_at_its_first_look
    account = erased
    account.cut(A::Operation.write(0, 1, 1, 5))
    seen = blank.dup.tap { _1[1] = 0x77 }
    assert_equal [1], account.unnamed([seen])
    assert_empty account.judge([seen] * 3, { 1 => "\0".b * 256 })
    assert_empty account.judge([seen])
    findings = account.judge([blank])
    assert_equal [[:settled, 1, 0x77]], findings.map { [_1.rule, _1.place, _1.wanted] }
  end

  def test_an_operation_on_the_unit_sets_a_torn_page_free
    account = erased
    account.cut(A::Operation.write(0, 1, 1, 5))
    account.judge([blank.dup.tap { _1[1] = 0x77 }], { 1 => "\0".b * 256 })
    account.ended(A::Operation.write(0, 2, 1, 6))
    assert_empty account.judge([blank.dup.tap { |r| r[1] = 0x78; r[2] = crc(6, 2) }], { 1 => "\0".b * 256 })
    assert_equal 1, account.moved
    account.ended(A::Operation.write(1, 0, 1, 7))
    later = blank.dup.tap { |r| r[1] = 0x79; r[2] = crc(6, 2); r[16] = crc(7, 16) }
    assert_equal [[:settled, 1]], account.judge([later], { 1 => "\0".b * 256 }).map { [_1.rule, _1.place] }
  end

  def test_a_cut_erase_may_read_as_anything_but_a_page_of_another
    account = erased
    account.ended(A::Operation.write(3, 0, 1, 8))
    account.cut(A::Operation.erase(3))
    old = blank.dup.tap { _1[48] = crc(8, 48) }
    assert_empty account.judge([old, blank, blank.dup.tap { _1[49] = 5 }], { 49 => "\0".b * 256 })
    other = A::Pages.page(9, 50)
    forged = blank.dup.tap { _1[50] = Zlib.crc32(other) }
    assert_equal [[:forged, 50]], account.judge([forged], { 50 => other }).map { [_1.rule, _1.place] }
  end

  # What was there before the test is nobody's operation: it may be a page of an earlier run.
  def test_what_the_test_finds_may_read_as_anything
    account = A::Account.new
    older = A::Pages.page(9, 50)
    assert_empty account.judge([blank, blank.dup.tap { _1[50] = Zlib.crc32(older) }], { 50 => older })
  end

  # An account of a unit whose erase was cut, with a page in it whose write was cut before
  # and read as 0x77.
  def erase_over_a_torn_write
    account = erased
    account.cut(A::Operation.write(0, 1, 1, 5))
    assert_empty account.judge([blank.dup.tap { _1[1] = 0x77 }], { 1 => "\0".b * 256 })
    account.cut(A::Operation.erase(0))
    account
  end

  def test_no_cut_erase_makes_a_torn_write_whole
    whole = blank.dup.tap { _1[1] = crc(5, 1) }
    torn = blank.dup.tap { _1[1] = 0x78 }
    zeros = "\0".b * 256
    # Seen in one reading of three, or only as the bytes were asked for.
    [[[torn, whole, torn], zeros], [[torn], A::Pages.page(5, 1)]].each do |readings, bytes|
      findings = erase_over_a_torn_write.judge(readings, { 1 => bytes })
      assert_equal [[:revived, 1, 0x77, crc(5, 1)]], findings.map(&:deconstruct)
    end
    account = erase_over_a_torn_write
    assert_empty account.judge([torn, blank], { 1 => zeros })
    account.cut(A::Operation.erase(0))
    assert_equal [:revived], account.judge([whole], { 1 => A::Pages.page(5, 1) }).map(&:rule)
  end

  # A page that the cut write never reached is no torn one: its erase proves nothing of them.
  def test_only_a_page_with_a_part_of_a_write_is_torn
    assert_predicate erase_over_a_torn_write.pages[1], :torn_before?
    account = erased
    account.cut(A::Operation.write(0, 1, 1, 5))
    account.judge([blank])
    account.cut(A::Operation.erase(0))
    refute_predicate account.pages[1], :torn_before?
    assert_equal [:revived], account.judge([blank.dup.tap { _1[1] = crc(5, 1) }]).map(&:rule)
  end

  # The write may have been whole when the erase began.
  def test_a_cut_erase_may_leave_what_a_cut_write_left_whole
    account = erased
    whole = blank.dup.tap { _1[1] = crc(5, 1) }
    account.cut(A::Operation.write(0, 1, 1, 5))
    assert_empty account.judge([whole])
    account.cut(A::Operation.erase(0))
    assert_empty account.judge([whole, blank])
    unread = erased
    unread.cut(A::Operation.write(0, 1, 1, 5))
    unread.cut(A::Operation.erase(0))
    assert_empty unread.judge([whole], { 1 => A::Pages.page(5, 1) })
  end

  # A page with a torn write that no start read behind a later write into its unit may
  # have been made whole by that one.
  def test_a_later_write_may_have_made_a_torn_one_whole
    account = erased
    account.cut(A::Operation.write(0, 1, 1, 5))
    account.judge([blank.dup.tap { _1[1] = 0x77 }], { 1 => "\0".b * 256 })
    account.ended(A::Operation.write(0, 2, 1, 6))
    account.cut(A::Operation.erase(0))
    assert_empty account.judge([blank.dup.tap { _1[1] = crc(5, 1) }], { 1 => A::Pages.page(5, 1) })
  end

  # In a unit that may read as anything no change is seen, so no cut meets the range with one.
  def test_no_unit_is_loose_at_a_cut
    log = run_on(Boards.new, 200)[1]
    account = Array.new(A::UNITS, true)
    log.each do |line|
      account[line[:uncut][:unit]] = false if line.dig(:uncut, :kind) == :erase
      next unless line.key?(:cut)

      refute_includes account, true, "cut #{line[:cut]}"
      account[line[:operation][:unit]] = true if line[:operation][:kind] == :erase
    end
  end

  # A flash that lost its state can read as one that is ready.
  def test_an_end_on_a_dying_supply_has_no_length
    times = CutPower::Times.read(%w[5000 50000 52000 48000 51000 53000 90000])
    assert_nil times.length
    assert_equal 2000, times.with(v20: 52_500).length
    assert_nil times.with(ended: nil).length
  end
end
