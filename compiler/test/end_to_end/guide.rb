#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# guide.rb BIN SMLM APP_RUNNER PAGES WORK
#
# Follows the pages of PAGES as a person does who reads them from the first to the last:
# types their commands, writes their programs, and holds what comes to what they print.
# The computer is a home directory in WORK, whose download is an archive of the programs
# of BIN and of SMLM, the smlm that has a board on a desk
# (tools/smlm/test/desk_command.c).  What the program on that board says is what the
# same program says on the runners' parts (APP_RUNNER, runtime/test/app_runner.c), and
# what it does there is held to what its page promises (PROMISES).
#
# The words behind the ``` of a block say what it is:
#
#   sh             commands, each of which must succeed, but smlm run where the next text
#                  is the compiler's;
#   sml FILE       the whole of a file of the project, which the reader writes; toml too;
#   sml from, to   a passage that stands once in one of the project's files, and what the
#                  reader makes of it; toml too;
#   sml            a passage of the project's files as they are; toml too;
#   text           lines of what the last command shows, run again if a file has changed;
#   text glass     what the screen shows in the end;
#
# and a block without a word is a drawing of lines.  In a table under "What you see", a code span
# is a message: it stands in the sources of smlm or smlmc or in a library's.  In one
# under "You wrote" each row is a change of the project's program (SLIPS), and its code
# spans are of what the compiler says of it.
#
# Every device of a project stands where DEVICES has it, on a pin that the page or one
# before it names, and each pin that a page numbers is where the Pico has it (EDGE).
#
# A seeded fault is a page with one change, which must be found.
#
# Run by `make check-end-to-end`.  Prints a line for each failure and exits 1 if there
# was any.

require "fileutils"
require "timeout"
require_relative "acts"

# The pages have letters that are not ASCII, whatever the locale is.
Encoding.default_external = Encoding::UTF_8

