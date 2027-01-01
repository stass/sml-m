# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "zlib"

# What a flash has to hold whose power was cut in the midst of operations: the account that
# the computer keeps, off the board, of each operation before it begins and when it has
# ended, and the judgment of what every start then reads.
#
# The rules are those for a memory that keeps values without power:
#
#   confined   nothing has changed but what the operation was on;
#   settled    a page reads the same at every look, until the next operation on its unit;
#   forged     no page reads whole but as the one that stood there or the one being written;
#   revived    what a cut write was to leave on a page that then read otherwise, no erase
#              that was cut makes whole. A later write into the unit may.
#
# A unit whose erase was cut is held to the last two alone, and to the first outside it. Beside
# them stands "failed": an operation that ended, on pages that no cut had touched since
# their erase, and did not do what it said, by its own comparison or by the next reading.
module CutAccount
  UNITS = 16
  PAGES = 16
  PAGE_BYTES = 256

  # The pages that the test writes: a CRC-32, by which a page says that it is whole, and
  # what it is of: the seed, and a run of pseudo-random words that follows from the seed and
  # the place. It stands in front: behind what it is of, it would give every page the same
  # CRC-32 as a whole, and the readings tell pages apart by that.
  module Pages
    WORDS = PAGE_BYTES / 4
    BLANK = ("\xff".b * PAGE_BYTES).freeze
    BLANK_CRC = Zlib.crc32(BLANK)

    module_function

    def page(seed, place)
      x = (seed * 2_654_435_761 + place) & 0xffff_ffff
      x = 1 if x.zero?
      words = [seed] + Array.new(WORDS - 2) do
        x ^= (x << 13) & 0xffff_ffff
        x ^= x >> 17
        x ^= (x << 5) & 0xffff_ffff
      end
      bytes = words.pack("V*")
      [Zlib.crc32(bytes)].pack("V") + bytes
    end

    def whole?(bytes) = bytes.bytesize == PAGE_BYTES && Zlib.crc32(bytes[4..]) == bytes.unpack1("V")
  end

  # kind: :write of count pages from page on, or :erase of the unit.
  Operation = Data.define(:kind, :unit, :page, :count, :seed) do
    def self.erase(unit) = new(kind: :erase, unit:, page: 0, count: PAGES, seed: nil)
    def self.write(unit, page, count, seed) = new(kind: :write, unit:, page:, count:, seed:)
    def places = Array.new(count) { unit * PAGES + page + _1 }
    def intended(place) = kind == :erase ? Pages::BLANK : Pages.page(seed, place)
  end

  # rule: one of the above; place: the page's number in the range, or a name of what lies
  # outside it; wanted and got: the CRC-32 of what it had to read as and of what it did.
  Finding = Data.define(:rule, :place, :wanted, :got) do
    def to_s
      where = place.is_a?(Integer) ? format("unit %d page %d", *place.divmod(PAGES)) : place
      format("%s: %s reads %s, wanted %s", rule, where, text(got), text(wanted))
    end

    def text(crc) = crc.nil? ? "nothing known" : format("%08x", crc)
  end

  # What the account knows of a page.
  #   kind   :holds    an operation that ended left it so, and it reads as crc;
  #          :cut      a write of it was cut: what it reads as first, it reads as from then
  #                    on;
  #          :loose    the erase of its unit was cut, or the test found it so, whose last
  #                    operation nobody here knows: it may read as anything.
  #   crc    what it has to read as, nil where nothing says so yet;
  #   before what stood there when the operation that was cut began, nil where that is not
  #          known, and then no whole page there can be called forged;
  #   intended what that operation was to leave;
  #   fresh  nothing has read the page since the operation that ended on it;
  #   stirred  what a page whose write was cut read as until another operation on its unit;
  #   lost   what a cut write was to leave on a loose page that read otherwise in front of
  #          the erase.
  Page = Data.define(:kind, :crc, :before, :intended, :fresh, :stirred, :lost) do
    def initialize(crc: nil, before: nil, intended: nil, fresh: false, stirred: nil, lost: nil, **rest) = super
    def self.holds(crc) = new(kind: :holds, crc:, fresh: true)
    def self.cut(before, intended) = new(kind: :cut, before:, intended:)
    def self.loose(before, lost: nil) = new(kind: :loose, before:, intended: Pages::BLANK_CRC, lost:)
    def admitted = [before, intended, Pages::BLANK_CRC].compact
    def writable? = kind == :holds && crc == Pages::BLANK_CRC

    # Whether the erase of a loose page met a part of a write, and not a page that the cut
    # of its write had left erased.
    def torn_before? = !lost.nil? && before != Pages::BLANK_CRC

    # The page behind a cut erase of its unit. Where nothing has read it since a write that
    # was cut, or since the next operation on the unit, what the erase met is not known.
    def erase_cut
      return self if kind == :loose

      Page.loose(crc, lost: (intended if kind == :cut && crc && crc != intended))
    end
  end

  class Account
    attr_reader :pages

    # The pages whose write was cut and that read otherwise behind a later operation on
    # their unit. The rules allow it, and an engine that goes on in such a unit would not.
    attr_reader :moved

    def initialize
      @moved = 0
      @pages = Array.new(UNITS * PAGES) { Page.loose(nil) }
      @rest = {}
    end

    # An operation that the board said had ended. differs: its own comparison failed.
    # The findings are a failure on pages that no cut had touched.
    def ended(operation, differs: false)
      clean = operation.kind == :erase || operation.places.all? { @pages[_1].writable? }
      return cut(operation) || [Finding.new(rule: :failed, place: operation.places.first, wanted: nil, got: nil)] if differs && clean
      return cut(operation) || [] if differs

      disturb(operation)
      operation.places.each { @pages[_1] = Page.holds(Zlib.crc32(operation.intended(_1))) }
      []
    end

    # An operation that began, or may have, and did not say that it had ended.
    def cut(operation)
      stood = operation.places.to_h { |place| [place, @pages[place]] }
      disturb(operation)
      stood.each do |place, page|
        @pages[place] = if operation.kind == :erase
                          page.erase_cut
                        else
                          Page.cut(page.crc || page.before, Zlib.crc32(operation.intended(place)))
                        end
      end
      nil
    end

    # The places whose bytes a judgment needs: those that read as nothing that the account
    # can name, in any of a start's readings, an array of arrays of CRC-32.
    def unnamed(readings)
      @pages.each_index.select do |place|
        page = @pages[place]
        page.before && readings.any? { |r| r[place] != page.crc && !page.admitted.include?(r[place]) }
      end
    end

    # The findings of a start's readings. bytes: those of unnamed's places, as read.
    def judge(readings, bytes = {})
      @pages.each_index.flat_map { |place| judge_page(place, readings.map { _1[place] }, bytes[place]) }
    end

    # The same of what lies outside the range, a hash of names to what was read: none of
    # it changes.
    def judge_rest(rest)
      rest.filter_map do |name, value|
        known = @rest[name] ||= value
        Finding.new(rule: :confined, place: name, wanted: known, got: value) unless known == value
      end
    end

    private

    # An operation on a unit sets free what its pages read as whose write was cut.
    def disturb(operation)
      (0...PAGES).each do |page|
        place = operation.unit * PAGES + page
        known = @pages[place]
        @pages[place] = known.with(crc: nil, before: known.crc || known.before, stirred: known.crc || known.stirred) if known.kind == :cut
      end
    end

    def judge_page(place, read, bytes)
      page = @pages[place]
      findings = made_whole(place, page, read, bytes)
      return findings if page.kind == :loose

      wanted = page.crc || read.first
      rule = if page.fresh then :failed
             else page.kind == :holds ? :confined : :settled
             end
      @moved += 1 if page.stirred && page.stirred != wanted
      @pages[place] = page.with(crc: wanted, fresh: false, stirred: nil)
      other = read.find { _1 != wanted }
      other ? findings + [Finding.new(rule:, place:, wanted:, got: other)] : findings
    end

    # A page of a loose unit may read anew at every look: the bytes that were asked for need
    # not be those of a reading.
    def made_whole(place, page, read, bytes)
      crc = Zlib.crc32(bytes) if bytes && Pages.whole?(bytes)
      return [Finding.new(rule: :revived, place:, wanted: page.before, got: page.lost)] if page.lost && [*read, crc].include?(page.lost)
      return [] if crc.nil? || page.before.nil? || crc == page.crc || page.admitted.include?(crc)

      [Finding.new(rule: :forged, place:, wanted: page.intended, got: crc)]
    end
  end
end
