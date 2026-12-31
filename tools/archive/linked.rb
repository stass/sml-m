# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "open3"
require_relative "findings"

# What a firmware was linked from, read from its linker's map and from ninja's records
# of the builds that made its objects: the source files with every header that each
# read, and the libraries that came compiled.  A header may have given nothing but a
# declaration, so the list can hold more than what the firmware has of others, and
# never less: an object whose source is not found is refused.
class Linked
  # What an output section of the map is called when it reaches no board.
  NOT_LOADED = /\A(?:\.debug|\.comment|\.ARM\.attributes|\.riscv\.attributes|\.symtab|\.shstrtab|\.strtab|\.stab|\.rel|\/DISCARD\/)/
  # GNU ld's map: where its account of the memory begins, an output section, and a
  # part of one, whose name can stand on a line of its own before it.
  GNU_START = "Linker script and memory map"
  GNU_OUTPUT = /\A([^\s*(][^\s(]*)(?:\s|\z)/
  GNU_INPUT = /\A \S*\s+0x\h+\s+0x(\h+)\s+(\S.*\.(?:o|obj|a\([^)]*\)))\z/
  # lld's, whose columns are two addresses, the size, the alignment and the names.
  LLD_START = /\A\s*VMA\s+LMA\s+Size\s+Align\s+Out\s+In\s+Symbol$/
  LLD_OUTPUT = /\A\s*\h+\s+\h+\s+\h+\s+\d+ (\S+)$/
  LLD_INPUT = %r{\A\s*\h+\s+\h+\s+(\h+)\s+\d+ {9}([^<\s].*):\([^)]*\)\z}
  # That of lld for WebAssembly, where what has no address has a dash.
  WASM_START = /\A\s*Addr\s+Off\s+Size\s+Out\s+In\s+Symbol$/
  WASM_OUTPUT = /\A\s*(?:-|\h+)\s+\h+\s+\h+ (\S+)$/
  WASM_INPUT = %r{\A\s*(?:-|\h+)\s+\h+\s+(\h+) {9}([^<\s].*):\([^)]*\)\z}
  MEMBER = /\A(.+\.a)\(([^)]+)\)\z/
  # A compiler's own headers are types and its built-in operations.
  COMPILERS_OWN = %r{/lib/(?:clang|gcc/[^/]+)/[^/]+/include(?:-fixed)?/}

  attr_reader :files, :libraries

  # map is the linker's of one firmware, in the directory of its build.
  def initialize(map)
    @home = build_around(map) or raise Refused, "no build made #{map}"
    @builds = Hash.new { |all, directory| all[directory] = Build.new(directory) }
    objects = Linked.objects(File.read(map))
    raise Refused, "#{map} names no object" if objects.empty?

    built, @libraries = resolved(objects)
    @files = built.flat_map { |directory, names| @builds[directory].sources(names) }
                  .uniq.grep_v(COMPILERS_OWN).sort
  end

  # What path, a file that a build made, was made from: what the compiler read for it, or
  # the inputs of its rule.  Empty where no build accounts for it.
  def inputs(path)
    directory = build_around(path) or return []
    @builds[directory].inputs(path.delete_prefix("#{directory}/")).grep_v(COMPILERS_OWN)
  end

  # The objects of the map that the firmware has bytes of, as the linker names them.
  def self.objects(map)
    lines = map.lines(chomp: true)
    if (start = lines.index(GNU_START))
      loaded(lines.drop(start + 1), GNU_OUTPUT, GNU_INPUT)
    elsif lines.first&.match?(LLD_START)
      loaded(lines.drop(1), LLD_OUTPUT, LLD_INPUT)
    elsif lines.first&.match?(WASM_START)
      loaded(lines.drop(1), WASM_OUTPUT, WASM_INPUT)
    else
      raise Refused, "a map of no linker that is known"
    end
  end

  def self.loaded(lines, output, input)
    skipped = false
    lines.filter_map do |line|
      if (name = line[output, 1])
        skipped = name.match?(NOT_LOADED)
        next
      end
      size, object = line.match(input)&.captures
      object if size && !skipped && !size.hex.zero?
    end.uniq
  end
  private_class_method :loaded

  private

  # The directory of the build that made path, the nearest one around it.
  def build_around(path)
    directory = File.dirname(File.expand_path(path))
    until File.file?(File.join(directory, "build.ninja"))
      above = File.dirname(directory)
      return if above == directory

      directory = above
    end
    directory
  end

  # The objects by the build that made each, and the libraries that none made.
  def resolved(objects)
    built = Hash.new { |all, directory| all[directory] = [] }
    libraries = objects.filter_map do |object|
      archive, member = object.match(MEMBER)&.captures
      path = File.expand_path(archive || object, @home)
      directory = build_around(path)
      next path unless directory

      name = path.delete_prefix("#{directory}/")
      built[directory].concat(member ? @builds[directory].members(name, member) : [name])
      nil
    end
    [built, libraries.uniq.sort]
  end

  # One directory that ninja builds in, by ninja's own records.
  class Build
    def initialize(directory) = @directory = directory

    # The objects called member that archive was made of.
    def members(archive, member)
      found = rule_inputs(archive).select { File.basename(_1) == member }
      raise Refused, "#{@directory} does not say what #{member} of #{archive} was made from" if found.empty?

      found
    end

    # What the compiler read for each of objects.
    def sources(objects)
      objects.uniq.flat_map do |object|
        read = records[object] or raise Refused, "#{@directory} does not say what #{object} was made from"
        read
      end
    end

    # The files that the one called name was made from.
    def inputs(name) = records[name] || rule_inputs(name).map { File.expand_path(_1, @directory) }

    private

    # The inputs of the rule for name, but for those that only have to be there first.
    def rule_inputs(name)
      @inputs ||= Hash.new do |all, wanted|
        lines = ninja("query", wanted).lines(chomp: true)
        all[wanted] = lines.drop_while { !_1.start_with?("  input:") }.drop(1).take_while { _1.start_with?("    ") }
                           .map(&:strip).reject { _1.start_with?("||") }.map { _1.delete_prefix("| ") }
      end
      @inputs[name]
    end

    # Ninja's record of every object: a line with its name, and then its files.
    def records
      @records ||= ninja("deps").split("\n\n").to_h do |block|
        name, *files = block.lines(chomp: true)
        [name[/\A(.*): #deps \d+/, 1], files.map { File.expand_path(_1.strip, @directory) }]
      end
    end

    def ninja(tool, *arguments)
      out, err, status = Open3.capture3("ninja", "-C", @directory, "-t", tool, *arguments)
      raise Refused, "ninja -t #{tool} in #{@directory}: #{err.strip}" unless status.success?

      out
    end
  end
  private_constant :Build
end