class Guide
  ROOT = File.expand_path("../../..", __dir__)
  BLOCK = /^```([^\n`]*)\n(.*?)^```$/m
  # What the reader puts in the place of these words of the first page.
  FILE = "smlmicro-download.tar.gz"
  DIRECTORY = FILE.delete_suffix(".tar.gz")
  # The Pico's pins from 1 to 40: down its left side and up its right one.
  EDGE = %w[GP0 GP1 GND GP2 GP3 GP4 GP5 GND GP6 GP7 GP8 GP9 GND GP10 GP11 GP12 GP13 GND GP14 GP15
            GP16 GP17 GND GP18 GP19 GP20 GP21 GND GP22 RUN GP26 GP27 GND GP28 ADC_VREF 3V3 3V3_EN
            GND VSYS VBUS].freeze
  PLACE = /`(\w+)`, pin (\d+)(?:[: (]+(left|right) side, (?:the )?(\w+)(?: one)? (?:from|at) the (top|bottom))?/
  ORDER = %w[last second third fourth fifth sixth seventh eighth].freeze
  # What the project files say of each device, wherever a page has it.
  LED = '"GP15"'
  DEVICES = {
    "led" => LED, "lamp" => LED, "button" => '{ at = "GP14", pull = "up" }',
    "climate" => '{ at = "PULSES", line = "GP17" }', "speaker" => '{ at = "GP16", end = "low" }',
    "oled" => '{ at = "I2C", address = 0x3C, speed = 400000 }'
  }.freeze
  SECONDS = 60
  LINES = 3000
  # The mistakes of the table "You wrote", in the order of its rows.
  SLIPS = [["Pin.set", "Pin.Set"], ["true);", "true)"], ["Milliseconds 600", "Milliseconds 2.5"]].freeze
  LEFT = "\nThe program runs on. To stop it: smlm stop\n"

  class Wrong < StandardError; end

  # PROMISES: for each page, what each program does that its smlm run starts.
  def initialize(bin:, smlm:, runner:, pages:, work:, promises:)
    @bin = bin
    @smlm = smlm
    @runner = runner
    @pages = pages
    @work = work
    @promises = promises
  end

  # What is wrong with the pages, or nil.  CHANGES are of a page's text, by its name.
  def against(changes = {})
    move_in
    @named = +""
    names = Dir.children(@pages).grep(/\A\d.*\.md\z/).sort
    raise Wrong, "the pages are #{names}" unless names == @promises.keys

    [*names, "when-it-does-not-work.md"].each do |name|
      follow(name, changed(File.read(File.join(@pages, name)), changes[name]))
    rescue Wrong => e
      raise Wrong, "#{name}: #{e.message}"
    end
    nil
  rescue Wrong => e
    e.message
  end

  private

  def changed(text, change)
    change&.each { |from, to| text.sub!(from) { to } or abort "guide.rb: no page has #{from}" }
    text
  end

  # An empty home, and the archive that the reader fetches.
  def move_in
    FileUtils.rm_rf(@work)
    @home = File.join(@work, "home")
    @desk = File.join(@work, "desk")
    unpacked = File.join(@work, DIRECTORY)
    FileUtils.mkdir_p([@home, @desk, File.join(unpacked, "bin"), File.join(unpacked, "firmware")])
    FileUtils.cp(%w[smlmc smlm-verify].map { File.join(@bin, _1) }, File.join(unpacked, "bin"))
    FileUtils.cp(@smlm, File.join(unpacked, "bin/smlm"))
    stand_in(File.join(unpacked, "bin/picotool"), 'test "$1 $2 $3" = "load -v -x" && test -s "$4"')
    File.write(File.join(unpacked, "firmware/smlmicro-#{release}-pico.uf2"), "a firmware\n")
    FileUtils.cp_r(File.join(ROOT, "examples"), unpacked)
    run!("tar", "-czf", FILE, DIRECTORY, chdir: @work)
    @cwd = @home
    @path = "/usr/local/bin:/usr/bin:/bin"
    @last = @acts = @shown = nil
  end

  def stand_in(path, line)
    File.write(path, "#!/bin/sh\n#{line}\n")
    File.chmod(0o755, path)
  end

  def release = File.read(File.join(ROOT, "runtime/CMakeLists.txt"))[/^set\(SMLM_RELEASE "?([\w.-]+)"?\)/, 1]

  def follow(name, text)
    @promised = @promises.fetch(name, []).dup
    @named << text.gsub(BLOCK, "")
    places(text)
    from = nil
    blocks = text.scan(BLOCK)
    raise Wrong, "a block is not closed" if text.scan(/^```/).size != 2 * blocks.size

    blocks.each_with_index do |(word, body), i|
      case word
      when "" then raise Wrong, "a block that says not what it is: #{body}" unless body.include?("----")
      when "sh" then body.each_line(chomp: true) { type(_1, blocks[i + 1]) }
      when "text" then shows(body)
      when "text glass" then glass(body)
      when "sml from", "toml from" then from = body
      when "sml to", "toml to" then replace(from, body)
      when "sml", "toml" then stands(body)
      when /\A(?:sml|toml) (\w+\.(?:sml|toml))\z/ then write($1, body)
      else raise Wrong, "no such block: #{word}"
      end
    end
    run_again if @stale
    raise Wrong, "it runs #{@promised.size} programs fewer than PROMISES has" unless @promised.empty?

    text.scan(/^\| What you see .*?\n\n/m) { |table| messages(table) }
    text.scan(/^\| You wrote .*?\n\n/m) { |table| slips(table) }
  end

  # Each pin with a number is the one of that number, on the side and in the place stated.
  def places(text)
    text.scan(PLACE) do |name, number, side, order, from|
      raise Wrong, "pin #{number} has a side and no place" if !side && $~.post_match.match?(/\A[: (]+(left|right) side/)

      pin = number.to_i
      right = EDGE.fetch(pin - 1) == name
      if side
        down = side == "left" ? pin : 41 - pin
        nth = from == "top" ? down : 21 - down
        right &&= (side == "left") == (pin <= 20) && ORDER.index(order) == nth - 1
      end
      raise Wrong, "pin #{number} is not #{[name, side, order, from].compact.join(" ")}" unless right
    end
  end

  # The reader types a line; BLOCK, the next one, says whether the compiler is to refuse.
  def type(line, block)
    typed = line.sub("ADDRESS", "file://#{@work}/#{FILE}").gsub(/\bFILE\b/, FILE).gsub("DIRECTORY", DIRECTORY)
    expect_refusal(block&.first == "text" ? block.last : "")
    case typed
    when /\Anano (\S+)\z/
      raise Wrong, "#{line}: there is no such file" unless File.exist?(File.join(@cwd, $1))
    when "smlm run" then run_project
    else command(typed)
    end
  end

  def expect_refusal(shown) = @refused = shown.start_with?("smlmc build:")

  def command(line)
    state = File.join(@work, "state")
    @shown, status = captured({ "STATE" => state }, "/bin/sh", "-c", "#{line} && { pwd; echo \"$PATH\"; } > \"$STATE\"")
    raise Wrong, "#{line}: #{@shown}" unless status.success?

    @cwd, @path = File.read(state).lines(chomp: true)
    @last = line
    @stale = false
  end

  # What a command of the reader's says and how it ends, under a deadline.
  def captured(more, *argv)
    environment = { "HOME" => @home, "PATH" => @path, "SMLM_DESK" => @desk, "LC_ALL" => "C" }.merge(more)
    within(IO.popen(environment, argv, chdir: @cwd, in: File::NULL, err: %i[child out], unsetenv_others: true, pgroup: true), &:read)
  end

  # The same of a program that the reader's PATH finds.
  def program(*argv) = captured({}, "/bin/sh", "-c", 'exec "$0" "$@"', *argv)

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

  # smlm run: the program does on the runners' parts what the page promises, and the board
  # on the desk says what it said there.
  def run_project
    @last = "smlm run"
    @stale = false
    @acts = nil
    said = @refused ? "running\n" : what_it_says
    File.write(File.join(@desk, "said"), said)
    @shown, status = program("smlm", "run")
    raise Wrong, "smlm run: #{@shown}" if status.success? == @refused

    @shown = @shown.delete_suffix(LEFT)
  end

  # Runs the project's program on the runners' parts and judges it; the desk's file said.
  def what_it_says
    devices_stand
    image = File.join(@work, "project.img")
    message, status = build(image)
    raise Wrong, message unless status.success? && message.empty?

    ended = run_image(image)
    promise = @promised.shift or raise Wrong, "a program that nothing was promised of"
    wrong = @acts.fault || promise.call(@acts)
    raise Wrong, wrong if wrong

    texts = @acts.said_by.first(12).map { |slot, text| "#{slot} #{spelled(text)}\n" }
    [ended ? "returned\n" : "running\n", *texts].join
  end

  # The project's devices stand as DEVICES says, on pins that the pages have named.
  def devices_stand
    table = File.read(files.grep(/toml\z/).first)[/^\[devices\]\n(.*?)(?=^\[|\z)/m, 1]
    table.lines.grep(/\A\s*[^#\s]/) do |line|
      name, value = line.sub(/ *#.*/, "").strip.split(/ *= */, 2)
      pins = value.scan(/GP\d+/).all? { |pin| @named.include?("`#{pin}`") }
      raise Wrong, "#{name} is on #{value}" unless DEVICES[name] == value && pins
    end
  end

  def run_again = @last == "smlm run" ? run_project : command(@last)

  def build(image) = program("smlmc", "build", *files.sort.reverse, image)

  # Reads what a program did, as far as LINES lines tell; whether it came to its end.
  def run_image(image)
    output = IO.popen([@runner, image, "1000000", "0", "0", "-", "0", PRESSES], in: File::NULL, pgroup: true)
    lines, status = within(output) { _1.each_line(chomp: true).first(LINES) }
    @acts = Acts.new(lines)
    return false if lines.size == LINES
    return lines.last == "quiet" if status.success? && %w[quiet cut].include?(lines.last)

    raise Wrong, "the runner ends with #{lines.last}"
  end

  # A text as a board's firmware spells it in a line.
  def spelled(text)
    text.bytes.map do |byte|
      case byte
      when 10 then "\\n"
      when 92 then "\\\\"
      when 32..126 then byte.chr
      else format("\\x%02x", byte)
      end
    end.join
  end

  # The page's lines stand side by side in what the last command shows.
  def shows(body)
    if @stale
      expect_refusal(body)
      run_again
    end
    raise Wrong, "`#{@last}` does not show\n#{body}but\n#{@shown}" unless "\n#{@shown}".include?("\n#{body}")
  end

  def glass(body)
    lines = glasses(@acts.sent(@acts.screen)).first&.lines&.join("\n")&.strip
    raise Wrong, "the screen shows #{lines.inspect}" unless lines == body.strip
  end

  def files = Dir.glob(File.join(@cwd, "*.{sml,toml}"))

  def write(name, body)
    path = File.join(@cwd, name)
    raise Wrong, "#{name} is no file of the project" unless File.exist?(path)

    File.write(path, body)
    @stale = true
  end

  def replace(from, to)
    # The end of a line may follow, as a note does.
    found = files.select { |path| File.read(path).scan(from.chomp).size == 1 }
    raise Wrong, "not once in a file: #{from}" unless found.size == 1

    File.write(found.first, File.read(found.first).sub(from.chomp) { to.chomp })
    @stale = true
  end

  def stands(body)
    return if files.any? { |path| File.read(path).gsub(/ +#.*$/, "").include?(body.chomp) }

    raise Wrong, "no file of the project has: #{body}"
  end

  # The messages of a table are texts of the programs and of the libraries, whose
  # literals are written over several lines and with places for names.
  def messages(table)
    table.lines.grep(/\A\|/).drop(2).each do |row|
      row.split(" | ").first.scan(/`([^`]+)`/).flatten.each do |message|
        raise Wrong, "nothing says: #{message}" unless sources.include?(message)
      end
    end
  end

  def slips(table)
    rows = table.lines.grep(/\A\|/).drop(2).map { |row| row.split(" | ", 2).last.scan(/`` ?(.+?) ?``/).flatten }
    raise Wrong, "the table has not #{SLIPS.size} rows" unless rows.size == SLIPS.size

    program = files.find { |path| path.end_with?(".sml") }
    whole = File.read(program)
    rows.zip(SLIPS) do |messages, (right, wrong)|
      File.write(program, whole.sub(right) { wrong })
      said, = build(File.join(@work, "slip.img"))
      raise Wrong, "of #{wrong} the compiler says #{said}" unless messages.any? && messages.all? { said.include?(_1) }
    end
    File.write(program, whole)
  end

  def sources
    @sources ||= Dir.glob(File.join(ROOT, "{tools/smlm/*.c,compiler/{bin,lib}/**/*.ml,libraries/*/*.sml}"))
                    .map { |path| File.read(path).gsub(/"\s*\n\s*"|\\\n\s*/, "") }.join
  end

  def run!(*argv, **) = system(*argv, **) || abort("guide.rb: #{argv.first} failed")
end

# The first process switches its first device: lit and dark by turns, for so many thousandths
# of a second each, of which the runner's clock may add a few.
def flashes(*times)
  lambda do |acts|
    levels = acts.levels(0)
    spaces = levels.each_cons(2).map { |(from, _, _), (to, _, _)| to - from }.first(2 * times.size)
    wanted = times.cycle.first(spaces.size)
    turns = levels.map(&:last)
    next if spaces.size == 2 * times.size && turns.each_with_index.all? { |on, i| on == i.even? } &&
            spaces.zip(wanted).all? { |space, time| space.between?(time, time + 5) }

    "the light changes after #{spaces} thousandths, not #{times}"
  end
end

# The hand on the runner's button, the first device of its process (runner_devices.h): it
# bounces, up and down by turns, and is held from the sixth look on for 20 looks; it is let
# go for 20, and held again: 0 button, 1 lamp.
PRESSES = "0:1,1,1,1,1,20,20"
LOOKS = [false, true, false, true, false, true, true, true].freeze
follows_the_button = lambda do |acts|
  lit = acts.levels(0).map(&:last)
  "the light is #{lit.first(8)} for #{LOOKS}" unless lit.first(8) == LOOKS
end
changes_at_a_press = lambda do |acts|
  lit = acts.levels(0).map(&:last)
  "the light is #{lit}" unless lit.size > 60 && lit.chunk(&:itself).map { |on, looks| [on, looks.size] }.first(2) ==
                                               [[false, 6], [true, 40]] && lit.drop(46).none?
end
blinks_and_counts = lambda do |acts|
  flashes(250, 250).call(acts) || ("it says #{acts.said_by}" if acts.said_by != [[1, "press 1"], [1, "press 2"]])
end

# The first readings of the runners' DHT11, in whole degrees Celsius.
WARMTH = [26, 27].freeze
says_the_warmth = lambda do |acts|
  said = acts.said.map(&:last).grep(/\A\d/).first(2)
  "it says #{said}" unless said == WARMTH.map { |degrees| "#{degrees} C" }
end
lights_when_warm = lambda do |acts|
  lit = acts.levels(0).map(&:last)
  "the light is #{lit.first(4)}" unless lit.first(4) == [true, true, false, false]
end
plays = ->(acts) { "it plays nothing" if acts.calls(0, 0).size < 9 }
shows_a_page = ->(acts) { "the screen shows nothing" if glasses(acts.sent(acts.screen)).empty? }

PROMISES = {
  "1-first-blink.md" => [flashes(250, 250)],
  "2-what-the-words-mean.md" => [flashes(50, 950)],
  "3-a-change-and-a-mistake.md" => [flashes(100, 100, 100, 700)] * 2,
  "4-a-button.md" => [follows_the_button, changes_at_a_press],
  "5-two-things-at-once.md" => [blinks_and_counts],
  "6-a-sensor.md" => [says_the_warmth],
  "7-a-screen.md" => [shows_a_page, shows_a_page],
  "8-where-to-go-next.md" => [lights_when_warm, plays]
}.freeze

# One change of a page each: a word of a program that the compiler refuses, one that it
# takes, a line of an output, a passage that no program has, and a message.
SEEDS = {
  "a word that is none" => ["1-first-blink.md", '"GP15"', '"GP15'],
  "a word turned around" => ["4-a-button.md", "then not lit", "then true"],
  "a word left out" => ["5-two-things-at-once.md", "count (button, state, n + 1)", "count (button, state, n)"],
  "a pull" => ["4-a-button.md", 'pull = "up" }', 'pull = "down" }'],
  "a pin of a project" => ["6-a-sensor.md", 'line = "GP17"', 'line = "GP71"'],
  "a pin of a table" => ["7-a-screen.md", "pin 36: right side, the fifth", "pin 36: right side, the fourth"],
  "a time" => ["3-a-change-and-a-mistake.md", "Milliseconds 600", "Milliseconds 500"],
  "a line of an output" => ["5-two-things-at-once.md", "listener: press 2", "listener: press 3"],
  "a line of a refusal" => ["3-a-change-and-a-mistake.md", "did you mean `flash`?", "do you mean `flash`?"],
  "a line of the screen" => ["7-a-screen.md", "33 %\n```", "34 %\n```"],
  "a passage" => ["2-what-the-words-mean.md", "fun blink led =", "fun blink lamp ="],
  "a mistake's message" => ["3-a-change-and-a-mistake.md", "is probably missing", "is missing"],
  "a message" => ["when-it-does-not-work.md", "No board found.", "No board is found."]
}.freeze

abort "usage: guide.rb BIN SMLM APP_RUNNER PAGES WORK" unless ARGV.size == 5
bin, smlm, runner, pages, work = ARGV.map { |path| File.expand_path(path) }
guide = Guide.new(bin:, smlm:, runner:, pages:, work:, promises: PROMISES)
failures = [guide.against].compact.map { "guide: #{_1}" }
if failures.empty?
  SEEDS.each do |what, (page, from, to)|
    failures << "guide: #{what}: not found out" unless guide.against({ page => { from => to } })
  end
end
puts failures
exit(failures.empty? ? 0 : 1)
