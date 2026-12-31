#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# reference.rb BIN APP_RUNNER PAGES WORK
#
# Holds the pages of the language reference to the programs of BIN: those of the directory
# PAGES that SEEDS names, and no other.
#
# A block of the word sh is the commands of SETUP, which make the project try; its project
# file is then emptied, as the page says.  Every other block is of one of three words, by turns:
#
#   toml   for a program that has a part or several processes, and for it alone: the project file;
#   sml    a whole program, the project's;
#   text   what it says when it runs (APP_RUNNER, runtime/test/app_runner.c), or, where
#          that begins with "smlmc build:", all that the compiler says of it.
#
# The lines are those of the first process.  Another process may stop by a fault, which the page
# has to say in its own words, but it may say no line.
#
# Every table has one of the heads of TABLES, which says what its rows are:
#
#   what is written, and its value, which may hold for several structures (several.rb);
#   what is written, and why smlm says that the program stopped;
#   what is written, a part of what the compiler says of it, and what builds in its place;
#   a type, and a value of it;
#   an answer, as a pattern: the rows together match every answer of one type,
#     which the test does not compare with that of the function;
#   a line of a process in the project file that changes nothing, since it holds without it;
#   a device, by the name that the rows behind it use, its line in the project file and its type;
#   a line of the project file that the page printed last, tried in that file with its program,
#     in the place of the line of the same key if there is one: it changes nothing, it means the
#     same as a shorter one, it builds, or it is refused;
#   and one whose rows are words alone.
#
# In a table what is written is a program, a declaration, or an expression in which a and b are
# values and self is a mailbox for messages of the type int.  Where it names the structure of a
# library of ours the project file has that library.
# A | in it stands behind a \, as Markdown wants it.
# Blocks and tables stand at the left edge of the page, or they are refused.
#
# A seeded fault is a page with one change, which must be found, by the words behind it.
#
# Run by `make check-end-to-end`.  Prints a line for each failure and exits 1 if there
# was any.

require "fileutils"
require "open3"
require "timeout"
require_relative "acts"
require_relative "several"

# The pages have letters that are not ASCII, whatever the locale is.
Encoding.default_external = Encoding::UTF_8

