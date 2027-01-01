#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# chapters.rb BIN RUNNER PAGES WORK
#
# Holds the pages that teach the language to a programmer to the programs of BIN:
# for-programmers.md and the numbered chapters of the directory PAGES.
#
# A page is its headings and its blocks, in order, and a block is one of these words:
#
#   python        what the reader knows;
#   toml [FILE]   the project file of the programs from there on;
#   sml [FILE]    a whole program, try.sml where no file is named;
#   sml from, sml to, sml without, and the same of toml
#                 a change of the program or its project file: a passage that stands there
#                 once, and what takes its place, or nothing;
#   text          what comes of it.  Where it begins with "smlmc build:", all that the compiler
#                 says; where it names a line at which a process stopped, what smlm says of that;
#                 and else the first lines that the program says, of whichever process, on the
#                 stand-in parts of RUNNER (runtime/test/app_runner.c).
#
# A change is tried on the program as the page prints it.  Changes that stand together, up to
# a text, a heading or a paragraph that begins in bold, are one.  What no text stands behind
# has to build, and to run with no fault that the page does not tell.
#
# WATCHED says what the programs do with their lights, as printed and behind the changes that a
# page puts into its words alone.  A seeded fault is a page with one change, which must be
# found, by the words behind it.  The pages' Python is not run.
#
# Run by `make check-end-to-end`.  Prints a line for each failure and exits 1 if there was any.

require "fileutils"
require "open3"
require "timeout"
require_relative "on_a_desk"

# The pages have letters that are not ASCII, whatever the locale is.
Encoding.default_external = Encoding::UTF_8

