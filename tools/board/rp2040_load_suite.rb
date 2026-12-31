#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# The slowest load of a full app slot against the watchdog of an RP2040 board's
# ready-made firmware, which is not fed while a load runs.
#
#   ruby tools/board/rp2040_load_suite.rb --config FILE --firmware DIR --board BOARD
#        --logs DIR --smlm PROGRAM --image FILE --slot HEADER
#
# BOARD is kb2040 or pico. DIR of --firmware holds the board's ready-made firmware and
# the one with a seeded period, shorter than that load; --image is what
# runtime/test/longest_load.rb writes, and --slot names the generated header of the
# slot's format. The image is loaded three times, and each load must end in the
# report. Under the seeded firmware the same load must end in the chip's loader with no
# report, and smlm must say that SML/M failed: a suite that cannot see a load too long
# fails here. The board is left with its ready-made firmware and an empty slot.

require "optparse"
require_relative "rp2040_ready_suite"

module Rp2040Load
  R = Rp2040Ready
  # firmware: its ready-made one, by the name of its file; name: as its identity line has it.
  Board = Data.define(:firmware, :name)
  BOARDS = { "kb2040" => Board.new(firmware: "ready", name: /KB2040/),
             "pico" => Board.new(firmware: "ready_pico", name: /Raspberry Pi Pico(?: W)?/) }.freeze
  LOADS = 3
  # The watchdog's reason register after its count ran out, and not by a fault, which is 2.
  RAN_OUT = 1
  # The seconds in which a watchdog that ends the load has brought the board back.
  BACK_WITHIN = 30

  module_function

  def cases(board, slot, path)
    image = File.binread(path)
    identity = /\Asmlmicro 00000002 \S+ #{board.name}\z/
    holding = slot.holding(image)
    loads = Array.new(LOADS) do |n|
      R::Case.new(name: "the slowest load, #{n + 1} of #{LOADS}", firmware: (board.firmware if n.zero?), slot: (holding if n.zero?),
                  expect: R.says(R.present(image), R.app("running"), R::LIVE, identity:))
    end
    ran_out = ->(_, witness) { witness&.sent_for == RAN_OUT ? nil : "sent to the loader for #{witness&.sent_for.inspect}, not by the watchdog's count" }
    [
      *loads,
      R::Case.new(name: "the same load under a shorter period", firmware: "#{board.firmware}_seed_short_period", slot: holding, alone: BACK_WITHIN,
                  expect: ran_out),
      R::Case.new(name: "smlm run, the same load under a shorter period", alone: BACK_WITHIN,
                  smlm: [["run", path], /^The board went back to its loader instead of starting\..* SML\/M itself failed: please report it\./m, false],
                  expect: ran_out),
      R::Case.new(name: "no program, the last", firmware: board.firmware, slot: slot.empty, expect: R.says("none", identity:))
    ]
  end

  def main(argv)
    options = {}
    OptionParser.new { |o| %i[config firmware board logs smlm image slot].each { |name| o.on("--#{name} VALUE") { options[name] = _1 } } }.parse!(argv)
    board = BOARDS[options[:board]]
    abort "rp2040_load_suite.rb: give --config, --firmware, --board (kb2040 or pico), --logs, --smlm, --image and --slot" unless options.size == 7 && board

    config = Rp2040.config(BoardRun.config_text(options[:config]))
    R.run_all(cases(board, AppSlot.new(File.read(options[:slot])), options[:image]), config, options)
  end
end

exit Rp2040Load.main(ARGV) if $PROGRAM_NAME == __FILE__
