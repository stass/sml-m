#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# smlm_page.rb BIN SMLM PAGE SCHEDULES SLOT WORK
#
# Follows the page about smlm and smlmc build from its top as a person does who types all
# of its commands, in a home directory in WORK, where a copy of SCHEDULES lies and, in
# t-deck, a file that smlm install takes for a T-Deck's firmware, with its list: holds the
# whole of what each block of them prints, and the exit status of its last one, to what the
# page says.  A block with no answer behind it prints nothing, and one with no line
# "Exit status: N" ends with 0.  Ctrl-C is pressed where that is 130, once all of the answer
# is there and nothing more comes, unless the smlm with the board has pressed it itself.
#
# The computer has the programs of BIN, whose smlm finds no board, or in the place of that
# smlm SMLM, which has one on a desk (tools/smlm/test/desk_command.c) that does not speak.
# The words behind the ``` of a block say what it is:
#
#   sh                     commands, with that board plugged in;
#   sh without a board     commands on a computer that has none;
#   sml FILE, toml FILE    the whole of a file that the reader writes;
#   text                   all that the block of commands before it prints.
#
# In a table under "What you see" a code span is a message: it stands in the sources.  Each
# command and each option that smlm and smlmc build list of themselves has its row in the table
# under "You type", which has no other, and is typed on the page; what stands in the place of
# a file or a name makes no other command.  The table under "Exit status" has the statuses that the page
# shows, those that smlm's source gives it, and UNSEEN.  No board here takes smlm install, so
# what it says of one is held as a message.  SLOT is the generated header of the app slot.
#
# A seeded fault is the page with one change, which must be found.
#
# Run by `make check-end-to-end`.  Prints a line for each failure and exits 1 if there
# was any.

require "digest"
require "fileutils"
require_relative "../../../tools/board/app_slot"
require_relative "followed"

Encoding.default_external = Encoding::UTF_8

