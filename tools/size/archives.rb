# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "open3"

# The size report of the runtime: the code and constant data, in bytes, of each
# runtime archive that the device builds made, by port and dispatch strategy,
# with the interpreter's part and with the count of the floating-point helpers
# that the archive leaves to a firmware's link.
#
#   ruby archives.rb LLVM-SIZE BUILDS
#
# BUILDS holds a build directory for each port that was configured, whose
# runtime_archives.txt names its archives and float_helpers_list.txt its list of
# helpers (runtime/test/link_check.cmake). Each
# is first brought up to date with the sources, so every figure is of the tree
# as it stands; one that does not build ends the report. A port with a toolchain
# file and no build directory is named as not configured. What a firmware links of
# an archive is less, and its helpers come on top.
module ArchiveSizes
  Error = Class.new(StandardError)

  PORTS = File.expand_path("../../runtime/ports", __dir__)
  INTERPRETER = /\Ainterp\.c\.o/
  # A member's line of llvm-size: text, data, bss, their sum twice, its name.
  MEMBER = /\A\s*(?<text>\d+)\s+(?<data>\d+)\s+(?<bss>\d+)\s+\d+\s+\h+\s+(?<name>\S+) \(ex /

  Row = Data.define(:port, :strategy, :bytes, :interpreter, :helpers)

  module_function

  # A port has its toolchain file in its directory, or one for each of its chips
  # in the chip's, by whose name the chip's build goes.
  def ports(root) = Dir.glob("{*,*/*}/toolchain.cmake", base: root).map { File.basename(File.dirname(_1)) }.sort

  # The rows of port, or none when it has no build directory. update brings
  # files of a build directory up to date.
  def rows(port, builds:, size:, update:)
    build = File.join(File.expand_path(builds), port)
    list = File.join(build, "runtime_archives.txt")
    return [] unless File.file?(list)

    archives = File.readlines(list, chomp: true).map { _1.split(" ", 2) }
    update.call(build, archives.map { |_, archive| archive.delete_prefix("#{build}/") })
    archives.map do |strategy, archive|
      members = members(archive, size)
      interpreter = members.select { |name, _| INTERPRETER.match?(name) }.sum(&:last)
      Row.new(port:, strategy:, bytes: members.sum(&:last), interpreter:, helpers: helpers(build))
    end
  end

  def make(build, files)
    out, status = Open3.capture2e("cmake", "--build", build, "--target", *files)
    raise Error, "the archives of #{build} do not build:\n#{out}" unless status.success?
  end

  # Each member of archive with its bytes.
  def members(archive, size)
    out, err, status = Open3.capture3(size, archive)
    raise Error, "#{size} #{archive} failed: #{err}" unless status.success?

    members = out.lines.drop(1).map do |line|
      m = MEMBER.match(line) or raise Error, "unrecognized line of #{size}: #{line}"
      [m[:name], m[:text].to_i + m[:data].to_i + m[:bss].to_i]
    end
    raise Error, "#{archive} has no interpreter" unless members.any? { |name, _| INTERPRETER.match?(name) }

    members
  end

  # How many helpers the list of a build names; a build without one has none.
  def helpers(build)
    named = File.join(build, "float_helpers_list.txt")
    File.file?(named) ? File.readlines(File.read(named).chomp).grep(/\A[^#\s]/).size : 0
  end

  def report(builds, size, root: PORTS, update: method(:make))
    lines = [format("%-22s %10s %12s %14s", "runtime archive, bytes", "all", "interpreter", "float helpers")]
    ports(root).each do |port|
      rows = rows(port, builds:, size:, update:)
      lines << format("%-22s %s", port, "not configured") if rows.empty?
      rows.each do |row|
        lines << format("%-22s %10d %12d %14d", "#{port} #{row.strategy}", row.bytes, row.interpreter, row.helpers)
      end
    end
    lines << "The helpers are a count: a firmware's link gives them, and no archive holds them."
  end

  def main(argv)
    abort "usage: ruby archives.rb LLVM-SIZE BUILDS" unless argv.size == 2

    puts report(argv[1], argv[0])
  rescue Error, SystemCallError => e
    abort "size report: #{e.message}"
  end
end

ArchiveSizes.main(ARGV) if $PROGRAM_NAME == __FILE__
