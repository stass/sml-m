# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "fileutils"
require "optparse"
require "tmpdir"
require_relative "inputs"

# Builds one Zephyr application from the pinned inputs, offline:
#
#   ruby build.rb --external EXTERNAL --board BOARD --app APP --out OUT
#                 [--inputs SET] [--module DIR]... [--seconds N]
#                 [-- CMAKE_ARGUMENT...]
#
# SET is the pinned inputs' for the board (inputs.rb), arm when not given.
# APP is an application's directory, or zephyr:PATH for one of Zephyr's own.
# OUT is the build directory; the same build in it again is incremental. Each
# --module is a Zephyr module beside the pinned ones. Without one of the inputs
# it names what is missing and builds nothing. Zephyr's configuration and its
# build each run as a subprocess under a deadline of N seconds, with their
# output in OUT.log, and nothing of the caller's environment chooses another
# Zephyr, toolchain or module, and no firmware has the time of its build. OUT.elf is the firmware as linked, and
# OUT.elf.build its build identifier for a board's runner: the first word of the
# SHA-256 of OUT's last name.
module ZephyrBuild
  class Error < StandardError; end

  SECONDS = 900
  LAST_LINES = 25

  Options = Data.define(:inputs, :external, :board, :app, :out, :modules, :seconds, :arguments)

  module_function

  def options(argv)
    split = argv.index("--") || argv.size
    given = { inputs: ZephyrInputs::ARM, modules: [], seconds: SECONDS, arguments: argv.drop(split + 1) }
    parser = OptionParser.new do |o|
      o.on("--inputs SET", ZephyrInputs::SETS) { given[:inputs] = _1 }
      o.on("--external DIR") { given[:external] = File.expand_path(_1) }
      o.on("--board BOARD") { given[:board] = _1 }
      o.on("--app APP") { given[:app] = _1 }
      o.on("--out DIR") { given[:out] = File.expand_path(_1) }
      o.on("--module DIR") { given[:modules] << File.expand_path(_1) }
      o.on("--seconds N", Integer) { given[:seconds] = _1 }
    end
    rest = parser.parse(argv.take(split))
    raise Error, "unexpected argument #{rest.first.inspect}" unless rest.empty?

    absent = Options.members - given.keys
    raise Error, "give #{absent.map { "--#{_1}" }.join(', ')}" unless absent.empty?

    Options.new(**given)
  rescue OptionParser::ParseError => e
    raise Error, e.message
  end

  def application(options)
    own = options.app.delete_prefix("zephyr:")
    return File.expand_path(options.app) if own == options.app

    File.join(options.inputs.zephyr.dir(options.external), own)
  end

  # The caller's variables that Zephyr's build has: where programs, the home
  # and temporary files are. Every other one would be a way to choose another
  # Zephyr, toolchain, module or option.
  CALLERS = %w[PATH HOME TMPDIR LANG LC_ALL].freeze

  # The whole environment of Zephyr's build.
  def environment(options)
    inputs, external = options.inputs, options.external
    python_path = inputs.packages.map { _1.dir(external) }
    env = ENV.slice(*CALLERS).merge(
      "ZEPHYR_BASE" => inputs.zephyr.dir(external),
      "ZEPHYR_TOOLCHAIN_VARIANT" => inputs.variant,
      inputs.variant_variable => "#{inputs.toolchain.dir(external)}#{inputs.variant_path}",
      # What a compiler takes for the time in a source's __DATE__ and __TIME__.
      "SOURCE_DATE_EPOCH" => "0",
      "PYTHONNOUSERSITE" => "1", "PYTHONDONTWRITEBYTECODE" => "1",
      "XDG_CACHE_HOME" => "#{options.out}.cache", "CCACHE_DISABLE" => "1"
    )
    if (esptool = inputs.tools[:esptool])
      # Zephyr's build calls the program by its name.
      env["PATH"] = [ESPTOOL, ENV.fetch("PATH")].join(File::PATH_SEPARATOR)
      env["ESPTOOL_PYTHON"] = python
      python_path << esptool.dir(external)
    end
    env.merge("PYTHONPATH" => python_path.join(File::PATH_SEPARATOR))
  end

  ESPTOOL = File.join(__dir__, "esptool")

  def python = executable(ZephyrInputs::PACKAGES.python)

  # CMake keeps what it was configured with, and Zephyr prefers what was kept,
  # so a build directory serves one configuration: another's is removed. A
  # directory that no build of this tool made is refused.
  def prepare(out, made_from)
    stamp = File.join(out, "made_from.txt")
    if Dir.exist?(out) && !Dir.empty?(out)
      raise Error, "#{out} holds something that is no build of this tool: name another --out" unless File.file?(stamp)
      return if File.read(stamp) == made_from

      FileUtils.rm_r(out)
    end
    FileUtils.mkdir_p(out)
    File.write(stamp, made_from)
  end

  def configuration(options)
    modules = options.inputs.modules.map { _1.dir(options.external) } + options.modules
    libraries = options.inputs.libraries.map { "#{_1.name}=#{_1.file(options.external)}" }
    ["cmake", "-G", "Ninja", "-S", application(options), "-B", options.out,
     "-DBOARD=#{options.board}", "-DZEPHYR_MODULES=#{modules.join(';')}",
     *("-DSMLMICRO_VENDOR_LIBRARIES=#{libraries.join(';')}" if libraries.any?),
     "-DPython3_EXECUTABLE=#{python}",
     "-DBUILD_VERSION=v#{options.inputs.version}", "-DUSE_CCACHE=0", *options.arguments]
  end

  def executable(name)
    ENV.fetch("PATH").split(File::PATH_SEPARATOR).map { File.join(_1, name) }.find { File.executable?(_1) } ||
      raise(Error, "#{name} is not on PATH")
  end

  def step(argv, seconds, env, log)
    run = ToolRun.run(argv, seconds, env:, copy_to: log)
    return if run.ok?

    log.flush
    tail = File.binread(log.path).lines.last(LAST_LINES).map { "  #{TargetText.new(_1.chomp).escaped}\n" }.join
    raise Error, "#{argv.first(2).join(' ')} #{run.ending}; the end of #{log.path}:\n#{tail}"
  end

  # The build; returns the firmware's path.
  def build(options)
    absent = options.inputs.absent(options.external)
    raise Error, absent if absent
    raise Error, "no application at #{application(options)}" unless File.file?(File.join(application(options), "CMakeLists.txt"))

    elf = "#{options.out}.elf"
    FileUtils.rm_f([elf, "#{elf}.build"])
    env = environment(options)
    configure = configuration(options)
    prepare(options.out, "#{[*configure, *env.except(*CALLERS).map { |name, value| "#{name}=#{value}" }].join("\n")}\n")
    File.open("#{options.out}.log", "wb") do |log|
      step(configure, options.seconds, env, log)
      step(["cmake", "--build", options.out], options.seconds, env, log)
    end
    FileUtils.cp(File.join(options.out, "zephyr", "zephyr.elf"), elf)
    File.write("#{elf}.build", "#{Digest::SHA256.hexdigest(File.basename(options.out))[0, 8]}\n")
    elf
  end

  def main(argv)
    puts "zephyr build: #{build(options(argv))}"
  rescue Error, ZephyrInputs::Error, ToolRun::Unreaped, SystemCallError => e
    abort "zephyr build: #{e.message}"
  end
end

ZephyrBuild.main(ARGV) if $PROGRAM_NAME == __FILE__
