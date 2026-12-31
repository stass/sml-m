#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "open3"
require "tmpdir"

# check_unpacked.rb ARCHIVE WORK FIRMWARE...
#
# The archive as a person has it: unpacked in an empty directory below WORK, its
# programs run with an environment that has the system's directories alone.  A project
# from smlm new is built and verified; a program without devices runs on this computer,
# and one that is wrong is found out; smlm run gives the compiler's words; picotool
# starts, with its library; the firmware's files are those of the directories FIRMWARE
# and of their list; and smlm install finds its board's file among them, which it is shown
# with one byte changed, since it then ends before it looks for a board.
#
# smlm run and smlm install without a board are tried only where no board can be: they
# would open whatever is attached, and load it.  Where a device could be one, a line says
# that this was not run.  Prints a line for each failure and exits 1 if there was any.
class CheckUnpacked
  SUM = "fun sum (0, total) = total\n  | sum (n, total) = sum (n - 1, total + n)\n\n" \
        "fun main () = if sum (100, 0) = %d then () else General.unreachable ()\n"
  NO_BOARD = "No board found. "

  def initialize(archive, work, *firmware)
    @archive = File.expand_path(archive)
    @firmware = firmware
    @work = work
    @failures = 0
  end

  def run
    Dir.mktmpdir("unpacked-", @work) do |directory|
      # A space in the path, as in many a person's directory.
      @home = File.join(directory, "a person")
      Dir.mkdir(@home)
      unpack
      project
      host
      tools
      firmware
      damaged
      no_board
    end
    @failures.zero?
  end

  private

  def unpack
    check("tar", system("/usr/bin/tar", "-xzf", @archive, "-C", @home))
    found = Dir.children(@home)
    check("one directory, named as the archive", found == [File.basename(@archive, ".tar.gz")], found)
    @root = File.join(@home, found.first)
  end

  def project
    said("smlm new", ["smlm", "new", "blink"], 0, /\AMade blink\/blink\.sml/)
    @project = File.join(@home, "blink")
    said("smlmc build of the project", %w[smlmc build blink.toml blink.sml blink.img], 0, /\A\z/, at: @project)
    image = File.join(@project, "blink.img")
    check("the project's image", File.size?(image))
  end

  # A program without devices on this computer, and the same with a wrong sum.
  def host
    fault = /(?=.*\bUnreachable\b)(?=.*sum\.sml:4:)/m
    { 5050 => [0, /\A\z/], 5051 => [123, fault] }.each do |sum, (status, words)|
      File.write(File.join(@home, "sum.sml"), format(SUM, sum))
      File.write(File.join(@home, "sum.toml"), "")
      said("smlmc build", %w[smlmc build --debug sum.toml sum.sml sum.img], 0, /\A\z/)
      said("smlm-verify", %w[smlm-verify app sum.img], 0, /\Aadmitted$/)
      said("smlm on this computer, a sum of #{sum}", %w[smlm sum.img], status, words)
    end
    path = File.join(@home, "sum.img")
    image = File.binread(path)
    image.setbyte(image.bytesize / 2, image.getbyte(image.bytesize / 2) ^ 0xFF)
    File.binwrite(path, image)
    out, status = tool(%w[smlm-verify app sum.img])
    check("smlm-verify of a changed image", status == 1, [out, status])
  end

  # What the programs find beside them, with no PATH to it: smlm run ends with the
  # compiler's words about a program that ends in its middle, which no smlmc can take,
  # and so before it looks for a board.
  def tools
    said("picotool", ["picotool", "version"], 0, /\Apicotool v2\./)
    File.write(File.join(@project, "blink.sml"), "fun main (\n")
    said("smlm run of a wrong program", ["smlm", "run"], 1, /blink\.sml:\d+:\d+: syntax error/, at: @project)
  end

  def firmware
    out, status = Open3.capture2e("shasum", "-a", "256", "-c", "SHA256SUMS", chdir: File.join(@root, "firmware"))
    check("the list of the firmware's digests", status.success?, out)
    built, carried = [@firmware, [File.join(@root, "firmware")]].map do |directories|
      directories.flat_map { Dir.glob(File.join(_1, "smlmicro-*")) }.to_h { [File.basename(_1), File.binread(_1)] }
    end
    check("the firmware's files are the build's", !built.empty? && built == carried, [built.keys, carried.keys])
  end

  # The file that smlm install takes when none is named, whole again afterwards.  Were its
  # digest not looked at, smlm would search for boards, and erase none: nobody is asked here.
  def damaged
    path, *others = Dir.glob(File.join(@root, "firmware", "smlmicro-*-t-deck.bin"))
    return check("one file for the T-Deck", false, [path, *others]) if path.nil? || others.any?

    whole = File.binread(path)
    File.binwrite(path, whole.dup.tap { _1.setbyte(100, _1.getbyte(100) ^ 1) })
    said("smlm install of a damaged file", %w[smlm install t-deck], nil, /\A#{Regexp.escape(File.realpath(path))} is damaged: .*Nothing was erased\.$/)
    File.binwrite(path, whole)
  end

  def no_board
    if attached?
      puts "check-archive: not run: smlm run and smlm install without a board, since this computer has devices that could be boards"
      return
    end
    example = File.join(@root, "examples", "blink")
    said("smlm run without a board", ["smlm", "run"], nil, /^#{Regexp.escape(NO_BOARD)}/, at: example)
    said("smlm install without a board", %w[smlm install t-deck], nil, /\ASML\/M \S+ for the T-Deck, .*^No ESP32-S3 found\. /m)
  end

  # Whether the USB has anything but hubs that a board could be, without opening it.
  def attached?
    listed, status = Open3.capture2("/usr/sbin/ioreg", "-p", "IOUSB", "-w0", "-l")
    !status.success? || !Dir.glob("/dev/{cu,tty}.usb*").empty? || listed.match?(/"idVendor" = (?!1452\b)\d+/)
  end

  # Runs a program of the archive, which is found by its path alone.
  def tool(command, at: @home)
    program = File.join(@root, "bin", command.first)
    environment = { "PATH" => "/usr/bin:/bin", "HOME" => @home, "TMPDIR" => @home }
    out, status = Open3.capture2e(environment, [program, program], *command.drop(1), chdir: at, unsetenv_others: true)
    [out, status.exitstatus]
  end

  # With no status, any but 0 will do.
  def said(what, command, status, words, at: @home)
    out, ended = tool(command, at:)
    check(what, (status.nil? ? ended != 0 : ended == status) && out.match?(words), [out, ended])
  end

  def check(what, holds, seen = nil)
    return if holds

    @failures += 1
    puts "check-archive: #{what}: #{seen.inspect}"
  end
end

if $PROGRAM_NAME == __FILE__
  abort "usage: ruby check_unpacked.rb ARCHIVE WORK FIRMWARE..." unless ARGV.size >= 3
  abort "check-archive: there is no #{ARGV[0]}: make archive makes it" unless File.file?(ARGV[0])
  exit CheckUnpacked.new(*ARGV).run
end
