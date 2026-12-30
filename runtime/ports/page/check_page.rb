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
# With NODE and MODULES, the directory of the board's WebAssembly modules, NODE runs
# each image in the module too (web/test/page_runner.mjs), whose output must be the same to the
# byte, and looks at the module itself (web/test/check_module.mjs).
#
# Seeded faults, which must be found: a level inverted at the port, in the native build
# and in the module, and a run that goes past its grant.
#
# Prints a line for each failure and exits 1 if there was any.

require "fileutils"
require "timeout"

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
    told("an image with one bit changed", file("changed", bytes), 5, REFUSED)
    told("no image", file("zeros", "\0" * ROOM), 5, REFUSED)
    told("an image that is too large", file("large", "\0" * (ROOM + 1)), 5, "too_large\n")
    told("a contact that the board has not", built("elsewhere", File.read("#{BLINK}.sml"), pin: "GP23"), 5, NO_DEVICE)
    told("more memory than the board has", built("held", File.read("#{BLINK}.sml"), more: HELD), 5, NO_MEMORY)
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

  private

  def wrong(what, message)
    @failures += 1
    puts "#{what}: #{message}"
  end

  def hex(text) = text.unpack1("H*")

  def told(what, image, runs, expected)
    seen = run(what, image, runs)
    wrong(what, "expected\n#{expected}and got\n#{seen}") unless seen == expected
  end

  def found_out(fault, seen, right)
    wrong("#{fault}, seeded", "not found out:\n#{seen}") if seen == right || !seen.start_with?("start 0\n")
  end

  # What a page sees of the image, which is the same natively and in the module.
  def run(what, image, runs)
    seen = native(image, runs)
    return seen unless @node

    there = in_module(image, runs)
    wrong(what, "natively\n#{seen}and in the module\n#{there}") unless there == seen
    seen
  end

  def native(image, runs, seed = "")
    output(File.join(@runners, "page_runner#{seed}"), image, GRANT.to_s, runs.to_s)
  end

  def in_module(image, runs, seed = "")
    output(@node, File.join(IN_NODE, "page_runner.mjs"), File.join(@modules, "page#{seed}.wasm"),
           image, GRANT.to_s, runs.to_s)
  end

  def file(name, bytes)
    path = File.join(@work, "#{name}.img")
    File.binwrite(path, bytes)
    path
  end

  # The image of the program, whose LED is on the contact pin.
  def built(name, program, pin: "GP15", more: "")
    toml, sml, image = %w[toml sml img].map { File.join(@work, "#{name}.#{_1}") }
    File.write(toml, "[devices]\nled = \"#{pin}\"\n#{more}")
    File.write(sml, program)
    said = output(@smlmc, "build", toml, sml, image)
    abort("#{name} is not built: #{said}") unless File.exist?(image)
    image
  end

  # What the command writes, and how it ended where that was not well.
  def output(*command)
    IO.pipe do |from, to|
      pid = Process.spawn(*command, in: File::NULL, out: to, err: to)
      to.close
      said = read_within(from, pid)
      status = Process.wait2(pid).last
      status.success? ? said : "#{said}#{status}\n"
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
check.never_waits
check.speaks
check.module_itself if ARGV.size == 5
exit(check.failures.zero? ? 0 : 1)
