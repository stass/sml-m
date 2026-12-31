#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "digest"
require "etc"
require "fileutils"
require "open3"
require "optparse"
require "socket"
require "tmpdir"
require_relative "findings"
require_relative "firmware_parts"
require_relative "mac_map"
require_relative "notices"
require_relative "parts"
require_relative "tar_file"
require_relative "../gen/fonts"
require_relative "../zephyr/inputs"

# Makes the archive that a person downloads for one platform, from parts that are
# built already:
#
#   ruby archive.rb --commit COMMIT --machine MACHINE --epoch SECONDS
#       --system VERSION --program PATH=FILE,MAP... --packages FILE
#       --findlib FILE --toolchain DIR --opam DIR --firmware DIR... --build DIR
#
# --commit    what the archive was made from, which its name states
# --machine   the processor that it is for, as uname -m has it
# --epoch     the time that every file in it bears, in seconds since 1970
# --system    the oldest macOS that it is for
# --program   a program or a library, FILE, which the archive has at PATH, and the linker's
#             map of it
# --packages  dune's description of what each part of the compiler is linked with
# --findlib   the program that says what a package of OCaml's brings with it, ocamlfind
# --toolchain the Arm toolchain, whose libraries are part of the firmware
# --opam      the root of opam's with the OCaml that built smlmc
# --firmware  a directory with the files of some boards' firmware, and in its list MAPS
#             the linker's map of each
# --build     the build directory: the pinned sources are in its external/, and the
#             archive goes to its archive/, in place of an earlier one
#
# Refuses with a line for each finding (findings.rb) and then leaves no archive.
# The programs are read with otool, which macOS alone has, so the script refuses any
# other system; the rest of it is the same everywhere.
class Archive
  ROOT = File.expand_path("../..", __dir__)
  # The files of the tree that go in as they are, each under its own path.  The page
  # on locality is about the rules and not for a person who writes programs.
  TREE = %w[LICENSE basis/*.sml libraries/**/*.{sml,toml} examples/**/*.{sml,toml}
            docs/guide/*.md docs/{microbit,dongle,nrf54l15,rp2350,t-deck,download,smlm}.md docs/language/*.md
            docs/language/pictures/*.svg].freeze
  LEFT_OUT = %w[docs/language/locality.md].freeze
  LIST = "SHA256SUMS"
  MAPS = "MAPS"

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
    paths = [Dir.home, ROOT, *@options.values_at(:build, :toolchain, :opam)]
    names = [Etc.getpwuid.name, Socket.gethostname[/\A[^.]+/]].map do |name|
      /(?<![A-Za-z0-9])#{Regexp.escape(name)}(?![A-Za-z0-9@])/n
    end
    [*paths, *paths.map { File.realpath(_1) }, *PLACES, *names].uniq
  end

  private

  def built(part) = File.join(@options.fetch(:build), part)

  def collect
    copy(ROOT, TREE, except: LEFT_OUT)
    write("libraries/spleen/spleen.sml", Gen::Fonts.source(File.join(ROOT, "libraries/spleen")))
    @options.fetch(:program).each { |path, (from, _)| place(from, path) }
    firmware
    copy(external("libusb"), LIBUSB, into: "source/libusb")
    copy(File.join(__dir__, "libusb"), %w[CMakeLists.txt], into: "source/libusb")
    write("README.md", readme)
    notices
  end

  def notices
    @parts = FirmwareParts.new(@maps, places, Parts::ALL)
    write("NOTICE", Notices.text(@tree, Parts::ALL.to_h { [_1, where(_1)] }))
    Parts::ALL.each { |part| write(part.file, terms(part) + @parts.notices(part)) }
    @parts.names.each { |name| place(File.join(external("zephyr"), "LICENSES", "#{name}.txt"), "licenses/names/#{name}.txt") }
  end

  # The places that have a part: programs and libraries, and the firmware's files.
  def where(part) = part.where + @parts.firmwares(part).map { "firmware/#{_1}" }

  # What stands for each directory of sources in the patterns of the parts.
  def places
    pinned = Dir.glob(File.join(built("external"), "*-*")).to_h { |path| [path, File.basename(path)[/\A(.+?)-\h{64}\z/, 1]] }
    { ROOT => "ours", @options.fetch(:build) => "built", @options.fetch(:toolchain) => "toolchain" }.merge(pinned.compact)
  end

  def findings
    system = @options.fetch(:system)
    programs = @options.fetch(:program)
    [
      Findings.traces(@tree, marks),
      Findings.links(@tree),
      Findings.firmware_named(@tree),
      Findings.sourceless(@tree, Dir.glob("*", base: File.join(ROOT, "libraries"))),
      Findings.unnoticed("smlmc", packages("smlmc"), Parts::ALL.flat_map(&:packages)),
      @parts.findings,
      Parts::ALL.select { where(_1).empty? }.map { "#{_1.name} is listed, and nothing in the archive has it" },
      programs.keys.flat_map { Findings.program(@tree, _1, system:) },
      programs.flat_map { |name, (file, map)| Findings.objects(name, MacMap.new(map).linked(file), system:) },
    ].flatten
  end

  # The OCaml packages in a program, with those that each brings.
  def packages(program)
    direct = Findings.packages(File.read(@options.fetch(:packages)), program)
    command = [@options.fetch(:findlib), "query", "-recursive", "-format", "%p", *direct]
    out, err, status = Open3.capture3(*command)
    raise Refused, "#{command.join(' ')}: #{err.strip}" unless status.success?

    out.split
  end

  # The firmware's files, a list of their digests, and the map of each by its name.
  def firmware
    @maps = @options.fetch(:firmware).flat_map do |directory|
      copy(directory, %w[smlmicro-*.{uf2,hex}], into: "firmware")
      File.readlines(File.join(directory, MAPS), chomp: true).map { _1.split("\t", 2) }
    end.to_h
    directory = File.join(@tree, "firmware")
    names = Dir.children(directory).sort
    raise Refused, "the lists of the firmware's maps name other files than there are" unless names == @maps.keys.sort

    write("firmware/#{LIST}", names.map { "#{Digest::SHA256.file(File.join(directory, _1)).hexdigest}  #{_1}\n" }.join)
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

  # The one pinned source called name, whose directory ends in its digest. Of Zephyr
  # and its modules the ESP32-S3's builds have releases of their own beside those that
  # the archive's firmware is made from.
  def external(name)
    pinned = ZephyrInputs::ARM.all.find { _1.name == name }&.dir(built("external"))
    return pinned if pinned && File.directory?(pinned)

    found = Dir.glob(File.join(built("external"), "#{name}-*")).grep(/#{Regexp.escape(name)}-\h{64}\z/)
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
    options = { program: {}, firmware: [] }
    parser = OptionParser.new
    names = %i[commit machine epoch system packages findlib toolchain opam build]
    names.each { |name| parser.on("--#{name} VALUE") { options[name] = _1 } }
    parser.on("--program PATH=FILE,MAP", /\A([^=]+)=(.+),(.+)\z/) { |_, path, *made| options[:program][path] = made }
    parser.on("--firmware DIR") { options[:firmware] << _1 }
    parser.parse!(argv)
    missing = names - options.keys
    abort "archive: missing --#{missing.join(' --')}" unless missing.empty? && argv.empty?
    abort "archive: only macOS has an archive so far" unless RUBY_PLATFORM.include?("darwin")

    archive = new(options)
    found = archive.make
    abort found.map { "archive: #{_1}" }.join("\n") unless found.empty?
    puts "#{Digest::SHA256.file(archive.file).hexdigest}  #{archive.file}"
  rescue Refused, Gen::Fonts::Refused, OptionParser::ParseError, SystemCallError => e
    abort "archive: #{e.message}"
  end
end

Archive.main(ARGV) if $PROGRAM_NAME == __FILE__
