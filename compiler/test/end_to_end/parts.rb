#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# parts.rb SMLMC RUNNER PAGES EXAMPLES WORK
#
# Builds each program that a page about a part prints, from the page's own text and with the
# project file that the page prints for it (page_programs.rb), runs it on the stand-in parts of
# RUNNER (runtime/test/app_runner.c), and holds it to what PLAYS says of it: what it does
# there, or that it is one of EXAMPLES, whose own test says what it does.  A program for a part
# that the runner has not, a keyboard or a clock, runs as it is printed, and then beside a part
# that answers as that one would.
#
# PLAYS has the pages of PAGES that print a program and are held by no other test, each with a
# play for every program, in order.  A library that a page shows whole (files_of) stands in the
# project of each of the page's programs, and one that ships is there as LIBRARIES has it.
#
# Not looked at: what is no whole program; and what a project file says of a device but its name,
# the keys and an address, since smlmc takes any pin, and the runner does not print the pull, the
# order, the speed or, before an output is let go, its end.
#
# A seeded fault is a page with one change, which must be found, by the words behind it.
#
# Run by `make check-end-to-end`.  Prints a line for each failure and exits 1 if there was any.

require_relative "on_a_desk"
require_relative "page_programs"

abort "usage: parts.rb SMLMC RUNNER PAGES EXAMPLES WORK" unless ARGV.size == 5
SMLMC, RUNNER, PAGES, EXAMPLES, WORK = ARGV

# A program, by its page and its place there from 0, with its project file and the page's libraries.
Printed = Data.define(:page, :place, :project, :text, :files)

# A play takes a desk, the name of the program there and the Printed, and gives what there is
# to say against it, or nil.
def does(**how, &judge) = ->(desk, name, _) { desk.against(name, **how, &judge) }

# The program ends without a fault, or goes on without one.
RUNS = does { nil }

# The first lines that it says, one behind another after EVERY thousandths of a second where that
# is stated.
def says(*lines, every: nil, **how)
  does(**how) do |acts|
    times, said = acts.said.first(lines.size).transpose
    said == lines ? (off_pace(times, every) if every) : "it says #{said}"
  end
end

def off_pace(times, every)
  paces = times.each_cons(2).map { |from, to| to - from }
  "its pace is #{paces}" unless paces.all? { |pace| pace.between?(every, every + 30) }
end

# One play behind another, to the first that has something to say.
def all(*plays) = ->(*program) { plays.lazy.filter_map { |play| play.call(*program) }.first }

# The first so many blocks that a speaker plays are blocks that a microphone recorded, one behind
# another.
def says_it_again(microphone, speaker, blocks, **how)
  does(**how) do |acts|
    heard, played = acts.lent(microphone), acts.sent(speaker).first(blocks)
    is_heard = played.size == blocks && heard.each_cons(blocks).include?(played)
    "it plays #{played.size} blocks, which are not among the #{heard.size} that it recorded" unless is_heard
  end
end

# The compiler refuses it.
def refused(words)
  lambda do |desk, name, _|
    said = desk.against(name) { nil }
    is_refused = said&.start_with?(Desk::NO_RUN) && said.include?(words)
    "it is not refused with the words #{words}: #{said}" unless is_refused
  end
end

# It is an example, but for the notes, which stand in one of the two only.
def example(name)
  is_the_example = lambda do |_, _, printed|
    shipped = File.join(EXAMPLES, name, name)
    if bare(printed.text) != bare(File.read("#{shipped}.sml"))
      "it is not the program of examples/#{name}"
    elsif settings(printed.project) != settings(File.read("#{shipped}.toml"))
      "its project file is not that of examples/#{name}"
    end
  end
  all(RUNS, is_the_example)
end

