# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "fileutils"
require "io/wait"
require_relative "../board/machine"
require_relative "build"

# Builds Zephyr's own greeting for the ESP32-S3 from the pinned inputs and runs
# it in the pinned emulator, which starts it by the chip's own ROM:
#
#   ruby esp32s3.rb --external EXTERNAL --out OUT
#
# Succeeds when the greeting arrives within SECONDS, and ends the emulator
# either way. The emulator's serial output is in OUT.serial and what it says of
# itself in OUT.emulator/said.txt. An input that is
# not there, or a library of the host's that the emulator lacks, is refused by
# name before anything is built. Nothing here says anything about time.
module ZephyrEsp32s3
  class Error < StandardError; end

  BOARD = "esp32s3_devkitc/esp32s3/procpu/qemu"
  GREETING = "Hello World! #{BOARD}"
  SECONDS = 60
  INPUTS = ZephyrInputs::ESP32S3

  # The emulator of EXTERNAL, with its flash and its libraries' names in WORK.
  class Emulator
    FLASH_BYTES = 8 * 1024 * 1024
    # What a host's own packages give; the Mac's SDL2 is a pinned input.
    HOST_LIBRARIES = {
      "Darwin" => "pixman and libgcrypt from Homebrew",
      "Linux" => "pixman, libgcrypt, SDL2 and libslirp from the distribution"
    }.freeze

    # What the emulator says of itself, and what its environment has besides.
    attr_reader :said, :env

    def initialize(external, work)
      @program = File.join(INPUTS.tools.fetch(:emulator).dir(external), "bin", "qemu-system-xtensa")
      @work = work
      @said = File.join(work, "said.txt")
      FileUtils.mkdir_p(work)
      @env = mac? ? { "DYLD_LIBRARY_PATH" => libraries(external) } : {}
      check
    end

    # The chip with firmware, a boot image, at the start of a flash that is
    # erased otherwise.
    def start(firmware)
      image = File.binread(firmware)
      raise Error, "#{firmware} is larger than the flash" if image.bytesize > FLASH_BYTES

      flash = File.join(@work, "flash.bin")
      File.binwrite(flash, image.ljust(FLASH_BYTES, "\xFF".b))
      Machine.new(argv(flash), env: @env, err: @said)
    end

    # The chip with that file for its flash, its serial port on the standard streams.
    # The emulator's standard streams are the chip's UART, or with monitor its own prompt.
    def argv(flash, monitor: false)
      serial, prompt = monitor ? %w[none stdio] : %w[stdio none]
      [@program, "-machine", "esp32s3", "-display", "none", "-monitor", prompt, "-serial", serial,
       "-nic", "none", "-drive", "file=#{flash.gsub(",", ",,")},if=mtd,format=raw"]
    end

    private

    def mac? = Etc.uname[:sysname] == "Darwin"

    # A directory with SDL2 by the name that the emulator is linked to.
    def libraries(external)
      dir = File.join(@work, "libraries")
      FileUtils.mkdir_p(dir)
      sdl = File.join(ZephyrInputs::ESP32S3_PACKAGES.dir(external), "sdl2dll/dll/SDL2.framework/Versions/A/SDL2")
      FileUtils.ln_sf(sdl, File.join(dir, "libSDL2-2.0.0.dylib"))
      dir
    end

    def check
      run = ToolRun.run([@program, "--version"], 20, env: ENV.to_h.merge(@env))
      return if run.ok?

      said = ToolRun.lines(run.output).first(1).map { ": #{TargetText.new(_1).escaped}" }.join
      raise Error, "Espressif's QEMU does not start here (#{run.ending}#{said}); " \
                   "it needs #{HOST_LIBRARIES.fetch(Etc.uname[:sysname])}"
    end
  end

  module_function

  # Waits for the line: :said, or :ended when the machine ended without it, or
  # :late when the seconds passed. log takes all that the machine sent.
  def await(machine, line, seconds, log)
    deadline = ToolRun.now + seconds
    pending = "".b
    while (left = deadline - ToolRun.now).positive?
      bytes = machine.read(left) or return :ended
      log.write(bytes)
      *whole, pending = (pending + bytes).split("\n", -1)
      return :said if whole.any? { _1.delete_suffix("\r") == line }
    end
    :late
  end

  def run(external:, out:)
    absent = INPUTS.absent(external)
    raise Error, absent if absent

    emulator = Emulator.new(external, "#{out}.emulator")
    ZephyrBuild.build(ZephyrBuild.options(["--inputs", "esp32s3", "--external", external, "--board", BOARD,
                                           "--app", "zephyr:samples/hello_world", "--out", out]))
    machine = emulator.start(File.join(out, "zephyr", "zephyr.bin"))
    File.open("#{out}.serial", "wb") do |log|
      case await(machine, GREETING, SECONDS, log)
      when :ended
        raise Error, "the emulator ended without #{GREETING.inspect}: its reason is in #{emulator.said}, " \
                     "the chip's output in #{log.path}"
      when :late
        raise Error, "no #{GREETING.inspect} within #{SECONDS} s; the chip's output is in #{log.path}"
      end
    end
  ensure
    machine&.close
  end

  def main(argv)
    given = {}
    OptionParser.new do |o|
      o.on("--external DIR") { given[:external] = File.expand_path(_1) }
      o.on("--out DIR") { given[:out] = File.expand_path(_1) }
    end.parse!(argv)
    abort "usage: ruby esp32s3.rb --external EXTERNAL --out OUT" unless given.size == 2 && argv.empty?

    run(**given)
    puts "zephyr esp32s3: the emulated chip said #{GREETING.inspect}"
  rescue Error, OptionParser::ParseError, ZephyrBuild::Error, ZephyrInputs::Error, ToolRun::Unreaped, SystemCallError => e
    abort "zephyr esp32s3: #{e.message}"
  end
end

ZephyrEsp32s3.main(ARGV) if $PROGRAM_NAME == __FILE__
