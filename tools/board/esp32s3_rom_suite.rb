# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "fileutils"
require "optparse"
require_relative "tool_run"
require_relative "../zephyr/esp32s3"

# smlm's load and stop against the loader in the ESP32-S3's own ROM, which the
# vendor's emulator runs:
#
#   ruby tools/board/esp32s3_rom_suite.rb --external EXTERNAL --program PROGRAM --logs DIR
#
# PROGRAM is rom_in_emulator (tools/smlm/test), which starts the emulator anew for
# each reset and judges the flash that a command left: the earlier program whole,
# the new one whole or none, and nothing changed outside the slot. Functional
# results alone; the UART stands for the chip's USB port and its two lines.
module Esp32s3RomSuite
  # Each case and the seconds that it may take.
  CASES = { "registers" => 60, "load" => 120, "longest" => 300, "cut_power" => 900, "cut_worked" => 900,
            "cut_reset" => 900, "stop_power" => 300, "stop_reset" => 300 }.freeze

  module_function

  # The case's failure, or nil.
  def failure(name, seconds, program, emulator, logs)
    flash = File.join(logs, "rom_#{name}.bin")
    run = ToolRun.run([program, flash, name, *emulator.argv(flash)], seconds, env: ENV.to_h.merge(emulator.env))
    File.binwrite(File.join(logs, "rom_#{name}.log"), run.output)
    return FileUtils.rm_f(flash) && nil if run.ok?

    said = ToolRun.lines(run.output).grep(/\Arom_in_emulator: /).last
    "#{run.ending}#{" (#{TargetText.new(said).escaped})" if said}"
  end

  def main(argv)
    given = {}
    OptionParser.new do |o|
      %w[external program logs].each { |name| o.on("--#{name} PATH") { given[name.to_sym] = File.expand_path(_1) } }
    end.parse!(argv)
    abort "usage: ruby esp32s3_rom_suite.rb --external EXTERNAL --program PROGRAM --logs DIR" unless given.size == 3 && argv.empty?

    FileUtils.mkdir_p(given[:logs])
    emulator = ZephyrEsp32s3::Emulator.new(given[:external], File.join(given[:logs], "rom.emulator"))
    failed = CASES.count do |name, seconds|
      why = failure(name, seconds, given[:program], emulator, given[:logs])
      puts "esp32s3 rom: #{name}: #{why || "ok"}"
      why
    end
    abort "esp32s3 rom: #{failed} of #{CASES.size} failed; logs in #{given[:logs]}" if failed.positive?
  rescue ZephyrEsp32s3::Error, OptionParser::ParseError, ToolRun::Unreaped, SystemCallError => e
    abort "esp32s3 rom: #{e.message}"
  end
end

Esp32s3RomSuite.main(ARGV) if $PROGRAM_NAME == __FILE__
