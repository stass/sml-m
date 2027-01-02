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
require_relative "firmware_parts"
require_relative "mac_map"
require_relative "notices"
require_relative "packages"
require_relative "parts"
require_relative "places"
require_relative "tar_file"
require_relative "../gen/fonts"

# The pages have letters that are not ASCII, whatever the locale is.
Encoding.default_external = Encoding::UTF_8

# Makes the archive that a person downloads for one platform, from parts that are
# built already:
#
#   ruby archive.rb --commit COMMIT --machine MACHINE --epoch SECONDS
#       --system VERSION --program PATH=FILE,MAP... --packages FILE
#       --ocaml DIR --toolchain DIR --opam DIR --firmware DIR... --build DIR
#
# --commit    what the archive was made from, which its name states
# --machine   the processor that it is for, as uname -m has it
# --epoch     the time that every file in it bears, in seconds since 1970
# --system    the oldest macOS that it is for
# --program   a program or a library, FILE, which the archive has at PATH, and the linker's
#             map of it
# --packages  dune's description of the directory of smlmc (packages.rb)
# --ocaml     the directory of OCaml's library, whose license is among its documents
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
            docs/guide/*.md docs/{boards,pico,pico2,interstate75w,microbit,t-deck,dongle,nrf54l15}.md
            docs/{download,tried,smlm}.md docs/language/*.md docs/pictures/*.svg docs/language/pictures/{,games/}*.svg].freeze
  LEFT_OUT = %w[docs/language/locality.md].freeze
  LIST = "SHA256SUMS"
  MAPS = "MAPS"

  INTRODUCTION = <<~TEXT
    SML/M and what is in this archive

    Whoever passes on a program built with smlmc, or a firmware with SML/M in it,
    passes on the notices of the first part of this file, for instance in the
    product's documentation. A firmware holds parts of others as well: those that the
    list at the end places in its file in firmware/.
  TEXT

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
    @packages = Packages.new(File.read(@options.fetch(:packages)), "smlmc", @options.fetch(:ocaml))
    @places = Places.new(@options.fetch(:build), @packages, toolchain: @options.fetch(:toolchain))
    copy(ROOT, TREE, except: LEFT_OUT)
    write("libraries/spleen/spleen.sml", Gen::Fonts.source(File.join(ROOT, "libraries/spleen")))
    @options.fetch(:program).each { |path, (from, _)| place(from, path) }
    firmware
    copy(@places.external("libusb"), LIBUSB, into: "source/libusb")
    copy(File.join(__dir__, "libusb"), %w[CMakeLists.txt], into: "source/libusb")
    write("README.md", readme)
    notices
  end

  def notices
    @parts = FirmwareParts.new(@maps.transform_values { Linked.new(_1) }, @places.sources, Parts::ALL)
    write("NOTICE", Notices.text(INTRODUCTION, @tree, Parts::ALL.to_h { [_1, where(_1)] }, &:file))
    Parts::ALL.each { |part| write(part.file, @places.terms(part) + @parts.notices(part, texts: "names")) }
    @parts.names.each { |name| place(File.join(@places.external("zephyr"), "LICENSES", "#{name}.txt"), "licenses/names/#{name}.txt") }
  end

  # The places that have a part: programs and libraries, and the firmware's files.
  def where(part) = part.where + @parts.firmwares(part).map { "firmware/#{_1}" }

  def findings
    system = @options.fetch(:system)
    programs = @options.fetch(:program)
    [
      Findings.traces(@tree, marks),
      Findings.dated(@tree),
      Findings.links(@tree),
      Findings.firmware_named(@tree),
      Findings.unlisted(@tree, "docs/tried.md"),
      Findings.sourceless(@tree, Dir.glob("*", base: File.join(ROOT, "libraries"))),
      Findings.unnoticed("smlmc", @packages.names, Parts::ALL),
      @parts.findings,
      Parts::ALL.select { where(_1).empty? }.map { "#{_1.name} is listed, and nothing in the archive has it" },
      programs.keys.flat_map { Findings.program(@tree, _1, system:) },
      programs.flat_map { |name, (file, map)| Findings.objects(name, MacMap.new(map).linked(file), system:) },
    ].flatten
  end

  # The firmware's files, a list of their digests, and the map of each by its name.
  def firmware
    @maps = @options.fetch(:firmware).flat_map do |directory|
      copy(directory, %w[smlmicro-*.{uf2,hex,bin}], into: "firmware")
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

  def self.main(argv)
    options = { program: {}, firmware: [] }
    parser = OptionParser.new
    names = %i[commit machine epoch system packages ocaml toolchain opam build]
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
