# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "fileutils"
require "optparse"
require_relative "elf_image"
require_relative "tool_run"
require_relative "../zephyr/esp32s3"

# smlm's load, stop and installation against the loader in the ESP32-S3's own ROM, which the
# vendor's emulator runs:
#
#   ruby tools/board/esp32s3_rom_suite.rb --external EXTERNAL --program PROGRAM --logs DIR
#                                         [--firmware DIR --images DIR [--tdeck FILES]]
#
# PROGRAM is rom_in_emulator (tools/smlm/test), which starts the emulator anew for
# each reset and judges the flash that a command left: the earlier program whole,
# the new one whole or none, and nothing changed outside the slot. With --firmware the
# ready-made firmware is in that flash, from DIR/NAME/zephyr/zephyr.bin, and says in its
# report what became of the program, one of the compiled images. It is the emulated
# board's. With --tdeck it is the T-Deck's, its console on the UART, which smlm
# installs too; and the file in the directory FILES that installs it on the board, whose
# console is the USB port that the emulator has not, starts too: its report is read from
# RAM, where it waits for a computer.
# Functional results alone; the UART stands for the chip's USB port and its two lines.
module Esp32s3RomSuite
  # firmware and image are none for the loader alone; seed is what a seeded fault must
  # fail at, by the words of PROGRAM: here that the program runs, which is smlm's end 0.
  Case = Data.define(:name, :seconds, :firmware, :image, :seed) do
    def initialize(name:, seconds:, firmware: nil, image: nil, seed: nil) = super
    def label = [name, firmware, seed && "a seed"].compact.join(", ")
  end

  LOADER = { "registers" => 60, "load" => 120, "longest" => 300, "cut_power" => 900, "cut_worked" => 900,
             "cut_reset" => 900, "stop_power" => 300, "stop_reset" => 300 }.map { |name, seconds| Case.new(name:, seconds:) }.freeze

  READY = [
    Case.new(name: "runs", seconds: 400, firmware: "ready_rom", image: "spin"),
    Case.new(name: "states", seconds: 600, firmware: "ready_rom", image: "spin"),
    Case.new(name: "speaks", seconds: 400, firmware: "ready_rom", image: "talk"),
    Case.new(name: "refused", seconds: 300, firmware: "ready_rom", image: "lamp"),
    Case.new(name: "unstarted", seconds: 120, firmware: "ready_rom", image: "spin"),
    Case.new(name: "unfit", seconds: 200, firmware: "ready_rom_small_flash", image: "spin"),
    Case.new(name: "unfit", seconds: 200, firmware: "ready_rom_any_flash", image: "spin", seed: / == BOARD_UNFIT .*end 0\)/),
    Case.new(name: "failed", seconds: 300, firmware: "ready_rom_own_watchdog", image: "spin"),
    Case.new(name: "silent", seconds: 200, firmware: "ready_rom_deep", image: "spin"),
    Case.new(name: "silent", seconds: 200, firmware: "ready_rom_unseen", image: "spin", seed: / == BOARD_START_UNSEEN .*end 0\)/)
  ].freeze

  # What the T-Deck adds to the emulated board: its pads' start, its table, of which the program
  # that runs has the five inputs, its place in the slot's format and its larger flash.
  TDECK = { "runs" => "tdeck_trackball", "speaks" => "talk", "refused" => "lamp" }
    .map { |name, image| Case.new(name:, seconds: 400, firmware: "tdeck_emulated", image:) }.freeze
  # Its installation by smlm: whole, cut at each kind of step, and what the ROM starts of a
  # first unit that was written in part.
  INSTALLS = { "install" => 600, "install_power" => 1800, "install_reset" => 900,
               "install_ends_early" => 300, "first_unit_in_part" => 300 }
    .map { |name, seconds| Case.new(name:, seconds:, firmware: "tdeck_emulated", image: "talk") }.freeze
  TDECK_FLASH = 16 * 1024 * 1024
  REPORT = /\A\nsmlmicro \h{8} \S+ T-Deck\nnone\nsilent\nend\n/n
  START_SECONDS = 60

  module_function

  def files(kase, given)
    return %w[- -] unless kase.firmware

    [File.join(given[:firmware], kase.firmware, "zephyr", "zephyr.bin"), File.join(given[:images], "#{kase.image}.img")]
  end

  # The case's failure, or nil.
  def failure(kase, given, emulator)
    at = File.join(given[:logs], ["rom", kase.name, kase.firmware].compact.join("_"))
    flash = "#{at}.bin"
    run = ToolRun.run([given[:program], flash, kase.name, *files(kase, given), *emulator.argv(flash)], kase.seconds,
                      env: ENV.to_h.merge(emulator.env))
    File.binwrite("#{at}.log", run.output)
    said = ToolRun.lines(run.output).grep(/\Arom_in_emulator: /).last.to_s
    wrong = kase.seed ? missed(kase.seed, run, said) : (run.ending unless run.ok?)
    return FileUtils.rm_f(flash) && nil unless wrong

    "#{wrong}#{" (#{TargetText.new(said).escaped})" unless said.empty?}"
  end

  def missed(seed, run, said)
    return "the seeded fault passes" if run.ok?

    "the seeded fault does not fail at #{seed.inspect}: #{run.ending}" unless said.match?(seed)
  end

  # The failure of the file that installs the T-Deck's firmware, laid at the start of an
  # erased flash, or nil once its first report stands in the console's buffer.
  def file_failure(given, emulator)
    file, *others = Dir.glob("smlmicro-*-t-deck.bin", base: given[:tdeck])
    return "#{given[:tdeck]} has not one file for the T-Deck" if file.nil? || others.any?

    at = File.join(given[:logs], "rom_tdeck_file")
    File.binwrite("#{at}.bin", File.binread(File.join(given[:tdeck], file)).ljust(TDECK_FLASH, "\xFF".b))
    buffer = ElfImage.new(File.binread(File.join(given[:firmware], "tdeck.elf")), machine: ElfImage::XTENSA).extent("out")
    held = held_within(emulator, "#{at}.bin", buffer, "#{at}.ram")
    return "no report within #{START_SECONDS} s: #{TargetText.new(held.byteslice(0, 80)).escaped}" unless held.match?(REPORT)

    FileUtils.rm_f(["#{at}.bin", "#{at}.ram"]) && nil
  end

  # What RAM holds in the range once a report is there, or at the end of the time.
  def held_within(emulator, flash, range, path)
    machine = Machine.new(emulator.argv(flash, monitor: true), env: emulator.env, err: emulator.said)
    deadline = ToolRun.now + START_SECONDS
    held = "".b
    until held.match?(REPORT) || ToolRun.now > deadline
      FileUtils.rm_f(path)
      machine.write("memsave #{range.begin} #{range.size} \"#{path}\"\n")
      sleep 1
      held = File.binread(path) if machine.read(0) && File.exist?(path)
    end
    held
  ensure
    machine&.close
  end

  def told(label, why)
    puts "esp32s3 rom: #{label}: #{why || "ok"}"
    why
  end

  def main(argv)
    given = {}
    OptionParser.new do |o|
      %w[external program logs firmware images tdeck].each { |name| o.on("--#{name} PATH") { given[name.to_sym] = File.expand_path(_1) } }
    end.parse!(argv)
    wanted = %i[external program logs]
    wanted += %i[firmware images] if given.key?(:firmware)
    wanted << :tdeck if given.key?(:firmware) && given.key?(:tdeck)
    unless given.keys.sort == wanted.sort && argv.empty?
      abort "usage: ruby esp32s3_rom_suite.rb --external EXTERNAL --program PROGRAM --logs DIR [--firmware DIR --images DIR [--tdeck FILES]]"
    end

    FileUtils.mkdir_p(given[:logs])
    emulator = ZephyrEsp32s3::Emulator.new(given[:external], File.join(given[:logs], "rom.emulator"))
    cases = given.key?(:tdeck) ? TDECK + INSTALLS : given.key?(:firmware) ? READY : LOADER
    results = cases.map { |kase| told(kase.label, failure(kase, given, emulator)) }
    results << told("the T-Deck's file starts", file_failure(given, emulator)) if given.key?(:tdeck)
    failed = results.compact.size
    abort "esp32s3 rom: #{failed} of #{results.size} failed; logs in #{given[:logs]}" if failed.positive?
  rescue ZephyrEsp32s3::Error, OptionParser::ParseError, ToolRun::Unreaped, SystemCallError => e
    abort "esp32s3 rom: #{e.message}"
  end
end

Esp32s3RomSuite.main(ARGV) if $PROGRAM_NAME == __FILE__
