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

  # Two seeds that never end the first of their tests, which takes no second. The
  # third that ends at its deadline, seed_window, is stuck in a sweep of some
  # length, so it has the deadline by which the same sweep has to end unharmed.
  STUCK_AT_ONCE = %w[seed_idle seed_post].freeze
  STUCK_SECONDS = 30

  S = Nrf54l15Suite

  # The board's cases that rest on a limit of a stack or on protected memory, with
  # what this chip lacks.
  NOT_RUN = {
    "a stack overrun" => "nothing limits a stack",
    "a store into the loop" => "nothing protects the code in RAM",
    "a call of data" => "nothing keeps data from being run"
  }.freeze

  module_function

  def boot_image(elf) = File.join(elf.delete_suffix(".elf"), "zephyr", "zephyr.bin")

  # The kernel's reason for an exception of the core, whose cause is an illegal
  # instruction, at the instruction's address in the ELF.
  def undefined(report, context)
    wrong = ZephyrNrf54l15Suite.faulted(0).call(report, context)
    return wrong if wrong
    return "the cause is not an illegal instruction" unless S.word(report, "fault exccause") == 0

    at = ElfImage.new(File.binread(context.elf), machine: ElfImage::XTENSA).address("smlm_fault_undefined")
    pc = S.word(report, "fault pc") or return "the instruction's address is missing"
    pc == at ? nil : format("the instruction's address %08x, not %08x", pc, at)
  rescue ElfImage::Malformed => e
    e.message
  end

  # The chip and the revisions of its ROM for which the build's list calls the
  # ROM's float routines qualified.
  CHIP = 9
  HELPERS = File.join(__dir__, "../../runtime/ports/esp32s3/float_helpers.txt")

  def revisions = File.read(HELPERS).scan(/^__\w+\tqualified\t.*ROM revision (\d+)$/).flatten.map(&:to_i).uniq

  # The float vectors passed through the routines of a ROM that the list names, with the
  # stack within its bound.
  def qualified(report, context)
    wrong = ZephyrNrf54l15Suite.bounded("float").expect.call(report, context)
    return wrong if wrong
    return "the ROM is not an ESP32-S3's" unless S.word(report, "vectors_hold: rom of chip") == CHIP

    revision = S.word(report, "vectors_hold: rom revision")
    revisions.include?(revision) ? nil : "no float routine is listed as qualified for the ROM's revision #{revision.inspect}"
  end

  # Those that this chip has in place of the board's, and one of its own.  The
  # register that the handler changes is the eleventh of sixteen.
  def own
    [S.plain_case("an undefined instruction", "fault", method(:undefined)),
     S.plain_case("float", "float", method(:qualified)),
     ZephyrNrf54l15Suite.seed("a handler that changes a register", "registers",
                              ZephyrNrf54l15Suite.failed_by(/\Aregisters_hold: changed, register 0000000a/)),
     ZephyrNrf54l15Suite.seed("an engine that rounds toward zero", "modes",
                              ZephyrNrf54l15Suite.failed_by(/\Afloat_steps: holds/)),
     # Every other test of the port's that says how deep the stack went.
     *%w[clock wake post].map { ZephyrNrf54l15Suite.bounded(_1) },
     S.plain_case("a stack that reaches the bytes left free", "headroom",
                  ZephyrNrf54l15Suite.faulted_behind(4, "the stack reached the bytes left free")),
     ZephyrNrf54l15Suite.seed("a stack that nobody looks at", "headroom",
                              ZephyrNrf54l15Suite.let_pass("the firmware runs on"))]
  end

  # The board's cases that were built, by the names of their firmware.
  def cases_of(names)
    cases = (own + ZephyrNrf54l15Suite::CASES).uniq(&:firmware).select { names.include?(_1.firmware) }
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
      seconds = STUCK_AT_ONCE.include?(kase.firmware) ? STUCK_SECONDS : SECONDS
      ZephyrQemuSuite.run(elf, seconds, File.join(logs, "#{kase.firmware}.log")) { emulator.start(boot_image(elf)) }
    end
    NOT_RUN.each { |name, reason| puts "not run by this chip: #{name}: #{reason}" }
    passed ? 0 : 1
  rescue ZephyrEsp32s3::Error => e
    abort "zephyr_esp32s3_suite.rb: #{e.message}"
  end
end

exit ZephyrEsp32s3Suite.main(ARGV) if $PROGRAM_NAME == __FILE__