class Chapters
  PIECE = /^```([^\n]*)\n(.*?)^```$|^(#+ [^\n]*|\*\*)/m
  COMPILER = "smlmc build:"
  STOPPED = /\A\w+\.sml:\d+: the process \w+ stopped/
  SECONDS = 60

  class Wrong < StandardError; end

  # A program with its project file, and the name of both.
  Project = Data.define(:name, :toml, :sml)

  # One thing that a page has the reader try: a program, by its place among those of the page, with
  # the changes shown for it, each [KIND, PASSAGE, WHAT TAKES ITS PLACE], and the texts of what comes.
  Trial = Data.define(:printed, :place, :changes, :texts)

  def initialize(bin:, runner:, work:)
    @bin = bin
    @runner = runner
    @work = work
  end

  # What is wrong with a page, or nil.  WATCHED has for a program of the page, by its place, the
  # changes of its text to try and what judges the run of each.
  def against(page, watched)
    trials = trials_of(page)
    trials.each { |trial| try(trial) }
    printed = trials.to_h { |trial| [trial.place, trial.printed] }
    watched.each do |place, changes, how, judge|
      watch(printed.fetch(place), changes.map { |from, to| [:sml, from, to] }, how, judge)
    end
    nil
  rescue Wrong => e
    e.message
  end

  private

  def trials_of(page)
    toml = ""
    trials = []
    # Whether a further change belongs to the last trial.
    is_open = false
    page.scan(PIECE) do |word, text, mark|
      next is_open = false if mark

      case word.split
      in ["python"] then nil
      in ["text"] if trials.any?
        trials.last.texts << text
        is_open = false
      in ["toml" | "sml" => kind, "from" | "without" => how] if trials.any?
        trials << trials.last.with(changes: [], texts: []) unless is_open
        trials.last.changes << [kind.to_sym, text, ("" if how == "without")]
        is_open = true
      in ["toml" | "sml" => kind, "to"] if is_open && trials.last.changes.last in [_, _, nil]
        trials.last.changes.last[2] = text
      in ["toml", *] then toml = text
      in ["sml", *file]
        printed = Project.new(name: (file.first || "try.sml").delete_suffix(".sml"), toml:, sml: text)
        trials << Trial.new(printed:, place: trials.empty? ? 0 : trials.last.place + 1, changes: [], texts: [])
      else raise Wrong, "a block that is not read, by its word or its place: #{word}"
      end
    end
    trials
  end

  # Every text is what comes, and a run without a fault unless one of the texts is of its stop.
  def try(trial)
    project = changed(trial.printed, trial.changes)
    stops, others = trial.texts.partition { |text| text.match?(STOPPED) }
    refusals, lines = others.partition { |text| text.start_with?(COMPILER) }
    refusals.each { |text| compare(text, refusal(project)) }
    return if refusals.any?

    acts = run_of(project)
    lines.each do |text|
      compare(text, acts.said_by.first(text.lines.size).map { |_, line| "#{line}\n" }.join)
    end
    stops.each { |text| compare(text, stop(project)) }
    raise Wrong, "the page does not tell of a fault: #{acts.fault}" if acts.fault && stops.empty?
  end

  def compare(text, came)
    raise Wrong, "the page prints\n#{text}and what comes is\n#{came}" if came != text
  end

  def changed(printed, changes)
    changes.reduce(printed) do |project, (kind, passage, by)|
      raise Wrong, "a passage with nothing in its place: #{passage}" unless by

      project.with(kind => replaced(project.public_send(kind), passage, by))
    end
  end

  # Lines stand for lines, and a part of one for itself.
  def replaced(whole, passage, by)
    passage, by = [passage, by].map(&:chomp) unless whole.include?(passage)
    raise Wrong, "stands not once in the program: #{passage}" if whole.scan(passage).size != 1

    whole.sub(passage) { by }
  end

  def refusal(project)
    out, status = build(project)
    raise Wrong, "it is not refused:\n#{project.sml}" if status.success?

    out
  end

  # What smlm says of the first stop of a process.  On a board it has the name of the process from
  # the project file, and counts its starts, where here it has a number and no count.
  def stop(project)
    out, status = build(project, "--debug")
    raise Wrong, out unless status.success?

    names = project.toml.scan(/^entry = "(\w+)"$/).flatten
    said = first_line(File.join(@bin, "smlm"), image_of(project))
    said.sub(/process (\d+)/) { "process #{names.fetch($1.to_i)}" }.sub("starts again.", "starts again; 1 so far.")
  end

  def first_line(*command)
    IO.popen(command, in: File::NULL, err: %i[child out]) do |output|
      Timeout.timeout(SECONDS) { output.gets.to_s }
    ensure
      Process.kill(:KILL, output.pid)
    end
  end

  def directory_of(project) = File.join(@work, "pages", project.name)
  def image_of(project) = File.join(directory_of(project), "#{project.name}.img")

  def write(project)
    FileUtils.rm_rf(directory_of(project))
    FileUtils.mkdir_p(directory_of(project))
    %i[toml sml].each do |kind|
      File.write(File.join(directory_of(project), "#{project.name}.#{kind}"), project.public_send(kind))
    end
  end

  def build(project, *options)
    write(project)
    files = %w[toml sml img].map { |kind| "#{project.name}.#{kind}" }
    Open3.capture2e(File.join(@bin, "smlmc"), "build", *options, *files, stdin_data: "", chdir: directory_of(project))
  end

  # What the program does on the stand-in parts, as far as a page tells of it or as HOW says.
  def run_of(project, lines: 300, **how)
    out, status = build(project)
    raise Wrong, "#{out}of\n#{project.sml}" unless status.success? && out.empty?

    desk = Desk.new(smlmc: File.join(@bin, "smlmc"), runner: @runner, examples: File.join(@work, "pages"),
                    work: File.join(@work, "built"))
    desk.play(project.name, lines:, **how)
  end

  def watch(printed, changes, how, judge)
    acts = run_of(changed(printed, changes), lines: Desk::LINES, **how)
    said = judge.call(acts) || acts.fault
    raise Wrong, "#{printed.name}.sml #{changes}: #{said}" if said
  end
end

# The first changes of the outputs of a process: each the output's number, its level, and for how
# long it stays, in thousandths of a second.
def lights(*wanted, process: 0)
  lambda do |acts|
    levels = acts.levels(process).first(wanted.size + 1)
    seen = levels.each_cons(2).map { |(at, device, high), (after, _, _)| [device, high, after - at] }
    is_so = seen.size == wanted.size && seen.zip(wanted).all? do |(*what, pause), (*wished, length)|
      what == wished && pause.between?(length, length + 5)
    end
    "its lights go #{seen}" unless is_so
  end
end

# How long a wave is high of each million nanoseconds, in the order in which that changes.
def waves(device, *wanted)
  lambda do |acts|
    highs = acts.calls(device, 0).map { |(_, high), _| high }.chunk_while { _1 == _2 }.map(&:first)
    "its waves are #{highs}" if highs.first(wanted.size) != wanted
  end
end

def flashes(acts) = acts.levels(0).count { |_, _, high| high }

# The levels of the LED beside a knob.
def switched(*wanted)
  lambda do |acts|
    seen = acts.levels(0).first(wanted.size).map(&:last)
    "its light goes #{seen}" if seen != wanted
  end
end

# Two lamps, the red one first, that are set together: their levels, and for how long.
def pairs(*wanted)
  lights(*wanted.flat_map { |red, green, length| [[1, red, 0], [0, green, length]] })
end

FIRST_PAUSE = "true)\n  ; Process.sleep (Time.fromMilliseconds 250)"
SECOND_PAUSE = "false)\n  ; Process.sleep (Time.fromMilliseconds 250)"
ALL_RED = [true, false, 2000].freeze
ALL_GREEN = [false, true, 2000].freeze
CHANGING = [[false, false, 300], [false, true, 300]].freeze

WATCHED = {
  "for-programmers.md" => [
    # 0 button, 1 lamp, and the small light in the second process.
    [6, {}, { hands: { 0 => [2, 3, 9, 3, 9999] } }, waves(1, 0, 100_000, 1_000_000)],
    [6, {}, {}, lights([0, true, 500], [0, false, 500], process: 1)]
  ],
  "1-a-program-and-its-board.md" => [
    [0, {}, {}, lights([0, true, 250], [0, false, 250], [0, true, 250])],
    [0, { FIRST_PAUSE => FIRST_PAUSE.sub("250", "50"), SECOND_PAUSE => SECOND_PAUSE.sub("250", "950") }, {},
     lights([0, true, 50], [0, false, 950], [0, true, 50])],
    [1, {}, {}, lights([0, true, 0], [1, false, 250], [0, false, 0], [1, true, 250])]
  ],
  "2-a-name-keeps-its-value.md" => [
    [0, {}, {}, ->(acts) { "it flashes #{flashes(acts)} times" if flashes(acts) != 3 }],
    [0, { "(led, 3)" => "(led, 5)" }, {}, ->(acts) { "it flashes #{flashes(acts)} times" if flashes(acts) != 5 }],
    [0, { "flash (led, times - 1)" => "times = times - 1\n ; flash (led, times)" }, {},
     ->(acts) { "it ends" if flashes(acts) < 100 }],
    [1, {}, {}, lights([0, true, 150], [0, false, 1150], [0, true, 150], [0, false, 150], [0, true, 150])]
  ],
  "3-functions-and-types.md" => [
    # 0 knob, 1 led.
    [0, {}, { hands: { 0 => [0, 32_767, 40_000] } }, switched(false, false, true)],
    [0, { "part > 50 then" => "part > 75 then", "(led, part > 50)" => "(led, part > 75)" },
     { hands: { 0 => [0, 40_000, 60_000] } }, switched(false, false, true)],
    [1, {}, { hands: { 0 => [0, 32_768, 65_535] } }, waves(1, 0, 250_008, 1_000_000)],
    [1, { "turned * turned" => "turned" }, { hands: { 0 => [0, 32_768, 65_535] } }, waves(1, 0, 500_008, 1_000_000)]
  ],
  "4-cases.md" => [
    [0, {}, {}, pairs(ALL_RED, ALL_GREEN, ALL_RED)],
    [0, { "(red, green, Red)" => "(red, green, Green)" }, {}, pairs(ALL_GREEN, ALL_RED)],
    [1, {}, {}, pairs(ALL_RED, ALL_GREEN, *CHANGING * 3, ALL_RED)],
    [1, { "Blinking 5" => "Blinking 9" }, {}, pairs(ALL_RED, ALL_GREEN, *CHANGING * 5, ALL_RED)],
    [1, { "Red | Green |" => "Red | Yellow | Green |", "next Red = Green" => "next Red = Yellow\n  | next Yellow = Green",
          "lit Red = (true, false)" => "lit Red = (true, false)\n  | lit Yellow = (true, true)" },
     {}, pairs(ALL_RED, [true, true, 2000], ALL_GREEN)]
  ]
}.freeze

# For each page a change, and the words that find it out.
SEEDS = {
  "another line said" => ["for-programmers.md", "40\ntoo fast", "40\nfast", "what comes is"],
  "another message" => ["for-programmers.md", "no clause matches On", "no clause matches Off", "what comes is"],
  "another line that stopped" => ["for-programmers.md", "try.sml:7: the process share", "try.sml:8: the process share",
                                  "what comes is"],
  "another end of what smlm says" => ["for-programmers.md", "1 so far.", "99 so far.", "what comes is"],
  "a stop that is not told" => ["for-programmers.md", /^```text\ntry.sml:7.*?^```$/m, "", "does not tell of a fault"],
  "a program with a mistake" => ["for-programmers.md", "div n))\n", "div m))\n", "no name `m`"],
  "a change that is refused, with no text" => ["1-a-program-and-its-board.md", 'small = "GP15"', "small = 15", "toml"],
  "a passage that is not there" => ["4-cases.md", "  | next Green = Red\n```\n\n```text", "  | next Blue = Red\n```\n\n```text",
                                    "stands not once"],
  "a light of another pace" => ["1-a-program-and-its-board.md", "fromMilliseconds 250", "fromMilliseconds 200",
                                "its lights go"],
  "a word for a block that nobody reads" => ["2-a-name-keeps-its-value.md", "```python", "```py", "is not read"],
  "a passage without what takes its place" => ["2-a-name-keeps-its-value.md", /^```sml to\n.*?^```$/m, "", "nothing in its place"]
}.freeze

abort "usage: chapters.rb BIN RUNNER PAGES WORK" unless ARGV.size == 4
bin, runner, directory, work = ARGV
pages = ["for-programmers.md", *Dir.glob("[0-9]-*.md", base: directory).sort].to_h do |name|
  [name, File.read(File.join(directory, name))]
end
chapters = Chapters.new(bin:, runner:, work:)
failures = ((pages.keys | WATCHED.keys) - (pages.keys & WATCHED.keys)).map { |name| "#{name}: a page that is not watched, or is not there" }
failures += pages.filter_map do |name, text|
  said = chapters.against(text, WATCHED.fetch(name, []))
  "#{name}: #{said}" if said
end
SEEDS.each do |what, (name, from, to, words)|
  text = pages.fetch(name)
  seeded = text.sub(from) { to }
  abort "chapters.rb: #{name} has no #{from}" if seeded == text
  said = chapters.against(seeded, WATCHED.fetch(name))
  failures << "#{name}: #{what}: #{said || "not found out"}" unless said&.include?(words)
end

failures.each { |failure| puts "chapters.rb: #{failure}" }
exit 1 if failures.any?
puts "chapters: what the #{pages.size} pages for a programmer print is what comes, and each seeded change is found"