class Reference
  # A block with its word, or a table.
  PIECE = /^```([^\n]*)\n(.*?)^```$|^(\|.*?\n)(?!\|)/m
  # What begins a block or a table in Markdown, wherever it stands.
  OPENS = /^[ \t]*(?:```|~~~|\|).*/
  # A table's cell that is one code, in a pair of backquotes or, where it has some itself, two.
  CODE = /\A(?:`` (.+?) ``|`([^`]+)`)\z/
  # A text or a character inside a value.
  QUOTED = /"(?:[^"\\]|\\.)*"/
  SETUP = "smlm new try\ncd try\n"
  TABLES = {
    "Piece | For" => :words,
    "Type | A value | What it is" => :of_a_type,
    "You write | It gives" => :gives,
    "You write | It gives | What it does" => :gives,
    "You write | It gives | What it is" => :gives,
    "With | It gives | What it does" => :gives,
    "You write | The program stops, since" => :stops,
    "You write | The program stops, since | Standard ML raises" => :stops,
    "Answer | What it says" => :answers,
    "The line that holds when you write none | What it sets" => :left_out,
    "In the rows | Its line in the project file | Its type" => :device,
    "Library | For | Its page" => :words,
    "You wrote | The compiler says | Write" => :refuses,
    "The line of this file that holds when you write none | What it sets" => :left_out_of_file,
    "The whole line | The same, shorter | What its last key says" => :same_line,
    "You may write in this file | What it sets" => :takes_line,
    "You wrote in this file | The compiler says | Write" => :refuses_line
  }.freeze
  # The words of a value.  In a pattern any other is a name, which fits whatever comes, but for
  # a case behind its structure.
  WORDS = %w[true false SOME NONE Ok Err LESS EQUAL GREATER IEEEReal].freeze
  CASE = /\b(?:[A-Z]\w*\.)+[A-Z]\w*/
  # What begins a declaration.
  DECLARES = /\A(?:@\w+|val\*?|fun|type|datatype|abstype|exception|local|open|structure|signature|functor|
                infixr?|nonfix)\ /x
  # How many of a row's first cells are codes.
  CODES = { of_a_type: 2, gives: 2, stops: 2, answers: 1, left_out: 1, device: 3, refuses: 3,
            left_out_of_file: 1, same_line: 2, takes_line: 1, refuses_line: 3 }.freeze
  # A process that uses all that a line of its project file can be about.
  ANY_PROCESS = <<~SML
    fun main ((), self : int Process.mailbox) =
      (Process.sendAfter (self, Time.fromSeconds 1, 1); ignore (Process.receive self))
  SML
  LIBRARIES = Dir.children(File.join(__dir__, "../../../libraries")).sort.freeze
  COMPILER = "smlmc build:"
  SECONDS = 60

  class Wrong < StandardError; end

  def initialize(bin:, runner:, work:)
    @bin = bin
    @runner = runner
    @work = work
    @tried = {}
  end

  # What is wrong with a page, or nil.
  def against(page)
    FileUtils.rm_rf(@work)
    FileUtils.mkdir_p(@work)
    @project = File.join(@work, "try")
    @program = nil
    @file = ""
    @printed = ["", ""]
    @devices = {}
    unread = page.gsub(PIECE, "")[OPENS]
    raise Wrong, "a block or a table that is not read: #{unread}" if unread

    page.scan(PIECE) { |word, text, table| table ? judge(table) : follow(word, text) }
    raise Wrong, "a program without its text:\n#{@program}" if @program
    no_file_waits
    nil
  rescue Wrong => e
    e.message
  end

  private

  def follow(word, text)
    case word
    when "sh" then make_project(text)
    when "toml"
      no_file_waits
      raise Wrong, "a project file out of its place:\n#{text}" if @program

      @file = text
    when "sml"
      raise Wrong, "a program without its text:\n#{@program}" if @program

      @program = text
    when "text"
      raise Wrong, "a text without its program:\n#{text}" unless @program

      held(text, text.start_with?(COMPILER) ? refusal(@program) : said(@program), @program)
      @printed = [@file, @program] unless @file.empty?
      @program = nil
      @file = ""
    else raise Wrong, "a block of the word #{word.inspect}"
    end
  end

  def no_file_waits
    raise Wrong, "a project file out of its place:\n#{@file}" unless @file.empty?
  end

  # The project's file has the two lines that the reader deletes; `build` writes the file.
  def make_project(commands)
    raise Wrong, "the commands are not those that make the project:\n#{commands}" unless commands == SETUP

    out, status = capture("smlm", "new", "try", chdir: @work)
    file = File.join(@project, "try.toml")
    raise Wrong, "the project: #{out}" unless status.success? && File.readlines(file).size == 2
  end

  def judge(table)
    no_file_waits
    head, _rule, *rows = table.lines.map { |line| line.strip.delete_prefix("| ").delete_suffix(" |") }
    several = Several.of(head)
    judge = TABLES[head.sub(Several::HEAD, "With")] or
      raise Wrong, "a table with the head #{head}"
    return if judge == :words

    written = rows.map do |row|
      row.split(" | ").first(CODES[judge]).map { |cell| code(cell) or raise Wrong, "the row #{row}" }
    end
    return answers(written.flatten) if judge == :answers

    rows.zip(written) do |row, codes|
      if several.any? && !codes.first.include?("#{several.first}.")
        raise Wrong, "the row #{row} is without #{several.first}"
      end

      send(judge, *codes, *Several.each(codes.first, several).drop(1))
    end
    @file = ""
  end

  def code(cell) = cell.match(CODE)&.captures&.compact&.first&.gsub("\\|", "|")

  def of_a_type(type, value)
    builds("val it : #{type} = #{value}\nfun main () = ()\n")
  end

  # A case with these patterns and no other is complete, or the compiler refuses it.
  def answers(patterns)
    any = patterns.grep(/\A[a-z_]\w*\z/)
    raise Wrong, "an answer that is any: #{any.first}" if any.any?

    builds("fun try answer = case answer of #{patterns.join(" => () | ")} => ()\nfun main () = ()\n")
  end

  # Each of the expressions gives the value.  A real's text has no .0.
  def gives(expression, value, *others)
    lines = [expression, *others].map { |each| "Log.line (#{as_text(each, value)})" }
    program = "fun main #{taken(expression)} =\n  ( #{lines.join("\n  ; ")} )\n"
    held("#{value.delete_suffix(".0")}\n" * lines.size, said(program), program)
  end

  # The text of what the expression gives, as the page writes the value.  A vector or an array
  # is written as what makes it of a list, and that list is then its pattern.
  def as_text(expression, value)
    case value
    when /\A~?\d+\.\d+\z/ then "#{expression[/\AF32\b/] || "Real"}.toString (#{expression})"
    when /\A"[^"\\]*"\z/ then "\"\\\"\" ^ (#{expression}) ^ \"\\\"\""
    when /\Avector (.*)/ then told("Vector.foldr (op ::) [] (#{expression})", Regexp.last_match(1), value)
    when /\AArray\.fromList (.*)/ then told("Array.foldr (op ::) [] (#{expression})", Regexp.last_match(1), value)
    else told(expression, value, value)
    end
  end

  # The text VALUE if the pattern fits, in which neither a field's kind, as :u8, nor the label of a
  # record is a name.  Nothing else than () could come where that is the pattern.
  def told(expression, pattern, value)
    bare = pattern.gsub(/#{QUOTED}|:[iu]\d+\b|\b\w+ = |#{CASE}/, "")
    raise Wrong, "a value with a name in it: #{value}" if (bare.scan(/\b[A-Za-z_]\w*/) - WORDS).any?

    "case #{expression} of #{pattern} => \"#{value.gsub(/["\\]/) { "\\#{_1}" }}\"#{" | _ => \"another value\"" unless pattern == "()"}"
  end

  def stops(expression, words)
    program = "fun main #{taken(expression)} = case #{expression} of _ => ()\n"
    out, status = run(program, "smlm", "try.img", debug: true)
    return if !status.success? && out.include?(" stopped: #{words}")

    raise Wrong, "of #{expression} smlm says: #{out}"
  end

  # What main takes: the devices that the expression names, which the project file then has, as it
  # has the libraries that it names, and a mailbox where it names that, or the service that needs one.
  def taken(expression)
    named = @devices.select { |name, _| expression.match?(/\b#{name}\b/) }
    written = [expression, *named.map { |_, (_, type)| type }].join(" ")
    libraries = LIBRARIES.select { |name| written.match?(/\b#{name.capitalize}\./) }
    @file = libraries.empty? ? "" : "libraries = #{libraries.inspect}\n"
    @file += "[devices]\n#{named.map { |_, (line, _)| "#{line}\n" }.join}" if named.any?
    fields = named.map { |name, (_, type)| "#{name} : #{type}" }.join(", ")
    devices = named.empty? ? "()" : "{#{fields}}"
    expression.match?(/\b(?:self|Services)\b/) ? "(#{devices}, self : int Process.mailbox)" : devices
  end

  def device(name, line, type)
    @devices[name] = [line, type]
    builds("fun main #{taken(name)} = ()\n")
  end

  def left_out(line)
    raise Wrong, "no line of a project file: #{line}" unless line.match?(/\A\w+ = /)

    process = "[[process]]\n"
    same("#{process}#{line}\n", process, ANY_PROCESS, line)
  end

  def left_out_of_file(line)
    before, _, after = place_of(line)
    same(with_line(line), before + after.delete_prefix("\n"), @printed.last, line)
  end

  def same_line(line, shorter)
    raise Wrong, "two devices in one row: #{line}" if line[/\A\w+/] != shorter[/\A\w+/]

    same(with_line(line), with_line(shorter), @printed.last, line)
  end

  def takes_line(line) = image(with_line(line), @printed.last)

  def refuses_line(wrong, words, right)
    out = with_file(with_line(wrong)) { refusal(@printed.last) }
    raise Wrong, "of #{wrong} the compiler says: #{out}" unless out.include?(words)

    takes_line(right)
  end

  # Whether the program is the same with the project file that has the line and with the other.
  def same(file, other, program, line)
    raise Wrong, "it does not hold by itself: #{line}" if image(file, program) != image(other, program)
  end

  # It has no name of a process: a line `name` is held by the programs that send to one alone.
  def image(file, program)
    with_file(file) do
      once(:image, program) do
        clean(program, *build(program))
        File.binread(File.join(@project, "try.img"))
      end
    end
  end

  def with_file(file)
    @file = file
    yield
  ensure
    @file = ""
  end

  # The printed project file before, in and behind the last line of the same key, or of a table's
  # head for a head.  A key that is not there has its place at the end.
  def place_of(line)
    same = line.start_with?("[") ? /^\[.*$/ : /^#{line[/\A\w+/]}\b.*$/
    file = @printed.first
    file.match?(same) ? file.rpartition(same) : [file, "", ""]
  end

  def with_line(line)
    before, _, after = place_of(line)
    "#{before}#{line}#{after.empty? ? "\n" : after}"
  end

  def refuses(wrong, words, right)
    out = refusal(as_program(wrong))
    raise Wrong, "of #{wrong} the compiler says: #{out}" unless out.include?(words)

    builds(as_program(right))
  end

  def as_program(written)
    taken = taken(written)
    return "#{written}\n" if written.include?("fun main ")
    return "#{written}\nfun main () = ()\n" if written.match?(DECLARES)

    return "fun main #{taken} = ignore (#{written})\n" if taken != "()"

    "fun try (a, b) = (#{written})\nfun main () = ()\n"
  end

  def held(printed, shown, program)
    return if printed == shown

    raise Wrong, "the page prints\n#{printed}and what comes is\n#{shown}of\n#{program}"
  end

  # What the compiler says of a program that it must refuse.
  def refusal(program)
    out, status = once(:build, program) { build(program) }
    raise Wrong, "it is not refused:\n#{program}" if status.success?

    out
  end

  def builds(program) = clean(program, *once(:build, program) { build(program) })

  # Builds the program, with the lines of its source if DEBUG, and what COMMAND makes of the image.
  def run(program, *command, debug: false)
    once(command, program) do
      clean(program, *build(program, *("--debug" if debug)))
      capture(*command)
    end
  end

  def clean(program, out, status)
    raise Wrong, "#{out}of\n#{program}" unless status.success? && out.empty?
  end

  def build(program, *options)
    File.write(File.join(@project, "try.toml"), @file)
    File.write(File.join(@project, "try.sml"), program)
    capture("smlmc", "build", *options, "try.toml", "try.sml", "try.img")
  end

  # What came of it the first time, since most of a page is as it was behind each change.
  def once(how, program)
    raise Wrong, "a program before the project" unless Dir.exist?(@project)

    @tried[[how, @file, program]] ||= yield
  rescue Timeout::Error
    raise Wrong, "after #{SECONDS} seconds there is no end of\n#{program}"
  end

  # The lines that a program's first process says, which must come to its end by itself, once.
  def said(program)
    out, status = run(program, @runner, "try.img", "1000000", "0", "0", "-", "0")
    acts = Acts.new(out.lines(chomp: true))
    ends = out.scan(/^0 \d+ (?:returned|faulted|halted).*$/)
    wrong = ends.empty? ? "a wait for ever" : ends.join(", ") if ends != ["0 0 returned"]
    wrong ||= out.lines.last if !status.success? || out.lines.last != "quiet\n"
    raise Wrong, "it ends with #{wrong}, of\n#{program}" if wrong
    raise Wrong, "a line of another process, of\n#{program}" if acts.said_by.any? { |slot, _| slot != 0 }

    acts.said.map { |_, line| "#{line}\n" }.join.force_encoding(Encoding::UTF_8)
  end

  def capture(*argv, chdir: @project)
    Open3.popen2e({ "PATH" => "#{@bin}:/usr/bin:/bin" }, *argv, chdir:) do |input, output, child|
      input.close
      [Timeout.timeout(SECONDS) { output.read }, child.value]
    rescue Timeout::Error
      Process.kill(:KILL, child.pid)
      raise
    end
  end
end

# Each a change of a page that the check must find, and words of what it says then.
SEEDS = {
  "the-language.md" => {
    "a word of a program" => ["val limit = warm + 3", "val limit = warm - 3", "in the kitchen: 22"],
    "a name of a program" => ["Log.line (Lamp.say true)", "Log.line (Lamp.tell true)", "`Lamp` has no `tell`"],
    "a line that a program says" => ["done\n5\n", "done\n4\n", "what comes is\nworking\ndone\n5\n"],
    "a refusal" => ["no rule matches 2", "no rule matches 3", "what comes is\nsmlmc build:"],
    "a refused program" => ["  | 1 => \"one\"\n\nfun main", "  | _ => \"one\"\n\nfun main", "it is not refused"],
    "a value of a table" => ["| `14` |", "| `20` |", "what comes is\nanother value\n"],
    "a value of a type" => ["| `real` | `21.5` |", "| `real` | `21` |", "expected real, found int"],
    "what stops a program" => ["`10 div (5 - 5)`", "`10 div (5 - 4)`", "of 10 div (5 - 4) smlm says"],
    "what the compiler says" => ["equality is written `=`", "equality is written `:=`", "of a == 1 the compiler says"],
    "what is not refused" => ["| `a == 1` |", "| `a = 1` |", "it is not refused"],
    "what to write" => ["| `a andalso b` |", "| `a and b` |", "`and` is not expected here"],
    "a cell with more than its code" => ["| `a mod 2` |", "| `a mod 2` or `mod` |", "the row `a % 2`"],
    "a table of no known head" => ["| You write | It gives |", "| You write | It makes |", "a table with the head"],
    "a block in a list" => ["```sml\nstructure", "  ```sml\nstructure", "that is not read:   ```sml"],
    "a program without its text" => ["```text\ndesk on\n```\n", "", "a program without its text"],
    "a command" => ["smlm new try", "smlm run", "the commands are not those"]
  },
  "numbers.md" => {
    "a word of a program" => ["U8.orb (byte, bit n)", "U8.andb (byte, bit n)", "what comes is\n10000001\n00000000\n"],
    "a value of a table" => ["| `0x30` |", "| `0x31` |", "what comes is\nanother value\n"],
    "a value with a name" => ["| `SOME 200` |", "| `SOME n` |", "a value with a name in it: SOME n"],
    "a structure in no code" => ["With `Real` or `F32` |", "With `Real`, F32 |", "a table with the head"],
    "a real of a table" => ["| `3.4` |", "| `3.5` |", "what comes is\n3.4\n"],
    "a value that one structure lacks" => ["`Int.toBits 5` | `5`", "`Int.toBits 200` | `200`",
                                           "this literal is outside the range of i8"],
    "a row for no structure" => ["`Int.max (3, 7)`", "`max (3, 7)`", "is without Int"],
    "what stops a program" => ["`U8.fromInt 256`", "`U8.fromInt 255`", "of U8.fromInt 255 smlm says"]
  },
  "text.md" => {
    "a word of a program" => ["[\"light\", \"on\"] =>", "[\"light\", \"up\"] =>", "what comes is\nI know light on"],
    "a character of a table" => ["| `#\"m\"` |", "| `#\"w\"` |", "what comes is\nanother value\n"],
    "a list of texts" => ["| `[\"21\", \"\", \"40\"]` |", "| `[\"21\", \"40\"]` |", "what comes is\nanother value\n"]
  },
  "many-values.md" => {
    "a word of a program" => ["Array.sub (counts, n) + 1", "Array.sub (counts, n) + 2", "what comes is\nred: 2\n"],
    "a name in a list" => ["| `[6, 7]` | All but", "| `[6, N]` | All but", "a value with a name in it: [6, N]"],
    "a list of a table" => ["| `[6, 7]` | All but", "| `[5, 7]` | All but", "what comes is\nanother value\n"],
    "a vector of a table" => ["| `vector [5, 0, 7]` |", "| `vector [5, 6, 7]` |", "what comes is\nanother value\n"],
    "an array of a table" => ["| `Array.fromList [5, 0]` |", "| `Array.fromList [5, 6]` |",
                              "what comes is\nanother value\n"],
    "a value where none is told of" => ["`List.app ignore [5, 6]`", "`List.map ignore [5, 6]`", "found unit"],
    "what stops a program" => ["`List.take ([5, 6, 7], 4)`", "`List.take ([5, 6, 7], 3)`",
                               "of List.take ([5, 6, 7], 3) smlm says"]
  },
  "bytes.md" => {
    "a word of a program" => ["<<count:i12, _:u4>>", "<<count:u12, _:u4>>", "type mismatch"],
    "a number of a program" => ["used div 8", "used div 4", "faulted bounds"],
    "a value of a table" => ["| `<<0x85:u8>>` |", "| `<<0x86:u8>>` |", "what comes is\nanother value\n"],
    "a field with a name" => ["| `<<0x85:u8>>` |", "| `<<low:u8>>` |", "a value with a name in it: <<low:u8>>"],
    "a part of another address" => ["address = 0x68", "address = 0x69", "what comes is\nno answer\n"],
    "a project file for no program" => ["And bytes that", "```toml\n[devices]\n```\nAnd bytes that",
                                         "a project file out of its place"],
    "two project files" => ["```toml\n", "```toml\n[devices]\n```\n```toml\n", "a project file out of its place"],
    "a project file behind its program" => ["```text\nit is 68", "```toml\n[devices]\n```\n```text\nit is 68",
                                             "a project file out of its place"],
    "a pattern that is not refused" => ["_:bytes>> => n` |", "_:bytes>> => n \\| _ => 0` |", "it is not refused"]
  },
  "processes.md" => {
    "a word of a program" => ["sendEvery (self, Time.fromSeconds 1, 7)\n", "sendAfter (self, Time.fromSeconds 1, 7)\n",
                              "it ends with a wait for ever"],
    "a word of a project file" => ["start = 0\nslots = 2\n", "start = 0\nslots = 3\n",
                                   "what comes is\nit burns\nit burns\nit burns\n"],
    "a value of a table" => ["| `SOME 6` |", "| `SOME 7` |", "what comes is\nanother value\n"],
    "an answer that is missing" => ["| `Err Process.Closed` | The process has ended |\n", "", "Err Closed"],
    "a line that does not hold" => ["`mailbox_bytes = 512`", "`mailbox_bytes = 516`",
                                    "it does not hold by itself: mailbox_bytes = 516"],
    "a project file without its program" => ["## Sending\n", "## Sending\n\n```toml\n[app]\n```\n",
                                             "a project file out of its place"],
    "a line of another process" => ["let val asker = Process.receive self\n",
                                    "let val asker = (Log.line \"\"; Process.receive self)\n",
                                    "a line of another process"],
    "a first process that begins again" => ["mailbox_bytes = 64\n",
                                            "mailbox_bytes = 64\non_exit = \"restart\"\n" \
                                            "restart_limit = 1\nrestart_window_ms = 60000\n",
                                            "it ends with 0 0 returned, 0 1 returned"]
  },
  "project-file.md" => {
    "a line of a project file" => ["\nled = \"GP15\"\n```", "\n```", "[devices] has no line for led"],
    "the default of a process's key" => ["| `scratch_bytes = 1024` |", "| `scratch_bytes = 2048` |",
                                         "it does not hold by itself: scratch_bytes = 2048"],
    "the default of a device's key" => ["speed = 100000 }` |", "speed = 400000 }` |",
                                        "it does not hold by itself: clock ="],
    "the default of the app's key" => ["| `max_message_bytes = 64` |", "| `max_message_bytes = 128` |",
                                       "it does not hold by itself: max_message_bytes = 128"],
    "a row of two devices" => ["pixels = 1 }` | `strip = \"GP12\"`", "pixels = 1 }` | `led = \"GP15\"`",
                               "two devices in one row: strip ="],
    "a line that one may write" => ["| `room = { bytes = 10 }` |", "| `room = { bytes = 11 }` |",
                                    "lower the bytes of the data"],
    "what the compiler says of a line" => ["is not from 1 to 16`", "is not from 1 to 15`",
                                           "of restart_limit = 0 the compiler says"],
    "what to write in a line's place" => ["| `[devices]` |", "| `[device]` |", "did you mean devices?"]
  },
  "standard-ml.md" => {
    "a word of a program" => ["foldl (insert op <)", "foldl (insert op >)", "what comes is\n3 2 1\n7\n"],
    "what the compiler says" => ["SML/M has no `abstype`", "SML/M has no abstype", "of abstype id"],
    "a whole program that is not refused" => ["| `@nosuspend fun main", "| `@noalloc fun main", "it is not refused"],
    "what to write for a declaration" => ["| `signature PAIR = sig type a type b = a end` |",
                                          "| `signature PAIR = sig type a type b = c end` |", "there is no type `c`"],
    "what stops a program" => ["`chr 300`", "`chr 30`", "of chr 30 smlm says"]
  },
  "libraries.md" => {
    "a word of a program" => ["z > Lsm303agr.g div 2", "z < Lsm303agr.g div 2", "what comes is\nit does not\n"],
    "a library that a program lacks" => ["libraries = [\"registers\"]\n", "libraries = []\n",
                                         "libraries = [\"registers\"]"],
    "a function of a library" => ["| `1500000` |", "| `1500` |", "what comes is\nanother value\n"],
    "a record of a table" => ["z = 1000}` |", "z = 100}` |", "what comes is\nanother value\n"],
    "a record with a name" => ["z = 1000}` |", "z = high}` |", "a value with a name in it: {x = 0, y = 0, z = high}"]
  },
  "every-device.md" => {
    "a word of a program" => ["Analog.read knob * 100", "Analog.read knob * 50", "what comes is\n0 %\n0 %\n8 %\n"],
    "an answer of a device" => ["| `Err Pwm.Set.Range` | `high` is below 0", "| `Ok ()` | `high` is below 0",
                                "what comes is\nanother value\n"],
    "a color of a table" => ["| `0x804000` |", "| `0x804001` |", "what comes is\nanother value\n"],
    "an answer that is missing" => ["| `Err I2c.Answer.Timeout` | The part took too long. What it did, nobody knows |\n",
                                    "", "Err Timeout"],
    "a device of another type" => ["| `chip = \"TEMPERATURE\"` | `Temperature.sensor` |",
                                   "| `chip = \"TEMPERATURE\"` | `Temperature.sensors` |", "has no type `sensors`"]
  }
}.freeze

abort "usage: reference.rb BIN APP_RUNNER PAGES WORK" unless ARGV.size == 4
bin, runner, pages, work = ARGV.map { File.expand_path(_1) }
reference = Reference.new(bin:, runner:, work:)
failures = SEEDS.flat_map do |name, seeds|
  page = File.read(File.join(pages, name))
  wrong = reference.against(page)
  next ["#{name}: #{wrong}"] if wrong

  seeds.filter_map do |what, (from, to, words)|
    page.include?(from) or abort "reference.rb: #{name} has no #{from}"
    said = reference.against(page.sub(from) { to })
    "#{name}: #{what}: #{said || "not found out"}" unless said&.include?(words)
  end
end
failures.each { puts "reference.rb: #{_1}" }
exit(failures.empty? ? 0 : 1)