def bare(program) = program.gsub(/\(\*.*?\*\)/m, "").split
def settings(project) = project.gsub(/ *#.*$/, "").split

# Bytes that a program sends to its part before all else, as SML/M writes the call.
def sent_first(part, *bytes)
  written = bytes.map { |byte| "#{byte}:u8" }.join(", ")
  "I2c.exchange (#{part}, 0, fn room => Buffer.buildInto (room, <<#{written}>>))"
end

# The runner's part at 0x68 keeps what it is told, and its register 0 is all that a keyboard
# answers.  So this is a keyboard on which one key is typed for ever, or none.
def with_key(code, before)
  typed = "(ignore (#{sent_first("keys", 0, code)}); "
  { project: { "0x55" => "0x68" }, program: { before => typed + before, /\z/ => ")" } }
end

# What the keyboard of a T-Deck's piano has the speaker play, over and over, while CODE is held: the
# first pitch of the sound, by the first half of its wave.
def plays(code, samples)
  does(**with_key(code, "run (keys, speaker)\n")) do |acts|
    sounds = acts.sent(1).select { |block| block.size == 512 }.map { |block| block.take_while { _1 == 0xAF }.size }
    "a half wave has #{sounds.uniq} samples" unless sounds.size > 10 && sounds.include?(samples)
  end
end

# The registers of a clock at five past six in the evening, on 1 January 2027.
AT_FIVE_PAST_SIX = [0, 0, 0x05, 0x18, 1, 0x01, 0x01, 0x27].freeze

RED, GREEN, BLUE = [16, 8, 0].map { |place| 60 << place }

# The dots that a color screen is sent, one picture after another: each its left and upper edge
# and its rows of colors.  The glass lies on its side, so a column of its memory is a row here.
def pictures_in_color(acts)
  commands = acts.sent(0).slice_when { |_, bytes| bytes.size == 1 }.map do |(command), *data|
    [command, data.flatten.each_slice(2).map { |high, low| (high << 8) | low }]
  end
  commands.each_cons(3).filter_map do |(down, (top, bottom)), (along, (left, _)), (dots, colors)|
    next if [down, along, dots] != [0x2A, 0x2B, 0x2C]

    [left, top, colors.each_slice(bottom - top + 1).to_a.transpose]
  end
end

# The text of a picture in the color INK, whose upper line is in the font of these cells.
def text_in(rows, ink, font, width, height)
  dots = rows.first(height).map { |row| row.map { |color| color == ink ? "1" : "0" }.join }
  cells = (0...dots.first.size).step(width).map { |x| dots.map { |row| row[x, width].to_i(2) } }
  cells.map { |cell| font.fetch(cell, "?") }.join.rstrip
end
LARGE = font("spleen-16x32", [32, *48..57])

# The first pages of a small screen, by their first lines: DEVICE is its number.
def shows(*pages, device: 0)
  does do |acts|
    shown = glasses(acts.sent(device)).first(pages.size)
             .map { |glass| glass.lines.join("\n").rstrip }
    "it shows #{shown}" if shown != pages
  end
end

# The first two lines of a display of characters.
def prints(*lines, device: 0)
  does do |acts|
    shown = character_lines(acts.sent(device)).first(2)
    "it prints #{shown}" if shown != lines
  end
end

# The lines that a program says, without their times.
def words_of(acts) = acts.said.map(&:last)

# The part of the glass's 128 dots, or of a column's 40, that stands for a reading.
def share(reading, whole) = reading * whole / 65_535

# What a servo, by its device's number, is told: the angle of each pulse.
def angles(acts, servo) = acts.calls(servo, 0).map { |(_, high), _| ((high - 500_000) * 180 / 2_000_000.0).round }

# A servo follows the runner's sensor: 0 imu, 1 servo.
FOLLOWS = does do |acts|
  shown = angles(acts, 1).first(6)
  "the servo is told #{shown}" if shown != [90, 112, 45, 90, 92, 180]
end

# A robot goes by how far the runner's sensor sees: something at a meter, at 200 mm, nothing,
# and at 20 mm.
AHEAD, TURNED, STOPPED = [50, 50], [50, -50], [0, 0]
HEART = %w[0110110 1111111 1111111 0111110 0011100 0001000].freeze

PLAYS = {
  "analog.md" => [example("joystick")],
  # 0 button, 1 led.
  "buttons.md" => [
    does do |acts|
      looks = acts.calls(0, 0).map { |_, (level)| level }
      lit = acts.calls(1, 0).map { |(on), _| on }
      expected = looks.map { |level| 1 - level }
      "the LED is #{lit} for the looks #{looks}" if looks.uniq.size != 2 || lit != expected
    end,
    example("switch")
  ],
  # What it shows, desk.rb holds.
  "compass.md" => [example("needle")],
  "chance.md" => [
    does do |acts|
      is_a_throw = words_of(acts).join("|").match?(/\Ayou throw [1-6] and [1-6]\z/)
      "it says #{words_of(acts)}" unless is_a_throw
    end
  ],
  "climate.md" => [
    says("79 F"),
    example("climate"),
    says("26 C, 33 %", "no DHT11 answers: look at its three wires"),
    says("77 F")
  ],
  "clock.md" => [
    all(RUNS, says("18:05", program: {
      "  let val {" => "  let val _ = #{sent_first("clock", *AT_FIVE_PAST_SIX)}\n      val {"
    })),
    does do |acts|
      sent = acts.sent(0).first
      if sent != [0, 0, 0, 0x12, 1, 0x01, 0x01, 0x27] then "the clock is sent #{sent}"
      elsif words_of(acts) != ["the clock is set"] then "it says #{words_of(acts)}"
      end
    end
  ],
  "color-leds.md" => [
    example("rainbow"),
    # Each tick puts out one LED and lights the next.
    does do |acts|
      set = acts.calls(0, 1).map(&:first).first(10)
      expected = (0..4).flat_map { |tick| [[tick % 4, 0], [(tick + 1) % 4, RED]] }
      "it sets #{set}" if set != expected || acts.calls(0, 2).size < 5
    end
  ],
  "color-lights.md" => [
    does(lines: 5000) do |acts|
      bars = acts.frames(0).map { |colors| colors.each_slice(64).map(&:uniq) }
      "it shows #{bars}" if bars != [[[RED], [GREEN], [BLUE], *[[0]] * 29]]
    end
  ],
  "distance.md" => [says("1000 mm"), example("sonar")],
  "i2c.md" => [says("0 0 1000"), says("104", "104", "104", every: 1000)],
  "keyboard.md" => [
    all(RUNS, says("h", "h", "h", **with_key(0x68, "echo keys\n"))),
    all(example("keyboard"),
        says("type something, then press Enter", "", "", **with_key(0x0D, "( Log.line"))),
    all(RUNS, says("1", "2", "3", every: 1000, **with_key(0, "case Keyboard.start")))
  ],
  "lcd.md" => [
    prints("21 C", "28 %"),
    all(example("lcd"), prints("The chip has", "-2 \xDFC".b, device: 1)),
    all(says("it is there"), prints("Hello!", ""))
  ],
  "light.md" => [says("109 lx"), says("109 lx")],
  "log.md" => [
    says("count 1", "count 2", "count 3", every: 1000),
    refused("saying a line, which build-time evaluation may not run"),
    says("ready")
  ],
  # 0 back, 1 forward, each by the time in thousandths of a second and the part of a wave of
  # 50000 that is high.
  "microphone.md" => [
    says("54 decibels", "100 decibels", "54 decibels", every: 500),
    all(example("clap"), does do |acts|
      # A clap a second, and waitFor may look up to 20 ms behind one.
      turns = acts.levels(0).first(4)
      apart = turns.map(&:first).each_cons(2).drop(1).map { |from, to| to - from }
      right = turns.map(&:last) == [false, true, false, true] &&
        apart.all? { |time| time.between?(960, 1040) }
      "the lamp is set #{turns}" unless right
    end)
  ],
  # A finger that comes and goes twice, each time for longer than the button's two looks; and one
  # that is there at every second look.
  "touch.md" => [
    all(example("touch"), does(hands: { 1 => [3, 4, 4, 4, 9999] }) do |acts|
      lit = acts.levels(0).map(&:last).chunk_while { _1 == _2 }.map(&:first)
      "the lamp is set #{lit}" unless lit == [false, true, false]
    end),
    says("let go", "touched", "let go", hands: { 0 => [1, 1, 9999] })
  ],
  # A room that is dark for a while, by the hand on the first row, the sixth of the pins: the LEDs
  # light and go dark again.  The second program says its numbers, a second apart
  # and the end of a round and a measurement more.
  "light-level.md" => [
    all(example("night_light"), does(hands: { 5 => [200, 10, 10, 200] }, pace: 1, lines: 60_000) do |acts|
      seen = acts.led_pictures(process: 1, columns: 0, rows: 5).map { |rows, _| rows.join.count("1") }
      "it lights #{seen} LEDs" unless seen.first(3) == [0, 25, 0]
    end),
    says("200", "10", "90", every: 1020, hands: { 5 => [200, 10, 90] }, pace: 1, lines: 60_000)
  ],
  # The other board says what it heard once more.
  "radio.md" => [
    says("hello", "hello", "hello"),
    # A press is a heart to the other board, and its heart a second of light, where the pin is low.
    does(hands: { 0 => [2, 3, 9999] }) do |acts|
      heart = [1, *"heart".bytes]
      levels = acts.levels(0)
      if acts.sent(2) != [heart] then "it sends #{acts.sent(2)}"
      elsif levels.map(&:last) != [true, false, true] then "the lamp is set #{levels}"
      elsif !(levels[2][0] - levels[1][0]).between?(1000, 1030) then "it is lit #{levels}"
      end
    end,
    does do |acts|
      changes = ->(count) { [3, count, 0, 0, 0, *"changes".bytes] }
      sent = acts.sent(1).first(3)
      "it sends #{sent}" unless sent == [changes.(0)] * 3
    end
  ],
  "motors.md" => [
    does do |acts|
      back, forward = [0, 1].map do |output|
        acts.timed_calls(output, 0).map { |clock, (_, high), _| [clock / 1000, high] }
      end
      if forward != [[0, 25_000], [2, 0], [4, 0]] then "forward is #{forward}"
      elsif back != [[0, 0], [2, 25_000], [4, 0]] then "back is #{back}"
      end
    end,
    example("second_hand")
  ],
  "relay-and-detectors.md" => [
    says("somebody moves", "nobody", "somebody moves", "nobody"),
    example("visitor"),
    # 0 rain.
    does do |acts|
      readings = acts.calls(0, 1).map { |_, (reading)| reading }.first(7)
      expected = readings.map { |reading| "#{reading}: #{reading < 45_000 ? "take the washing in" : "dry"}" }
      times, said = acts.said.first(7).transpose
      said == expected && readings.uniq.size > 2 ? off_pace(times, 2000) : "of #{readings} it says #{said}"
    end
  ],
  "screens.md" => [
    shows("Hello!"),
    shows("0", "1", "2"),
    # 0 left, 1 right.
    all(shows("left"), shows("right", device: 1)),
    example("screen"),
    example("fan"),
    # The clock, whose faces desk.rb holds.
    RUNS,
    # The heart, and then a column and a bar for each reading: 0 knob, 1 oled.
    does(lines: 20_000) do |acts|
      heart, *graphs = glasses(acts.sent(1)).first(9)
      readings = acts.calls(0, 1).map { |_, (reading)| reading }.first(8)
      drawn = graphs.map do |glass|
        [glass.dots(127, 0, 1, 40).count("1"), glass.dots(0, 40, 128, 1).first.count("1")]
      end
      expected = readings.map { |reading| [share(reading, 40), share(reading, 128)] }
      beating = heart.dots(60, 56, 7, 6)
      if beating != HEART then "the heart is #{beating}"
      elsif drawn != expected || readings.uniq.size < 3 then "of #{readings} it draws #{drawn}"
      end
    end,
    # The dot on 25 LEDs, whose pictures desk.rb holds.
    RUNS,
    # 0 bus, 1 command, 2 light.
    does(lines: 60_000) do |acts|
      _, (left, top, rows) = pictures_in_color(acts)
      shown = [left, top, rows.first.size, rows.size, text_in(rows, 0xFFFF, MEDIUM, 8, 16)]
      if shown != [0, 0, 320, 240, "Hello!"] then "it shows #{shown}"
      elsif acts.calls(2, 0) != [[[1], []]] then "the light is #{acts.calls(2, 0)}"
      end
    end,
    does(lines: 60_000) do |acts|
      _, bar, *counts = pictures_in_color(acts).first(5)
      fields = counts.map do |left, top, rows|
        [left, top, rows.flatten.uniq.sort, text_in(rows, 0xFFE0, LARGE, 16, 32)]
      end
      expected = %w[0 1 2].map { |digit| [0, 100, [0x001F, 0xFFE0], digit] }
      if bar != [0, 0, [[0xF800] * 320] * 10]
        "the bar is at #{bar.first(2)}, of #{bar.last.flatten.tally}"
      elsif fields != expected then "the counts are #{fields}"
      elsif acts.calls(2, 0) != [[[1], []]] then "the light is #{acts.calls(2, 0)}"
      end
    end
  ],
  # A is down for some tenths of a second, and the runners' other board says it again, of which
  # nothing is lost that short (0 button, 1 microphone, 2 speaker).
  "voice.md" => [
    says_it_again(1, 2, 8, hands: { 0 => [2, 10, 9999] }, lines: 20_000),
    example("voice_messages"), # What it does, desk.rb holds.
    RUNS
  ],
  # Four seconds are 132 blocks and a part of one.
  "recording.md" => [
    all(example("say_again"), says_it_again(2, 3, 133, lines: 60_000)),
    says_it_again(1, 2, 1, lines: 60_000),
    # Twenty seconds by the denser codec.
    says_it_again(0, 1, 500, lines: 200_000)
  ],
  "sounds.md" => [
    RUNS,
    all(example("piano"), plays(0x61, 31), plays(0x20, 16)),
    says("1", "2", "3", every: 1000)
  ],
  "spi.md" => [example("dial")],
  "programs-with-libraries.md" => [
    all(says("it begins", "it is over"),
        does { |acts| "it is over after #{acts.said.last.first}" unless acts.said.last.first.between?(2000, 2030) }),
    # 0 servo.
    does do |acts|
      times = acts.timed_calls(0, 0).first(4).map(&:first)
      told = angles(acts, 0).first(4)
      told == [45, 135, 45, 135] ? off_pace(times, 1000) : "the servo is told #{told}"
    end,
    FOLLOWS,
    # 0 left_back, 1 left_forward, 2 right_back, 3 right_forward, in percent of a wave.
    does do |acts|
      back, ahead, right_back, right_ahead = (0..3).map do |output|
        acts.calls(output, 0).map { |(period, high), _| high * 100 / period }.first(4)
      end
      told = [ahead.zip(back), right_ahead.zip(right_back)].map { |waves| waves.map { |on, off| on - off } }.transpose
      "the motors are told #{told}" if told != [AHEAD, TURNED, STOPPED, TURNED]
    end,
    # The tune's process has the speaker alone.
    all(FOLLOWS, does do |acts|
      pitches = acts.timed_calls(0, 0, process: 1).first(6)
      sounds = pitches.map { |_, (period, high), _| high.zero? ? 0 : (1_000_000_000.0 / period).round }
      "it plays #{sounds}" if sounds != [262, 330, 392, 523, 0, 262]
    end),
    example("heart")
  ],
  # The chip of the runner warms by 0.625 degrees a reading, from 1.25 below zero on.
  "temperature.md" => [says("3437", "13437", "23437")],
  # What the second does is in desk.rb, with a fault of the library.
  "tones.md" => [example("tune"), RUNS],
  "watching.md" => [
    does { |acts| "it shows #{acts.frames(0)}" if acts.frames(0) != [[0xFF0000]] }
  ],
  "writing-a-library.md" => [
    # 0 pot, whose readings are the runner's own.
    does do |acts|
      readings = acts.calls(0, 1).map { |_, (reading)| reading }.first(8)
      expected = readings.map { |reading| "#{((52_000 - reading) * 100 / 30_000).clamp(0, 100)} %" }
      "of #{readings} it says #{words_of(acts).first(8)}" if words_of(acts).first(8) != expected || expected.uniq.size < 2
    end,
    says("it is number 104")
  ]
}.freeze

# Each a change of a page that must be found, and words of what is said then.
SEEDS = {
  "buttons.md" => {
    "a word of an example" => ["fromMilliseconds 10", "fromMilliseconds 20", "2: it is not the program of examples/switch"],
    "a key of an example" => ["lamp = \"D7\"", "lamp = \"D6\"", "2: its project file is not that of examples/switch"]
  },
  "voice.md" => { "a voice that is not sent" => ["Voice.send (voice, ", "ignore (", "1: it plays 0 blocks"] },
  "recording.md" => { "a word of an example" => ["val length = 4000", "val length = 3000", "1: it is not the program of examples/say_again"] },
  "clock.md" => { "a word of a program" => ["two hour ^", "two minute ^", "1: it says [\"05:05\"]"] },
  "color-leds.md" => { "a library that is not named" => ["libraries = [\"strip\"]\n", "", "there is no structure `Strip`"] },
  "color-lights.md" => { "a number of a program" => ["pixel < 128", "pixel < 192", "it shows [[["] },
  "distance.md" => {
    "a word that a program says" => ["distance ^ \" mm\"", "distance ^ \" cm\"", "1: it says [\"1000 cm\"]"],
    "a key of a project file" => ["trigger = ", "triggers = ", "triggers"]
  },
  "log.md" => {
    "what is not refused" => ["val said = Log.line", "fun said () = Log.line", "2: it is not refused"],
    "a program that nobody plays" => ["## What `smlm run` shows\n", "```sml\nfun main () = ()\n```\n", "it prints 4 programs, where 3 are played"]
  },
  "relay-and-detectors.md" => {
    "a detector read the wrong way round" => ["if Pin.read motion then", "if not (Pin.read motion) then", "1: it says [\"nobody\""],
    "a relay whose end is not said" => ["15\", end = \"low\" }\n```\n\n```sml", "15\" }\n```\n\n```sml", "2: its project file is not that of examples/visitor"],
    "a wet plate taken for a dry one" => ["reading < wet", "reading > wet", "3: of [0, "]
  },
  "screens.md" => { "a color of a program" => ["Color.rgb (255, 255, 0)", "Color.rgb (255, 0, 255)", "10: the counts are"] },
  "programs-with-libraries.md" => {
    "a word of a program" => ["Servo.set (servo, angle x)", "Servo.set (servo, x)", "3: the servo is told [0, 180"],
    "a sensor that sees nothing" => ["Robot.stop robot", "Robot.forward robot", "4: the motors are told"],
    "a process that is missing" => ["\n[[process]]\nentry = \"music\"\n", "", "5: it was not run: smlmc build: "]
  },
  "temperature.md" => { "a mean of half as many" => ["(sum (chip, 16) div 16)", "(sum (chip, 16) div 8)", "1: it says [\"6875\""] },
  "watching.md" => { "a device of another name" => ["led = \"NEOPIXEL\"", "light = \"NEOPIXEL\"", "only led (ColorLed.strip)"] },
  "writing-a-library.md" => {
    # The page quotes what the build says then.
    "an example of a library that is wrong" => ["37000 = 50", "37000 = 51", "fault Unreachable at soil/soil.sml:26:24"],
    "a number of a library" => ["val wet = 22000", "val wet = 21000", "1: "],
    "a word of a library that ships" => ["Ok (Started part)", "Ok (Started  part)", "mpu6050/mpu6050.sml is not that of libraries/"],
    "a comment of another" => ["the bytes that send puts", "bytes that send puts", "registers/registers.sml is not that"],
    "the project file of a library that ships" => ["```toml mpu6050/mpu6050.toml\n", "```toml mpu6050/mpu6050.toml\n# more\n",
                                                    "mpu6050/mpu6050.toml is not that"]
  }
}.freeze

# The pages that another test holds: those of the reference are the keys of its own seeds.
REFERENCE = File.read(File.join(__dir__, "reference.rb")).scan(/^  "([\w-]+\.md)" => \{$/).flatten
ELSEWHERE = [
  "games.md", # desk.rb
  "waiting.md", # compiler/test/app_differential.ml
  "for-programmers.md", # chapters.rb, with the chapters, whose programs are blocks with a name
  *REFERENCE
].freeze

# Of the pages, by their names, those with a program that no test holds.
def unheld(pages)
  pages.except(*PLAYS.keys, *ELSEWHERE).reject { |_, page| programs_of(page).empty? }.keys
end

# How many programs are tried at once.
JOBS = 6

# What each program comes to.  One that stands on the page as it is and behind a change is
# tried once.
def tried(programs)
  waiting = Queue.new(programs.uniq.each_with_index).close
  found = {}
  Array.new(JOBS) do
    Thread.new do
      while (printed, number = waiting.pop)
        found[printed] = try(printed, number)
      end
    end
  end.each(&:join)
  found
end

def try(printed, number)
  name = "#{printed.page.delete_suffix(".md").tr("-", "_")}_#{number}"
  examples = File.join(WORK, "printed")
  FileUtils.rm_rf(File.join(examples, name))
  lay_out(examples, name, [printed.project, printed.text])
  printed.files.each do |path, text|
    file = File.join(examples, name, path)
    FileUtils.mkdir_p(File.dirname(file))
    File.write(file, text)
  end
  desk = Desk.new(smlmc: SMLMC, runner: RUNNER, examples:, work: File.join(WORK, "built"))
  PLAYS.dig(printed.page, printed.place)&.call(desk, name, printed)
end

def printed_on(page, text)
  files = files_of(text)
  programs_of(text).each_with_index.map do |(project, program), place|
    Printed.new(page:, place:, project:, text: program, files:)
  end
end

# Of the files that a page shows whole, those that are of a library that ships and are not as there.
def not_as_shipped(files)
  files.filter_map do |path, text|
    shipped = File.join(Desk::LIBRARIES, path)
    is_as_shipped = File.exist?(shipped) && File.read(shipped) == text
    path if Dir.exist?(File.dirname(shipped)) && !is_as_shipped
  end
end

# What there is to say against a page, or nil.
def against(page, text, found)
  programs = printed_on(page, text)
  plays = PLAYS[page].size
  return "it prints #{programs.size} programs, where #{plays} are played" if programs.size != plays

  other = not_as_shipped(files_of(text))
  return "its #{other.join(" and ")} is not that of libraries/" if other.any?

  wrong = programs.filter_map do |printed|
    said = found[printed]
    "program #{printed.place + 1}: #{said}" if said
  end
  wrong.join("\n") if wrong.any?
end

pages = Dir.glob("*.md", base: PAGES).sort.to_h { |name| [name, File.read(File.join(PAGES, name))] }
changes = SEEDS.flat_map do |name, seeds|
  seeds.map do |what, (from, to, words)|
    pages.fetch(name).include?(from) or abort "parts.rb: #{name} has no #{from}"
    [name, pages[name].sub(from) { to }, what, words]
  end
end
as_printed = PLAYS.keys.map { |name| [name, pages.fetch(name)] }
found = tried([*as_printed, *changes].flat_map { |name, text| printed_on(name, text) })

failures = unheld(pages).map { |name| "#{name}: it prints a program that no test holds" }
new_page = { "new.md" => "```sh\nsmlm run\n```\n```sml\nfun main () = ()\n```\n" }
failures << "a page that no test holds is not found out" if unheld(new_page) != ["new.md"]
as_printed.each do |name, text|
  said = against(name, text, found)
  failures << "#{name}: #{said}" if said
end
changes.each do |name, text, what, words|
  said = against(name, text, found)
  failures << "#{name}: #{what}: #{said || "not found out"}" unless said&.include?(words)
end
failures.each { |failure| puts "parts.rb: #{failure}" }
exit 1 if failures.any?
puts "parts: the #{PLAYS.values.sum(&:size)} programs of the pages about parts do what they are for, " \
     "and each seeded change is found"
