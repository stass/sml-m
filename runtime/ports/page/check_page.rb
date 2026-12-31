#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# check_page.rb SMLMC RUNNERS WORK [NODE MODULES]
#
# Programs on the board that a page draws. SMLMC builds each, and page_runner, which
# is in the directory RUNNERS, says what a page would see of it: which level a pin
# has and when, how bright its light was, and what the program said. The pins of
# examples/blink are told line by line, and so is every image that the board refuses.
#
# Of each fault of compiler/test/end_to_end/fault_lines.rb the board says what the smlm
# beside SMLMC does, and of a refusal what smlm says at the line of the project file.
#
# With NODE and MODULES, the directory of the board's WebAssembly modules, NODE runs
# each image in the module too (web/test/page_runner.mjs), whose output must be the same to the
# byte, looks at the module itself (web/test/check_module.mjs), and hands the module
# every forbidden sample of the verifier's suites (web/test/page_forbidden.mjs).
#
# Seeded faults, which must be found: a level inverted at the port and one word of smlm's
# changed, each in the native build and in the module, a run that goes past its grant, and
# a module that loads without judging.
#
# Prints a line for each failure and exits 1 if there was any.

require "fileutils"
require "timeout"

require_relative "../../../compiler/test/end_to_end/fault_lines"

class PageCheck
  BLINK = File.expand_path("../../../examples/blink/blink", __dir__)
  IN_NODE = File.expand_path("../../../web/test", __dir__)
  SECONDS = 60
  GRANT = 2000
  # The most bytes of an image that the board has room for.
  ROOM = 256 * 1024
  # The answers of a start (page.h).
  REFUSED = "start 2\n"
  NO_DEVICE = "start 4\n"
  NO_MEMORY = "start 5\n"

  BLINKS = <<~LINES
    start 0
    0 pin 15 high
    1 light 15 1000
    250002 pin 15 low
    250003 light 15 0
    500004 pin 15 high
    500005 light 15 1000
    500005 waits
    500005 stopped
    500005 pin 15 released
    501005 light 15 0
  LINES
  # A pin that changes without rest: what a page sees is the level behind each grant.
  RESTLESS = <<~SML
    fun turn (led, high) = (Pin.set (led, high); turn (led, not high))
    fun main {led : Pin.output} = turn (led, true)
  SML
  # A short line, one of no bytes and one that is cut, a pause, and then more than the
  # board keeps between two runs.
  SPEAKS = <<~SML
    fun again (text, 0) = Log.line text
      | again (text, n) = (Log.line text; again (text, n - 1))
    fun main {led : Pin.output} =
      (Log.line "hello";
       Log.line "";
       Log.line "#{"0123456789" * 11}";
       Process.sleep (Time.fromMilliseconds 1);
       again ("more", 400))
  SML
  HELD = <<~TOML
    [[process]]
    name = "main"
    entry = "main"
    start = 1
    stack_bytes = 1024
    heap_space_bytes = 200000
    scratch_bytes = 1024
  TOML

  # smlm's words for the last two, at the lines of the project files that are built here.
  NOT_THERE = <<~WORDS
    > elsewhere.toml:2: led = "GP23": this board has no output pin GP23. It has: #{(0..22).map { "GP#{_1}" }.join(" ")} GP26 A0 GP27 A1 GP28 A2 LED
    > The board runs no program until this is put right.
  WORDS
  TOO_LARGE = <<~WORDS
    > held.toml:8: heap_space_bytes = 200000: the program needs more memory than this board has, and this is its largest size.
    > The board runs no program until this is put right.
  WORDS

  attr_reader :failures

  def initialize(smlmc, runners, work, node = nil, modules = nil)
    @smlmc = smlmc
    @runners = runners
    @work = work
    @node = node
    @modules = modules
    @failures = 0
    FileUtils.rm_rf(work)
    FileUtils.mkdir_p(work)
  end

  def blinks
    image = built("blink", File.read("#{BLINK}.sml"))
    told("blink", image, 5, BLINKS)
    found_out("a level inverted", native(image, 5, "_seed_inverted"), BLINKS)
    found_out("a level inverted in the module", in_module(image, 5, "_seed_inverted"), BLINKS) if @node
  end

  def refuses
    image = built("blink", File.read("#{BLINK}.sml"))
    bytes = File.binread(image)
    bytes.setbyte(bytes.size / 2, bytes.getbyte(bytes.size / 2) ^ 1)
    refused("an image with one bit changed", file("changed", bytes))
    refused("no image", file("zeros", "\0" * ROOM))
    told("an image that is too large", file("large", "\0" * (ROOM + 1)), 5, "too_large\n")
    told("a contact that the board has not", built("elsewhere", File.read("#{BLINK}.sml"), pin: "GP23"), 5,
         NO_DEVICE + NOT_THERE, project: "elsewhere")
    told("more memory than the board has", built("held", File.read("#{BLINK}.sml"), more: HELD), 5,
         NO_MEMORY + TOO_LARGE, project: "held")
  end

  # The words on each fault are those of smlm, which is beside smlmc.
  def faults
    FaultLines::PROGRAMS.each do |name, (text, fault)|
      image = built(name, text, toml: "")
      expected = said_by_smlm(image, fault)
      seen = run("the fault #{name}", image, 1000)
      wrong("the fault #{name}", "smlm says\n#{expected}and the board\n#{seen}") unless words(seen) == expected
      next unless name == "division"

      start = "#{name}.sml:"
      found_out("a word changed", words(native(image, 1000, "_seed_one_word")), expected, start:)
      next unless @node

      found_out("a word changed in the module", words(in_module(image, 1000, "_seed_one_word")), expected, start:)
    end
  end

  def never_waits
    image = built("restless", RESTLESS)
    seen = run("a program that never waits", image, 50)
    levels = seen.scan(/^\d+ pin 15 (?:low|high)$/).size
    wrong("a program that never waits", "#{levels} levels in 50 runs:\n#{seen}") unless levels > 5
    ends = "50000 runs\n50000 stopped\n50000 pin 15 released\n"
    wrong("a program that never waits", "it was not stopped:\n#{seen}") unless seen.include?(ends)
    found_out("a run past its grant", native(image, 50, "_seed_whole_run"), seen)
  end

  def speaks
    seen = run("a program that speaks", built("speaks", SPEAKS), 200)
    said = seen.scan(/^\d+ said (.*)$/).flatten
    first = [hex("hello"), "-", "#{hex("0123456789" * 10)} cut"]
    more = said.drop(3)
    lost = seen.scan(/^\d+ lost (\d+)$/).sum { |(count)| Integer(count) }
    return if said.first(3) == first && more.uniq == [hex("more")] && lost.positive? && more.size + lost == 401

    wrong("a program that speaks", "#{more.size} lines and #{lost} lost:\n#{seen}")
  end

  def module_itself
    said = output(@node, File.join(IN_NODE, "check_module.mjs"), File.join(@modules, "page.wasm"))
    wrong("the module", said) unless said.empty?
  end

  # Every forbidden sample is refused in the module, and by the rule that it breaks in the
  # role for which it is written.  Without the verdict the loader still takes one that only
  # the verifier refuses.
  def forbids
    samples = File.join(@work, "forbidden")
    FileUtils.mkdir_p(samples)
    said = output(File.join(@runners, "page_forbidden"), samples)
    return wrong("the forbidden samples", said) unless said.empty?

    count = File.readlines(File.join(samples, "list")).size
    seen = refusals(samples, "page")
    wrong("the forbidden samples in the module", seen) unless count > 300 && seen == "#{count} samples\n"
    return if refusals(samples, "page_seed_unjudged").match?(/: start 0 /)

    wrong("a module that loads without judging, seeded", "not found out")
  end

  private

  def refusals(samples, name)
    output(@node, File.join(IN_NODE, "page_forbidden.mjs"), samples,
           *[name, "page_test_role"].map { File.join(@modules, "#{_1}.wasm") })
  end

  def wrong(what, message)
    @failures += 1
    puts "#{what}: #{message}"
  end

  def hex(text) = text.unpack1("H*")

  # What smlm itself says of the program, which is to end by the fault.
  def said_by_smlm(image, fault)
    said, status = ran(File.join(File.dirname(@smlmc), "smlm"), image)
    words = said.lines.first.to_s.chomp.split(" stopped: ", 2).last
    wrong("smlm on #{image}", said) unless status.exitstatus == FaultLines::FAILED && fault === words
    said
  end

  def words(seen) = seen.lines.filter_map { _1.delete_prefix("> ") if _1.start_with?("> ") }.join

  # The verdict's words are those of smlm, which is beside smlmc.
  def refused(what, image)
    words = output(File.join(File.dirname(@smlmc), "smlm"), image)[/ (refused: .*\n)/, 1]
    return wrong(what, "smlm does not refuse it") unless words

    told(what, image, 5, "#{REFUSED}> #{words}")
  end

  def told(what, image, runs, expected, project: nil)
    seen = run(what, image, runs, project)
    wrong(what, "expected\n#{expected}and got\n#{seen}") unless seen == expected
  end

  def found_out(fault, seen, right, start: "start 0\n")
    wrong("#{fault}, seeded", "not found out:\n#{seen}") if seen == right || !seen.start_with?(start)
  end

  # What a page sees of the image, which is the same natively and in the module; with
  # the name of its project where the board is told of that.
  def run(what, image, runs, project = nil)
    known = project ? [File.join(@work, "#{project}.project")] : []
    seen = native(image, runs, "", *known)
    return seen unless @node

    there = in_module(image, runs, "", *known)
    wrong(what, "natively\n#{seen}and in the module\n#{there}") unless there == seen
    seen
  end

  def native(image, runs, seed = "", *project)
    output(File.join(@runners, "page_runner#{seed}"), image, GRANT.to_s, runs.to_s, *project)
  end

  def in_module(image, runs, seed = "", *project)
    output(@node, File.join(IN_NODE, "page_runner.mjs"), File.join(@modules, "page#{seed}.wasm"),
           image, GRANT.to_s, runs.to_s, *project)
  end

  def file(name, bytes)
    path = File.join(@work, "#{name}.img")
    File.binwrite(path, bytes)
    path
  end

  # The image of the program, whose LED is on the contact pin unless its project file is
  # toml, and beside it what the board can be told of that file.
  def built(name, program, pin: "GP15", more: "", toml: "[devices]\nled = \"#{pin}\"\n#{more}")
    file, sml, image, places, project = %w[toml sml img places project].map { File.join(@work, "#{name}.#{_1}") }
    File.write(file, toml)
    File.write(sml, program)
    said = output(@smlmc, "build", "--debug", "--places", places, file, sml, image)
    abort("#{name} is not built: #{said}") unless File.exist?(image)
    File.write(project, "#{name}.toml\n#{File.read(places)}")
    image
  end

  # What the command writes, and how it ended where that was not well.
  def output(*command)
    said, status = ran(*command)
    status.success? ? said : "#{said}#{status}\n"
  end

  # What the command writes, and its status.
  def ran(*command)
    IO.pipe do |from, to|
      pid = Process.spawn(*command, in: File::NULL, out: to, err: to)
      to.close
      said = read_within(from, pid)
      [said, Process.wait2(pid).last]
    end
  end

  def read_within(from, pid)
    Timeout.timeout(SECONDS) { from.read }
  rescue Timeout::Error
    Process.kill(:KILL, pid)
    "nothing within #{SECONDS} s\n"
  end
end

abort("usage: check_page.rb SMLMC RUNNERS WORK [NODE MODULES]") unless [3, 5].include?(ARGV.size)
check = PageCheck.new(*ARGV)
check.blinks
check.refuses
check.faults
check.never_waits
check.speaks
if ARGV.size == 5
  check.module_itself
  check.forbids
end
exit(check.failures.zero? ? 0 : 1)
