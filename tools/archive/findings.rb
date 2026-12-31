# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "open3"

# What keeps an archive from being made: a part that is missing.
Refused = Class.new(StandardError)

# What is wrong with the tree of an archive, each finding a line.
module Findings
  # Where macOS itself has its libraries.
  SYSTEM = %w[/usr/lib/ /System/Library/].freeze
  BESIDE = "@rpath/"
  # A block of a UF2 file: its length, where its bytes for the board begin, and how
  # many they are.
  UF2_BLOCK = 512
  UF2_HEAD = 32
  UF2_BYTES = 256
  # The data of a line of a HEX file: behind its length, address and type, before its sum.
  HEX_DATA = /^:\h{6}00(\h*)\h\h\s*$/
  # The ways a page names another file: a link, a link's address on a line of its
  # own, and the HTML of a link or a picture.
  LINKS = [/\]\(([^)#\s]+)/, /^ *\[[^\]]+\]: *([^#\s]+)/, /(?:href|src)="([^"#]+)"/].freeze
  FIRMWARE = /smlmicro-\d[\w.-]*\.(?:uf2|hex)\b/
  # In dune's description, a part of the compiler: its names, the packages that it
  # is linked with, and the parts.
  STANZA = /\(names\s+\(([^)]*)\)\).*?\(external_deps\s+(\(.*?\))\)\s+\(internal_deps\s+(\(.*?\))\)\)/m

  module_function

  # The files that hold one of marks, texts or patterns.
  def traces(tree, marks)
    files(tree).flat_map do |name|
      bytes = held(File.join(tree, name))
      marks.filter_map do |mark|
        at = bytes.index(mark.is_a?(Regexp) ? mark : mark.b) or next
        around = bytes.byteslice([at - 20, 0].max, 100).scan(/[\x20-\x7e]+/n).max_by(&:size)
        "#{name} names this machine or its user: #{around}"
      end
    end
  end

  # A file's bytes; those of a UF2 or a HEX file are what its blocks or lines bring to the
  # board, one after the other, since a text can go on from one to the next.
  def held(path)
    bytes = File.binread(path)
    case File.extname(path)
    when ".uf2" then (0...bytes.bytesize).step(UF2_BLOCK).map { bytes.byteslice(_1 + UF2_HEAD, UF2_BYTES) }.join
    when ".hex" then [bytes.scan(HEX_DATA).join].pack("H*")
    else bytes
    end
  end

  # The links of the pages to files that the archive does not have.
  def links(tree)
    files(tree).grep(/\.md\z/).flat_map do |name|
      page = File.read(File.join(tree, name))
      LINKS.flat_map { page.scan(_1) }.flatten.uniq.filter_map do |target|
        next if target.match?(/\A[a-z]+:/)

        path = File.join(File.dirname(name), target)
        "#{name} links to #{target}, which is not in the archive" unless within?(tree, path)
      end
    end
  end

  # The files of a firmware that a page names and the archive does not have, as after a
  # release's change of their names.
  def firmware_named(tree)
    files(tree).grep(/\.md\z/).flat_map do |name|
      named = File.read(File.join(tree, name)).scan(FIRMWARE).uniq
      named.reject { within?(tree, File.join("firmware", _1)) }.map { "#{name} names #{_1}, which is not in firmware/" }
    end
  end

  # Those of the libraries whose source the archive does not have, and so neither a notice
  # that the source holds: a source may be made by the build, where no pattern finds it.
  def sourceless(tree, libraries)
    paths = libraries.sort.map { |name| "libraries/#{name}/#{name}.sml" }
    paths.reject { within?(tree, _1) }.map { "#{_1} is not in the archive" }
  end

  # The packages that program is linked with by dune's description, itself or through a
  # part of ours.  dune leaves out a part that is linked with nothing, and does not say
  # what a package itself brings with it.
  def packages(description, program)
    parts = description.scan(STANZA).each_with_object(Hash.new([[], []])) do |(names, *linked), all|
      names.split.each { |name| all[name] = linked.map { |text| text.scan(/\(([^\s()]+) required\)/).flatten } }
    end
    raise Refused, "dune does not describe #{program}" unless parts.key?(program)

    seen = [program]
    seen.each { |name| seen.concat(parts[name].last - seen) }
    seen.flat_map { parts[_1].first }.uniq
  end

  # The packages that program is linked with, those that others bring among them, and that
  # no notice covers.
  def unnoticed(program, packages, known)
    (packages - known).map { "#{program} is linked with #{_1}, whose notice the archive does not have" }
  end

  # Of a program or a library: what it loads from elsewhere, and that it was built for
  # a later system than the archive is for.
  def program(tree, name, system:)
    path = File.join(tree, name)
    foreign = loaded(otool("-L", path)).reject { from_system?(_1) || beside?(tree, _1) }
    foreign.map { "#{name} loads #{_1}, which is not in the archive" } +
      late(name, built_for(otool("-l", path)), system:)
  end

  # Of what a program was linked from, files with the names of its objects in each
  # (MacMap), the first object of each that was built for a later system than the archive
  # is for.  The linker only warns of one, and the program states the earlier system.
  def objects(name, linked, system:)
    linked.filter_map do |file, members|
      answer = otool("-l", file)
      said = members.empty? ? { file => built_for(answer) } : built_by_member(answer, file, members)
      said.flat_map { |object, built| late("#{object}, a part of #{name},", built, system:) }.first
    end
  end

  # The versions of each of members, objects of a library, in otool -l's answer about it.
  # Two objects of one library can have the same name, and then the versions are of both.
  def built_by_member(answer, library, members)
    said = answer.split(/^#{Regexp.escape(library)}\((.+)\):$/).drop(1).each_slice(2).group_by(&:first)
    members.uniq.to_h { |member| ["#{library}(#{member})", said.fetch(member, []).flat_map { built_for(_1.last) }.uniq] }
  end

  # What is wrong with a file that was built for the versions built.
  def late(name, built, system:)
    return ["#{name} does not say which macOS it was built for"] if built.empty?

    latest = built.max_by { Gem::Version.new(_1) }
    return [] unless Gem::Version.new(latest) > Gem::Version.new(system)

    ["#{name} was built for macOS #{latest}, and the archive is for #{system}"]
  end

  # The libraries in otool -L's answer, whose first line is the file itself.
  def loaded(answer) = answer.lines.drop(1).map { _1.strip.sub(/ \(compatibility version .*\z/, "") }

  # The versions in otool -l's answer, one for each object: old compilers wrote them in a
  # command of its own for macOS.
  def built_for(answer)
    answer.scan(/^\s+minos (\S+)$|LC_VERSION_MIN_MACOSX\n\s+cmdsize \d+\n\s+version (\S+)$/).flatten.compact.uniq
  end

  def from_system?(library) = SYSTEM.any? { library.start_with?(_1) }

  def beside?(tree, library)
    library.start_with?(BESIDE) && within?(tree, File.join("lib", library.delete_prefix(BESIDE)))
  end

  # Whether path, relative to tree, names a file or a directory in it, by the very
  # letters: a file system may take capital and small ones for the same.
  def within?(tree, path)
    root = File.expand_path(tree)
    wanted = File.expand_path(path, root)
    files(tree).any? { |name| "#{root}/#{name}".then { _1 == wanted || _1.start_with?("#{wanted}/") } }
  end

  def files(tree) = Dir.glob("**/*", File::FNM_DOTMATCH, base: tree).select { File.file?(File.join(tree, _1)) }.sort

  def otool(option, path)
    out, err, status = Open3.capture3("otool", option, path)
    raise Refused, "otool cannot read #{path}: #{err.strip}" unless status.success?

    out
  end
end
