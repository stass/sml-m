# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "cut_account"

# Which operation the next cut falls into, and when the cutting board is to cut. Both
# follow from the seed, the account and what the cuts before did, so a run is repeated
# as far as the boards repeat themselves.
module CutPlan
  LEAD_US = 50_000 # from the mark of an operation to its beginning (cut/wire.h)
  EDGE_US = 300

  # The longest fall to 1.0 V that an order can still go out early enough for.
  SLOWEST_US = LEAD_US - EDGE_US

  # The operations in turn: an erase, or a write of so many pages. In front of a write of
  # :kept one page is written beside it and left to end, which the cut has to leave alone.
  TURNS = [:erase, 1, 4, :kept, 16, :erase, 1, 4, :kept, 16].freeze

  # The chance parts of successive cuts cover any stretch evenly, wherever the run stops.
  GOLDEN = 0.6180339887498949

  # When to cut operations of one kind, in microseconds behind the mark of the lead.
  #
  # Power is gone for the flash somewhere between 2.0 V and 1.0 V, by its sheet, and the
  # supply falls that far only some milliseconds behind the order to cut. So the orders go
  # out early, spread over every time at which that stretch of the fall meets the operation.
  # Of writes, whose pages take less than the stretch, every other cut follows what the cuts did:
  # later behind one that left the old, earlier behind one that left the new, by a step that
  # halves as the direction turns, which keeps it where pages are left half written.
  class Times
    STEP_US = 50
    FIRST_STEP_US = 800

    def initialize(typical_us, follows:)
      @typical_us = typical_us
      @follows = follows
      @count = 0
      @edge = nil
      @step = FIRST_STEP_US
      @came = nil
    end

    attr_writer :typical_us

    # fall: the median times from the order to 2.0 V and to 1.0 V.
    def next(fall)
      @count += 1
      spread = (@count * GOLDEN) % 1
      earliest = LEAD_US - fall.last - EDGE_US
      latest = LEAD_US - fall.first + @typical_us + EDGE_US
      @edge ||= (earliest + latest) / 2
      @last_follows = @follows && @count.even?
      at = @last_follows ? @edge + (spread - 0.5) * STEP_US : earliest + spread * (latest - earliest)
      at.round.clamp(0, 0xff_ffff)
    end

    # left: :old, :new, :part or :between.
    def heard(left)
      return unless @last_follows && %i[old new].include?(left)

      @step = [@step / 2, STEP_US].max if @came && @came != left
      @came = left
      @edge += left == :old ? @step : -@step
    end
  end

  class Plan
    # What an erase and a write of a page take by the sheet, until the board has said it.
    ERASE_US = 45_000
    PAGE_US = 400

    def initialize(account, seed)
      @account = account
      @seed = seed
      @turn = -1
      @erases = Array.new(CutAccount::UNITS, 0)
      @times = Hash.new do |times, count|
        erases = count == :erase
        times[count] = Times.new(erases ? ERASE_US : count * PAGE_US, follows: !erases)
      end
    end

    # The next operation, and what has to end before it, uncut: [[operations], operation].
    # First of these is an erase of each unit whose pages may read as anything, in which no
    # change would be seen.
    def next
      @turn += 1
      count = TURNS[@turn % TURNS.size]
      tells = (0...CutAccount::UNITS).select { tells_a_cut?(_1) }
      before = (0...CutAccount::UNITS).select { loose?(_1) }.map { erase([_1]) }
      return [before, erase(tells)] if count == :erase && tells.any?

      kept = count == :kept ? 1 : 0
      count = 1 unless count.is_a?(Integer)
      unit, page = free_run(kept + count)
      unless unit
        before << erase(0...CutAccount::UNITS) if before.empty?
        unit = before.first.unit
        page = 0
      end
      before << write(unit, page, 1) if kept == 1
      [before, write(unit, page + kept, count)]
    end

    def times(operation) = @times[operation.kind == :erase ? :erase : operation.count]

    private

    # Of these units the one erased the least, so that they wear alike.
    def erase(units)
      unit = units.min_by { [@erases[_1], _1] }
      @erases[unit] += 1
      CutAccount::Operation.erase(unit)
    end

    # Whether what a cut erase leaves of a unit can be told from what stood there: something
    # is written there, and every page reads one way.
    def tells_a_cut?(unit)
      !loose?(unit) && !pages_of(unit).all?(&:writable?)
    end

    def loose?(unit) = pages_of(unit).any? { _1.kind == :loose }
    def pages_of(unit) = @account.pages[unit * CutAccount::PAGES, CutAccount::PAGES]

    def write(unit, page, count)
      @seed = (@seed + 1) & 0xffff_ffff
      CutAccount::Operation.write(unit, page, count, @seed)
    end

    # The first count pages in a row that an erase left and nothing has been written to.
    def free_run(count)
      CutAccount::UNITS.times do |unit|
        pages = pages_of(unit)
        (0..CutAccount::PAGES - count).each { |page| return [unit, page] if pages[page, count].all?(&:writable?) }
      end
      nil
    end
  end
end
