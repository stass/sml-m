# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "zephyr_qemu_suite"
require_relative "../zephyr/esp32s3"

# The Zephyr port's cases on the ESP32-S3 in the vendor's emulator, which starts
# each firmware by the chip's own ROM:
#
#   ruby tools/board/zephyr_esp32s3_suite.rb --external EXTERNAL --firmware DIR
#                                            --logs DIR --smlm PROGRAM --cases "CASE..."
#
# DIR holds what tools/zephyr/build.rb made of each case: zephyr_CASE.elf, whose
# results are judged by the expectations of the board's suite, and beside it the
# build directory with the boot image. Functional results alone: the emulator
# says nothing about time.
module ZephyrEsp32s3Suite
  extend BoardSuite

  # For every case, since the host decides how fast the machine is.
  SECONDS = 120

  # The cases that the board's suite holds to a bound of the engine thread's stack,
  # which no tool computes for this core: here they have to pass, and the run says
  # how deep the stack went.
  UNBOUNDED = %w[app].freeze

  module_function

  def boot_image(elf) = File.join(elf.delete_suffix(".elf"), "zephyr", "zephyr.bin")

  # The board's cases that were built, by the names of their firmware.
  def cases_of(names)
    cases = ZephyrNrf54l15Suite::CASES.select { names.include?(_1.firmware) }.map do |kase|
      UNBOUNDED.include?(kase.firmware) ? ZephyrNrf54l15Suite.plain(kase.firmware) : kase
    end
    without = names - cases.map(&:firmware)
    abort "zephyr_esp32s3_suite.rb: no case for #{without.join(", ")}" unless without.empty?
    cases
  end

  def main(argv)
    options = {}
    OptionParser.new do |o|
      %i[external firmware logs smlm cases].each { |name| o.on("--#{name} VALUE") { options[name] = _1 } }
    end.parse!(argv)
    abort "zephyr_esp32s3_suite.rb: give --external, --firmware, --logs, --smlm and --cases" unless options.size == 5
    cases = cases_of(options.delete(:cases).split)
    logs = options[:logs]
    emulator = ZephyrEsp32s3::Emulator.new(File.expand_path(options.delete(:external)), File.join(logs, "emulator"))
    passed = run_cases(cases, prefix: "zephyr_", **options) do |kase, elf|
      ZephyrQemuSuite.run(elf, SECONDS, File.join(logs, "#{kase.firmware}.log")) { emulator.start(boot_image(elf)) }
    end
    passed ? 0 : 1
  rescue ZephyrEsp32s3::Error => e
    abort "zephyr_esp32s3_suite.rb: #{e.message}"
  end
end

exit ZephyrEsp32s3Suite.main(ARGV) if $PROGRAM_NAME == __FILE__
