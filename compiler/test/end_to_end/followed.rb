# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# What the tests that follow a page as its reader does have in common: a command under a
# deadline, and the messages that a table of the page quotes.

require "timeout"

# A shell without job control starts its background jobs with INT ignored, and what such a
# job starts would not end by the Ctrl-C of a test.
trap(:INT, "DEFAULT")

module Followed
  ROOT = File.expand_path("../../..", __dir__)
  SECONDS = 60

  # What is wrong with a page.
  class Wrong < StandardError; end

  # What the block reads of the output of a program, the first of a group of its own, and
  # how it ended.
  def within(output)
    read = Timeout.timeout(SECONDS) { yield output }
    output.close
    [read, $?]
  rescue Timeout::Error
    Process.kill(:KILL, -output.pid)
    output.close
    raise Wrong, "nothing for #{SECONDS} seconds"
  end

  # The release of SML/M that the programs are of.
  def release = File.read(File.join(ROOT, "runtime/CMakeLists.txt"))[/^set\(SMLM_RELEASE "?([\w.-]+)"?\)/, 1]

  # The code spans in the first column of rows of a table.
  def quoted(rows) = rows.flat_map { |row| row.split(" | ").first.scan(/`([^`]+)`/).flatten }

  # The messages of a table are texts of the programs and of the libraries, outside their
  # comments, whose literals are written over several lines and with places for names.
  def messages(table)
    quoted(table.lines.grep(/\A\|/).drop(2)).each do |message|
      raise Wrong, "nothing says: #{message}" unless sources.include?(message)
    end
  end

  def sources
    @sources ||= Dir.glob(File.join(ROOT, "{tools/smlm/*.c,compiler/{bin,lib}/**/*.ml,libraries/*/*.sml}")).map do |path|
      comment = path.end_with?(".c") ? %r{/\*.*?\*/}m : /\(\*.*?\*\)/m
      File.read(path).gsub(comment, "").gsub(/"\s*\n\s*"|\\\n\s*/, "")
    end.join
  end
end
