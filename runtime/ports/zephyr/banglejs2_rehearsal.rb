# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Makes a file of the Bangle.js 2's rehearsal, for the loader that an nRF52840 Dongle is
# delivered with, from the linked first stage and a linked firmware of a case:
#
#   ruby banglejs2_rehearsal.rb --objdump OBJDUMP --case NAME [--seed] \
#        FIRST_STAGE_ELF FIRMWARE_ELF OUT
#
# The Dongle's loader, its settings and the chip's configuration memory are its only way
# back, and flash changes by its controller alone. So the file is made only once both
# parts are seen to form no address of a register of the controller, by the check that
# holds the watch's firmwares (banglejs2_code.rb), but for
#
#   * the first code's to the access control, which closes flash;
#   * the writer of the case "flash": it gives the controller two pages that nothing
#     uses and writes its words there. A write also turns the processor's memory
#     protection off and on, which would refuse it before the chip's own does. The
#     writer makes no other store.
#
# The file's own bytes are those of the two parts, in the first stage's page and the
# firmware's range, and a number at the end of that page, made from both, which the
# firmware says: a runner so knows that the file it offered is the one that runs. The seed
# of the case "clock" has the one finding that it is there for: it writes the slow
# clock's source.
#
# The case "loads" is the watch's own ready-made firmware, in the watch's range of flash
# and held to the watch's rules. Its first stage reads whether the instruction cache is on,
# which is a register of the controller.

require "digest"
require "optparse"
require_relative "banglejs2_code"
require_relative "../../../tools/zephyr/empty_slot"

module Banglejs2Rehearsal
  class Refused < StandardError; end

  CASES = %w[hangs button flash clock loads].freeze
  FIRST_STAGE = 0x1000...0x2000
  FIRMWARE = 0x2000...0x3C000

  # The pages that the writer has, one in each half of flash. The Dongle's loader begins
  # at 0xE0000, and the chip's boot record ends at 0x1000.
  LOWER_PAGE = 0x60000
  UPPER_PAGE = 0xC0000
  WRITER = { "smlm_rehearsal_write_lower" => LOWER_PAGE, "smlm_rehearsal_erase_lower" => LOWER_PAGE,
             "smlm_rehearsal_write_upper" => UPPER_PAGE, "smlm_rehearsal_erase_upper" => UPPER_PAGE }.freeze
  CONTROLLER_READY = 0x4001E400
  CONTROLLER_MODE = 0x4001E504
  CACHE = 0x4001E540
  MEMORY_PROTECTION = 0xE000ED94 # of the processor: on or off

  CLOCK_FINDING = /: a write of the slow clock's source\z/
  LINE_BYTES = 32
  BASE_BYTES = 0x10000
  NUMBER = 0x1FFC

  module_function

  def firmware_range(name) = name == "loads" ? Banglejs2Code::WATCH.range : FIRMWARE

  # The first stage stands for a loader: it starts the watchdog and the slow clock.
  def first_stage_rules(name)
    watchdog = Banglejs2Code::BLOCKS.fetch("the watchdog")
    loader = Banglejs2Code::Admission.new(blocks: ["the watchdog"], writes: [watchdog], reads: [watchdog])
    Banglejs2Code::Rules.new(range: FIRST_STAGE, first_code: nil, clock_source: true,
                             admitted: { "start" => loader, "start_watchdog" => loader }.merge(cache_reader(name)))
  end

  def cache_reader(name)
    return {} unless name == "loads"

    { "note_cache" => Banglejs2Code::Admission.new(blocks: ["the flash controller"], reads: [CACHE..CACHE]) }
  end

  def firmware_rules(name)
    writer = name == "flash" ? WRITER : {}
    admitted = writer.to_h do |function, page|
      protection = function.include?("write") ? [MEMORY_PROTECTION..MEMORY_PROTECTION] : []
      [function,
       Banglejs2Code::Admission.new(blocks: ["the flash controller"], pages: [page],
                                    writes: [CONTROLLER_MODE..CONTROLLER_MODE, Banglejs2Code::ERASE..Banglejs2Code::ERASE, *protection],
                                    reads: [CONTROLLER_READY..CONTROLLER_READY])]
    end
    Banglejs2Code::Rules.new(range: firmware_range(name), first_code: Banglejs2Code::FIRST_CODE, clock_source: false,
                             admitted: Banglejs2Code::ADMITTED.merge(admitted))
  end

  def findings(objdump, path, rules) = Banglejs2Code.judged(objdump, path, feeds: 1, rules: rules)

  # The findings that forbid the file. A seed of the clock that writes no source is none.
  def forbidden(found, clock_seed)
    return found unless clock_seed

    wanted, others = found.partition { CLOCK_FINDING.match?(_1) }
    wanted.empty? ? others + ["the seed writes no source of the slow clock"] : others
  end

  # The records of bytes from an address on, a base before the first of each 64 KB.
  def records(first, bytes)
    bytes.bytes.each_slice(LINE_BYTES).with_index.map do |data, index|
      address = first + (index * LINE_BYTES)
      base = index.zero? || (address % BASE_BYTES).zero?
      (base ? EmptySlot.line(0, HexRange::LINEAR, [address >> 24, address >> 16 & 0xFF]) : "") +
        EmptySlot.line(address % BASE_BYTES, HexRange::DATA, data)
    end.join
  end

  def file(objdump, name, seed, paths)
    first_stage, found = findings(objdump, paths[0], first_stage_rules(name))
    refuse(paths[0], found)
    firmware, found = findings(objdump, paths[1], firmware_rules(name))
    refuse(paths[1], forbidden(found, seed && name == "clock"))
    range = firmware_range(name)
    parts = [first_stage.loaded_front(FIRST_STAGE.begin...NUMBER), firmware.loaded_front(range)]
    text = records(FIRST_STAGE.begin, parts[0]) + records(NUMBER, Digest::SHA256.digest(parts.join).byteslice(0, 4)) +
           records(range.begin, parts[1]) + EmptySlot.line(0, HexRange::END_OF_FILE, [])
    HexRange.written(text, FIRST_STAGE.begin...range.end)
    text
  end

  def refuse(path, found)
    raise Refused, found.map { "#{path}: #{_1}" }.join("\n") unless found.empty?
  end

  def main(argv)
    given = { seed: false }
    OptionParser.new do |o|
      o.on("--objdump PROGRAM") { given[:objdump] = _1 }
      o.on("--case NAME", CASES) { given[:case] = _1 }
      o.on("--seed") { given[:seed] = true }
    end.parse!(argv)
    raise Refused, "give --objdump, --case and three files" unless given.size == 3 && argv.size == 3

    File.write(argv.last, file(given[:objdump], given[:case], given[:seed], argv))
  rescue Refused, Banglejs2Code::Error, ElfImage::Malformed, HexRange::Refused, OptionParser::ParseError, SystemCallError => e
    warn "banglejs2_rehearsal: #{e.message}"
    exit(1)
  end
end

Banglejs2Rehearsal.main(ARGV) if $PROGRAM_NAME == __FILE__