class SmlmPage
  include Followed

  # A block of the page with the word behind its ```, or the line of a status.
  PIECE = /^```([^\n`]*)\n(.*?)^```$|^Exit status: (\d+)$/m
  # What Ctrl-C makes of a command, as a shell counts it.
  INTERRUPTED = 128 + Signal.list["INT"]
  # The status of a defect of smlmc, which no command of a page shows.
  UNSEEN = [3].freeze
  # The status of smlm's source that no smlm ends with yet.
  UNUSED = "OUT_OF_RANGE"
  # For so many seconds nothing more comes from a command that waits for its Ctrl-C.
  QUIET = 1

  # Typed is a block of commands with what the page says of them.
  Typed = Struct.new(:body, :board, :answer, :status)
  # The programs whose smlm finds no board: one that finds them would write to a board here.
  BIN = "bin-no-boards"

  def initialize(bin:, smlm:, page:, schedules:, slot:, work:)
    @bin = bin
    @smlm = smlm
    @text = File.read(page)
    @schedules = schedules
    @slot = AppSlot.new(File.read(slot), chip: "ESP32S3")
    @work = work
  end

  # What is wrong with the page, or nil, once the text FROM of it is TO.
  def against(from = "", to = "")
    text = @text.sub(from) { to }
    abort "smlm_page.rb: the page does not have #{from}" if text == @text && from != to
    steps = steps(text)
    follow(steps) unless steps == @followed
    @followed = steps
    typed = steps.grep(Typed)
    text.scan(/^\| What you see .*?\n\n/m) { |table| messages(table) }
    lists_all(table_of(text, "You type"), typed.map(&:body))
    has_statuses(table_of(text, "Exit status"), typed.map { _1.status.to_i })
    nil
  rescue Wrong => e
    e.message
  end

  private

  def move_in
    FileUtils.rm_rf(@work)
    @cwd = @home = File.join(@work, "home")
    @desk = File.join(@work, "desk")
    @with_board = File.join(@work, "bin")
    FileUtils.mkdir_p([@home, @desk, @with_board])
    FileUtils.cp(%w[smlmc smlm-verify].map { File.join(@bin, _1) }, @with_board)
    FileUtils.cp(@smlm, File.join(@with_board, "smlm"))
    FileUtils.cp_r(@schedules, @home)
    File.write(File.join(@desk, "said"), "running\n")
    write_firmware(File.join(@home, "t-deck"))
  end

  # What smlm install looks at in a file and no more: its length, the marks of a boot image for
  # an ESP32-S3 with 16 MiB of flash, that its first erase unit is written to its end, and
  # whose firmware it is.
  def write_firmware(directory)
    name = "smlmicro-#{release}-t-deck.bin"
    bytes = "\xFF".b * (@slot.header_address + @slot.unit)
    { 0 => 0xE9, 3 => 0x4F, 12 => 9, 13 => 0, @slot.unit - 1 => 0 }.each { |at, byte| bytes.setbyte(at, byte) }
    line = format("smlmicro %08x %s T-Deck\n", @slot.format, release)
    bytes[@slot.identity_address, line.bytesize] = line
    FileUtils.mkdir_p(directory)
    File.binwrite(File.join(directory, name), bytes)
    File.write(File.join(directory, "SHA256SUMS"), "#{Digest::SHA256.hexdigest(bytes)}  #{name}\n")
  end

  # Does what the page says, piece by piece, in a new home.
  def follow(steps)
    move_in
    steps.each do |step|
      step.is_a?(Typed) ? type(step) : File.write(File.join(@cwd, step.first), step.last)
    end
  end

  # The files, each a name and its text, and the commands with all that belongs to them.
  def steps(text)
    raise Wrong, "a block is not closed" if text.scan(/^```/).size != 2 * text.scan(/^```.*?^```$/m).size

    text.scan(PIECE).each_with_object([]) do |(word, body, status), steps|
      case word
      when "sh", "sh without a board" then steps << Typed.new(body, word == "sh")
      when /\A(?:sml|toml) (\S+)\z/ then steps << [$1, body]
      when "text" then say_once(steps, :answer, body)
      when nil then say_once(steps, :status, status.to_i)
      else raise Wrong, "no such block: #{word}"
      end
    end
  end

  # Gives the commands before it their answer or status, which they have once.
  def say_once(steps, what, said)
    typed = steps.last
    raise Wrong, "no command is before: #{said}" unless typed.is_a?(Typed) && typed[what].nil?

    typed[what] = said
  end

  def type(typed)
    said, status = captured(typed)
    answer = typed.answer.to_s
    wanted = typed.status.to_i
    raise Wrong, "`#{typed.body.chomp}` prints\n#{said}and not\n#{answer}" unless said == answer
    raise Wrong, "`#{typed.body.chomp}` ends with #{status} and not #{wanted}" unless status == wanted
  end

  # What the commands print, and the status of the last.
  def captured(typed)
    raise Wrong, "a command that Ctrl-C ends has no answer" if typed.status == INTERRUPTED && !typed.answer

    left = File.join(@work, "left")
    FileUtils.rm_f(left)
    script = "trap 'pwd > \"$LEFT\"' 0\n#{typed.body}"
    said, status = within(IO.popen(environment(typed.board).merge("LEFT" => left), ["/bin/sh", "-c", script],
                                   chdir: @cwd, in: File::NULL, err: %i[child out], unsetenv_others: true, pgroup: true)) do |output|
      typed.status == INTERRUPTED ? read_and_interrupt(output, typed.answer) : output.read
    end
    # A shell that Ctrl-C ends may not have come to that.
    @cwd = File.read(left).chomp if File.size?(left)
    [said, status.exitstatus || (128 + status.termsig)]
  end

  def environment(board)
    { "HOME" => @home, "PATH" => "#{board ? @with_board : @bin}:/usr/bin:/bin", "SMLM_DESK" => @desk, "LC_ALL" => "C" }
  end

  # The smlm with the desk presses Ctrl-C itself, and has ended then.
  def read_and_interrupt(output, answer)
    said = +""
    said << output.readpartial(4096) while said.bytesize < answer.bytesize || output.wait_readable(QUIET)
    Process.kill(:INT, -output.pid)
    said << output.read
  rescue EOFError
    said
  end

  # The table whose first column has that heading, with its rows alone.
  def table_of(text, heading)
    text[/^\| #{heading} .*?(?=\n\n|\z)/m] or raise Wrong, "no table under #{heading}"
  end

  # The table of commands, with the page's commands, against what the tools list.
  def lists_all(table, bodies)
    spans = quoted(table.lines.drop(2))
    listed = listed_by_tools
    # What each row is of: its command, or the last option that it has.
    rows = spans.filter_map { |span| words_of(span).last }.to_set
    raise Wrong, "a command has two rows" if spans.uniq!
    raise Wrong, "no row of the table has #{(listed - rows).to_a}" unless listed <= rows
    raise Wrong, "the tools do not list #{(rows - listed).to_a}" unless rows <= listed

    typed = bodies.join.lines.flat_map { |line| words_of(line) }.to_set
    raise Wrong, "the page does not type #{(listed - typed).to_a}" unless listed <= typed
  end

  # The commands and the options that the usage of smlm and that of smlmc build name.
  def listed_by_tools
    ["smlm", "smlmc build"].flat_map do |command|
      usage, status = captured(Typed.new("#{command}\n", false))
      raise Wrong, "#{command} alone ends with #{status}: #{usage}" if status.zero? || !usage.start_with?("usage: ")

      usage.sub("usage:", "").split(/^\s+(?=smlm)/).flat_map { |entry| words_of(entry.lstrip) }
    end.to_set
  end

  # The command of a line, and the command with each option of the line: "smlm run" and
  # "smlm run --board".  The name of a file has a dot or is IMAGE.
  def words_of(line)
    tool, word = line.split
    return [] unless %w[smlm smlmc].include?(tool)

    command = case word
              when nil, /\A-/ then tool
              when /\A[a-z]+\z/ then "#{tool} #{word}"
              else "#{tool} IMAGE"
              end
    options = line.scan(/--[\w-]+/).map { |option| "#{command} #{option}" }
    command == tool ? options : [command, *options]
  end

  def has_statuses(table, seen)
    rows = table.lines.drop(2).map { |row| row[/\A\| (\d+) \|/, 1].to_i }
    wanted = (seen + UNSEEN + statuses_of_smlm).uniq.sort
    raise Wrong, "the table has the statuses #{rows} and not #{wanted}" unless rows == wanted
  end

  def statuses_of_smlm
    source = File.read(File.join(ROOT, "tools/smlm/host_loop.h"))
    band = source[/HOST_EXIT_BAND = (\d+)/, 1].to_i
    source.scan(/HOST_EXIT_(\w+) = HOST_EXIT_BAND(?: \+ (\d+))?,/).to_h.except(UNUSED).values.map { |more| band + more.to_i }
  end
end

# One change of the page each, and what is said of it.
SEEDS = {
  "a word of an answer" => ["which names the LED's pin", "which has the LED's pin", "`smlm new lamp` prints"],
  "an answer left out" => [/^```text\nFound: [^\n]*\nStopped\..*?^```\n/m, "", "`smlm stop` prints"],
  "an answer before Ctrl-C cut short" => [/^Found: .*?^```$/m, "```", "`smlm run` prints"],
  "an exit status" => ["Exit status: 118", "Exit status: 123", "ends with 118 and not 123"],
  "the status of Ctrl-C" => ["Exit status: 130", "Exit status: 0", "ends with 130 and not 0"],
  "a status of the table" => ["\n| 120 |", "\n| 122 |", "the table has the statuses"],
  "a command without a row" => [/^\| `smlm stop` .*\n/, "", "no row of the table has"],
  "an option that others need, without a row" => [/^\| `smlm --schedule FILE` .*\n/, "", "no row of the table has"],
  "an option without a row" => [/^\| `smlmc build --places .*\n/, "", "no row of the table has"],
  "a command that is none" => ["| `smlm stop` |", "| `smlm halt` | Halts it |\n| `smlm stop` |", "the tools do not list"],
  "an option that nobody types" => ["smlm --schedule follow.sched --limit-loads 0\n", "", "the page does not type"],
  "a message" => ["`No board was chosen.`", "`No board is chosen.`", "nothing says"]
}.freeze

abort "usage: smlm_page.rb BIN SMLM PAGE SCHEDULES SLOT WORK" unless ARGV.size == 6
bin, smlm, page, schedules, slot, work = ARGV.map { |path| File.expand_path(path) }
abort "smlm_page.rb: BIN is not #{SmlmPage::BIN}" unless File.basename(bin) == SmlmPage::BIN
smlm_page = SmlmPage.new(bin:, smlm:, page:, schedules:, slot:, work:)
failures = [smlm_page.against].compact.map { "smlm page: #{_1}" }
if failures.empty?
  SEEDS.each do |what, (from, to, said)|
    found = smlm_page.against(from, to)
    failures << "smlm page: #{what}: #{found || "not found out"}" unless found&.include?(said)
  end
end
puts failures
exit(failures.empty? ? 0 : 1)