#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "digest"
require "etc"
require "fileutils"
require "optparse"
require "socket"
require "tmpdir"
require_relative "findings"
require_relative "notices"
require_relative "tar_file"

# Makes the archive that a person downloads for one platform, from parts that are
# built already:
#
#   ruby archive.rb --commit COMMIT --machine MACHINE --epoch SECONDS
#       --system VERSION --program PATH=FILE... --packages FILE
#       --toolchain DIR --ocaml DIR --build DIR
#
# --commit    what the archive was made from, which its name states
# --machine   the processor that it is for, as uname -m has it
# --epoch     the time that every file in it bears, in seconds since 1970
# --system    the oldest macOS that it is for
# --program   a program or a library, FILE, which the archive has at PATH
# --packages  dune's description of what each part of the compiler is linked with
# --toolchain the Arm toolchain, whose libraries are part of the firmware
# --ocaml     the directory of OCaml's library, part of which is in smlmc
# --build     the build directory: the firmware's files are in its firmware/, the
#             pinned sources in its external/, and the archive goes to its archive/,
#             in place of an earlier one
#
# Refuses with a line for each finding (findings.rb) and then leaves no archive.
# The programs are read with otool, which macOS alone has, so the script refuses any
# other system; the rest of it is the same everywhere.
class Archive
  ROOT = File.expand_path("../..", __dir__)
  # The files of the tree that go in as they are, each under its own path.  The page
  # on locality is about the rules and not for a person who writes programs.
  TREE = %w[LICENSE basis/*.sml libraries/**/*.{sml,toml} examples/**/*.{sml,toml}
            docs/first-blink.md docs/language/*.md].freeze
  LEFT_OUT = %w[docs/language/locality.md].freeze
  LIST = "SHA256SUMS"

  # The parts that others hold: what each is, where it is in the archive, its license,
  # where its source is, and the files with its terms, below --external,
  # --toolchain or this directory.
  PARTS = [
    Notices::Part.new(
      "OCaml's runtime and standard library", "bin/smlmc",
      "LGPL-2.1 with an exception for programs linked with it",
      "https://github.com/ocaml/ocaml", "ocaml", %w[here/notices/ocaml.txt], %w[unix]
    ),
    Notices::Part.new(
      "menhirLib", "bin/smlmc", "LGPL-2.0 with an exception for programs linked with it",
      "https://gitlab.inria.fr/fpottier/menhir", "menhirLib", %w[here/notices/menhirLib.txt], %w[menhirLib]
    ),
    Notices::Part.new(
      "otoml", "bin/smlmc", "MIT", "https://github.com/dmbaturin/otoml", "otoml",
      %w[here/notices/otoml.txt], %w[otoml]
    ),
    Notices::Part.new(
      "picotool, with clipp, JSON for Modern C++, littlefs, oofatfs and whereami",
      "bin/picotool", "BSD-3-Clause; the others MIT, BSD-3-Clause and FatFs's",
      "https://github.com/raspberrypi/picotool", "picotool",
      %w[picotool/LICENSE.TXT picotool/clipp/LICENSE picotool/lib/nlohmann_json/LICENSE.MIT
         picotool/lib/littlefs/LICENSE.md picotool/lib/oofatfs/LICENSE
         here/notices/whereami.txt]
    ),
    Notices::Part.new(
      "libusb", "lib/ and source/libusb/", "LGPL-2.1-or-later", "https://libusb.info",
      "libusb", %w[libusb/AUTHORS libusb/COPYING]
    ),
    Notices::Part.new(
      "pico-sdk, with a printf by Marco Paland", "firmware/ and bin/picotool",
      "BSD-3-Clause; the printf MIT", "https://github.com/raspberrypi/pico-sdk", "pico-sdk",
      %w[pico-sdk/LICENSE.TXT here/notices/printf.txt]
    ),
    Notices::Part.new(
      "TinyUSB", "firmware/", "MIT", "https://github.com/hathach/tinyusb", "tinyusb",
      %w[tinyusb/LICENSE]
    ),
    Notices::Part.new(
      "CMSIS-Core", "firmware/", "Apache-2.0", "https://github.com/ARM-software/CMSIS_5",
      "cmsis", %w[pico-sdk/src/rp2_common/cmsis/stub/CMSIS/LICENSE.txt]
    ),
    Notices::Part.new(
      "compiler-rt", "firmware/", "Apache-2.0 with LLVM exceptions",
      "https://github.com/llvm/llvm-project", "compiler-rt",
      %w[toolchain/third-party-licenses/COMPILER-RT-LICENSE.txt]
    ),
    Notices::Part.new(
      "picolibc, and newlib, whose functions are among its own",
      "firmware/; newlib in bin/picotool", "BSD and the like, file by file",
      "https://github.com/picolibc/picolibc", "picolibc",
      %w[toolchain/third-party-licenses/picolibc/COPYING.picolibc]
    ),
  ].freeze

  # Where people and systems keep what is a machine's own.
  PLACES = %w[/Users/ /Volumes/ /private/ /usr/local/ /opt/homebrew/ /opt/local/ /var/folders/].freeze

  # What a person needs to build libusb again; the rest of its source is for other
  # systems, for tests and for its own ways of building.
  LIBUSB = %w[AUTHORS COPYING README ChangeLog Xcode/config.h libusb/*.{c,h} libusb/os/*{darwin,posix}*.{c,h}].freeze

  def initialize(options)
    @options = options
    @name = "smlmicro-#{options.fetch(:commit)}-macos-#{options.fetch(:machine)}"
  end

  # Makes the archive, or returns what is wrong with its files.
  def make
    FileUtils.rm_f(file)
    Dir.mktmpdir(".archive-", built("archive")) do |work|
      @tree = File.join(work, @name)
      collect
      found = findings
      return found unless found.empty?

      made = "#{@tree}.tar.gz"
      TarFile.write(made, @tree, epoch: Integer(@options.fetch(:epoch), 10))
      File.rename(made, file)
    end
    []
  end

  def file = File.join(built("archive"), "#{@name}.tar.gz")

  # What a file would show of this machine: the directories used, those where a machine
  # keeps its own, its name, and the name of the user, but in an address of mail.
  def marks
    paths = [Dir.home, ROOT, *@options.values_at(:build, :toolchain, :ocaml)]
    names = [Etc.getpwuid.name, Socket.gethostname[/\A[^.]+/]].map do |name|
      /(?<![A-Za-z0-9])#{Regexp.escape(name)}(?![A-Za-z0-9@])/n
    end
    [*paths, *paths.map { File.realpath(_1) }, *PLACES, *names].uniq
  end

  private

  def built(part) = File.join(@options.fetch(:build), part)

  def collect
    copy(ROOT, TREE, except: LEFT_OUT)
    @options.fetch(:program).each { |path, from| place(from, path) }
    firmware
    copy(external("libusb"), LIBUSB, into: "source/libusb")
    copy(File.join(__dir__, "libusb"), %w[CMakeLists.txt], into: "source/libusb")
    write("README.md", readme)
    write("NOTICE", Notices.text(ROOT, PARTS))
    PARTS.each { |part| write(part.file, terms(part)) }
  end

  def findings
    system = @options.fetch(:system)
    programs = @options.fetch(:program).keys
    [
      Findings.traces(@tree, marks),
      Findings.links(@tree),
      Findings.packages(File.read(@options.fetch(:packages)), "smlmc", PARTS.flat_map(&:packages)),
      programs.flat_map { Findings.program(@tree, _1, system:) },
      Findings.newer(File.join(@options.fetch(:ocaml), "libasmrun.a"), system:),
    ].flatten
  end

  def firmware
    copy(built("firmware"), %w[*.uf2], into: "firmware")
    directory = File.join(@tree, "firmware")
    lines = Dir.glob("*.uf2", base: directory).sort.map do |name|
      "#{Digest::SHA256.file(File.join(directory, name)).hexdigest}  #{name}\n"
    end
    write("firmware/#{LIST}", lines.join)
  end

  def readme
    File.read(File.join(__dir__, "README.md.in"))
        .gsub("@COMMIT@", @options.fetch(:commit))
        .gsub("@SYSTEM@", @options.fetch(:system).delete_suffix(".0"))
        .gsub("@MACHINE@", @options.fetch(:machine))
  end

  # Copies the files that patterns name below from; a pattern that names none is a part
  # that is missing.
  def copy(from, patterns, into: ".", except: [])
    patterns.each do |pattern|
      names = Dir.glob(pattern, base: from).select { File.file?(File.join(from, _1)) }
      raise Refused, "#{from} has no #{pattern}" if (names - except).empty?

      (names - except).each { |name| place(File.join(from, name), File.join(into, name)) }
    end
  end

  def place(from, name)
    to = File.join(@tree, name)
    FileUtils.mkdir_p(File.dirname(to))
    FileUtils.cp(from, to)
    File.chmod(File.executable?(from) ? 0o755 : 0o644, to)
  end

  def write(name, text)
    path = File.join(@tree, name)
    FileUtils.mkdir_p(File.dirname(path))
    File.binwrite(path, text)
    File.chmod(0o644, path)
  end

  # The one pinned source called name, whose directory ends in its digest.
  def external(name)
    found = Dir.glob(File.join(built("external"), "#{name}-*"))
    return found.first if found.size == 1

    raise Refused, "#{built('external')} has #{found.size} directories of #{name}: one is needed"
  end

  # The files with a part's terms, as one.
  def terms(part)
    places = { "here" => __dir__, "toolchain" => @options.fetch(:toolchain) }
    Notices.terms(part.terms.map do |path|
      place, rest = path.split("/", 2)
      [path.delete_prefix("here/notices/"), File.binread(File.join(places[place] || external(place), rest))]
    end)
  end

  def self.main(argv)
    options = { program: {} }
    parser = OptionParser.new
    names = %i[commit machine epoch system packages toolchain ocaml build]
    names.each { |name| parser.on("--#{name} VALUE") { options[name] = _1 } }
    parser.on("--program PATH=FILE", /\A([^=]+)=(.+)\z/) { |_, path, from| options[:program][path] = from }
    parser.parse!(argv)
    missing = names - options.keys
    abort "archive: missing --#{missing.join(' --')}" unless missing.empty? && argv.empty?
    abort "archive: only macOS has an archive so far" unless RUBY_PLATFORM.include?("darwin")

    archive = new(options)
    found = archive.make
    abort found.map { "archive: #{_1}" }.join("\n") unless found.empty?
    puts "#{Digest::SHA256.file(archive.file).hexdigest}  #{archive.file}"
  rescue Refused, OptionParser::ParseError, SystemCallError => e
    abort "archive: #{e.message}"
  end
end

Archive.main(ARGV) if $PROGRAM_NAME == __FILE__
