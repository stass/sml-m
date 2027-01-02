# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# Builds a program with its project file and runs it on the runner's stand-in parts
# (runtime/test/app_runner.c), for the tests that say what it does there.

require "fileutils"
require "open3"
require "timeout"
require_relative "acts"

# A desk on which the programs of EXAMPLES are tried, each a directory of its name with NAME.sml
# and NAME.toml, and with the libraries of its own.
class Desk
  # Programs that never end are read as far as this, or as a test says.
  LINES = 3000
  NO_RUN = "it was not run"
  SECONDS = 60
  LIBRARIES = File.expand_path("../../../libraries", __dir__)

  # A change of a text that the file has not.
  class NoSuchText < StandardError; end

  attr_reader :failures

  def initialize(smlmc:, runner:, examples:, work:)
    @smlmc = smlmc
    @runner = runner
    @examples = examples
    @work = work
    @failures = 0
    FileUtils.mkdir_p(work)
  end

  # What the acts of an example say against it, which must be nothing.  HOW is what the
  # method run takes behind the image.
  def holds(name, **, &)
    said = against(name, **, &)
    wrong(name, said) if said
  end

  # The same of an example with one change, or of one whose library, by its name, has
  # one, which must be something.
  def caught(what, name, **, &)
    said = against(name, **, &)
    return if said && !said.start_with?(NO_RUN)

    wrong("#{name}, #{what}", said || "not found out")
  end

  # The acts of an example, or of one with a change, for a test that needs those of two runs.
  def play(name, program: nil, **how)
    acts, refused = acts_of(name, nil, program, {}, how)
    refused ? abort("#{name}: #{NO_RUN}: #{refused}") : acts
  end

  def wrong(what, message)
    @failures += 1
    puts "#{what}: #{message}"
  end

  # What there is to say against the example, or nil: the words of NO_RUN where it was not
  # built or its run broke off, that a process faulted, or else what the block says of its acts.
  def against(name, project: nil, program: nil, library: {}, **how)
    acts, refused = acts_of(name, project, program, library, how)
    refused ? "#{NO_RUN}: #{refused}" : acts.fault || yield(acts)
  rescue Acts::Disorder => disorder
    disorder.message
  rescue NoSuchText => missing
    "#{NO_RUN}: #{missing.message}"
  end

  private

  # A changed library stands in the project's directory, before the shipped one, with
  # its project file where it has one.
  def acts_of(name, project, program, library, how)
    directory = File.join(@work, name)
    FileUtils.rm_rf(directory)
    toml, sml = %w[toml sml].zip([project, program]).map do |kind, change|
      changed(File.join(@examples, name, "#{name}.#{kind}"), change, directory)
    end
    FileUtils.cp_r(Dir.glob(File.join(@examples, name, "*/")), directory)
    library.each do |of, change|
      shipped = File.join(LIBRARIES, of, of)
      changed("#{shipped}.sml", change, File.join(directory, of))
      changed("#{shipped}.toml", nil, File.join(directory, of)) if File.exist?("#{shipped}.toml")
    end
    image = File.join(directory, "#{name}.img")
    message, status = Open3.capture2e(@smlmc, "build", toml, sml, image, stdin_data: "")
    return [nil, message] unless status.success? && message.empty?

    lines, whole = run(image, **how)
    whole ? [Acts.new(lines), nil] : [nil, "the runner ends with #{lines.last}"]
  end

  # The file's text with each of the changes, under its name in the directory.
  def changed(path, change, directory)
    text = File.read(path)
    change&.each { |from, to| text.sub!(from) { to } or raise NoSuchText, "#{path} has no #{from}" }
    FileUtils.mkdir_p(directory)
    File.join(directory, File.basename(path)).tap { |copy| File.write(copy, text) }
  end

  # The first LINES lines of a run, whose clock moves on by PACE at each reading, or
  # with 0 only once every process waits; and whether there were as many or it ended as
  # a run does.  The host stops it at the time STOP, if there is one.  HANDS has the counts
  # of a button's looks, let go and held by turns, or the readings of an analog input, by the
  # device's number.  TILTS has how a hand tilts the sensor of motion: each a count of
  # measurements, and the pulls along x and y in thousandths of g, or along all three axes and
  # then the magnetic field along each, in counts (runtime/test/runner_motion.h).
  def run(image, pace: 0, lines: LINES, stop: "-", hands: {}, tilts: [])
    held = hands.map { |device, numbers| "#{device}:#{numbers.join(",")}" }.join("/")
    tilted = tilts.map { |count, *numbers| "#{count}:#{numbers.join(",")}" }.join("/")
    output = IO.popen([@runner, image, "1000000", "0", pace.to_s, stop.to_s, "0", held, tilted], in: File::NULL)
    read = Timeout.timeout(SECONDS) { output.each_line(chomp: true).first(lines) }
    output.close
    [read, read.size == lines || ($?.success? && %w[quiet cut].include?(read.last))]
  rescue Timeout::Error
    Process.kill(:KILL, output.pid)
    output.close
    [["nothing for #{SECONDS} seconds"], false]
  end
end
