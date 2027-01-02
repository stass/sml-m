# frozen_string_literal: true

# desk.rb SMLMC RUNNER EXAMPLES DESIGN WORK
#
# The programs of EXAMPLES that use Bluetooth, a part on a bus or on a line of pulses,
# or a library on devices that RUNNER fakes, on a desk. Those of Bluetooth but rgb_lamp
# are the project file and the program that DESIGN prints, to the byte. Each is built
# and run by RUNNER (runtime/test/app_runner.c), whose phone writes a value as long as
# its line lets it be, one of no bytes, one of one byte, and two behind one message
# (runner_bluetooth.h). The games, and each program that the page docs/language/games.md
# prints, are played by hands on the runner's buttons, its trackball or its sensor of
# motion, and the page's games are the examples to the byte. So are the program of
# docs/language/tones.md that plays a row of pitches beside its loop, and two of
# docs/language/screens.md: the clock, by its hand, and the one on 25 LEDs. The lines
# that RUNNER prints must say what the program is for, and none that a process faulted.
# A seeded fault is a program, a project file or a library with one change, which must
# be found out by the same words. What a person sees on the glass of a screen, in color
# too, on 25 LEDs or on a panel is held against a picture that is kept (pictures.rb).
#
# Prints a line for each failure and exits 1 if there was any.

require_relative "acts"
require_relative "on_a_desk"
require_relative "page_programs"
require_relative "pictures"

# The pixels of the runner's strip.
PIXELS = 4

abort "usage: desk.rb SMLMC RUNNER EXAMPLES DESIGN WORK" unless ARGV.size == 5
smlmc, runner, examples, design, work = ARGV
desk = Desk.new(smlmc:, runner:, examples:, work:)

# Every pair of blocks of the design's overview is an example, as it stands.
overview = File.read(design)[/^## Overview\n(.*?)^### The project file/m, 1].scan(/^```(?:toml|sml)\n(.*?)^```/m)
in_design = overview.flatten.each_slice(2).to_a
shipped = Dir.glob(File.join(examples, "*/*.sml")).map { |path| [File.read(path.sub(/sml\z/, "toml")), File.read(path)] }
if in_design.size != 6 || (in_design - shipped).any?
  desk.wrong("the examples", "of the #{in_design.size} programs that the design prints, #{(in_design - shipped).size} differ")
end

# The light follows each value of one byte and no other: 0 brightness, 1 led.
follows_one_byte = lambda do |acts|
  read = acts.lent(0)
  expected = read.select { |value| value.size == 1 }.map { |(level)| [[255 * 4000, level * 4000], [0]] }
  if read.first != [] then "the first value read is #{read.first}"
  elsif expected.empty? || read.count([]) < 2 then "the phone wrote #{read}"
  elsif acts.calls(1, 0) != expected then "of #{read} the light shows #{acts.calls(1, 0)}"
  end
end
three_bytes = { "bytes = 1" => "bytes = 3" }
desk.holds("lamp", &follows_one_byte)
desk.holds("lamp", project: three_bytes) do |acts|
  acts.lent(0).any? { |value| value.size == 3 } ? follows_one_byte.call(acts) : "no value of three bytes"
end
desk.caught("the first byte of any value", "lamp", project: three_bytes,
            program: { "<<n:u8>>" => "<<n:u8, _:bytes>>" }, &follows_one_byte)

# The light is on after an odd number of presses: 0 button, 1 led.
counts_presses = lambda do |acts|
  counts = acts.calls(0, 0).map { |_, (count)| count }
  lights = acts.calls(1, 0).map { |(on), _| on }
  presses = 0
  expected = counts.map { |count| (presses += count) % 2 }
  if counts != [0, 1, 1, 1, 2] then "the counts are #{counts}"
  elsif lights != expected then "the light is #{lights} for #{counts}"
  end
end
desk.holds("remote", &counts_presses)
desk.caught("one press for each message", "remote", program: { "presses mod 2 = 1" => "presses > 0" }, &counts_presses)

desk.holds("battery") do |acts|
  levels = acts.sent(0)
  "the levels are #{levels.first(105)}" unless levels.size > 101 && levels == (1..levels.size).map { |minute| [[100 - minute, 0].max] }
end

# Each reading goes out in hundredths of a degree, as two bytes, the low one first.
sends_readings = lambda do |sensor, to, acts|
  readings = acts.calls(sensor, 0).map { |_, (reading)| (reading / 10).clamp(-32_768, 32_767) }
  sent = acts.sent(to).map { |bytes| bytes.pack("C*").unpack1("s<") }
  "of #{readings.first(5)} it sent #{sent.first(5)}" unless sent.size > 5 && sent == readings.first(sent.size)
end
desk.holds("thermometer") { |acts| sends_readings.call(0, 1, acts) }
desk.caught("a fault after its first readings", "thermometer",
            program: { "    Tick =>\n      let" => "    Tick =>\n      if Temperature.read sensor > 5000 then General.unreachable () else let" }) { nil }
desk.holds("beacon") { |acts| sends_readings.call(1, 0, acts) }

# Each frame is the latest color on every pixel, and so is the last one, though the
# strip refused that color once: 0 color, 1 strip, whose operations are 1 set and 2
# show.
draws_the_latest = lambda do |acts|
  latest = shown = nil
  pixels = [nil] * PIXELS
  refused = 0
  wrong = acts.lent_and_called(0, 1).filter_map do |act, given, answer|
    case act
    when :lent
      latest = (given[0] << 16) | (given[1] << 8) | given[2] if given.size == 3
      nil
    when 1
      answer.zero? ? pixels[given[0]] = given[1] : refused += 1
      nil
    when 2
      shown = pixels.dup if answer.zero?
      "it shows #{pixels} where the latest color is #{latest}" unless pixels == [latest] * PIXELS
    end
  end
  if wrong.any? then wrong.first
  elsif refused.zero? then "no color was refused"
  elsif shown != [latest] * PIXELS then "it ends at #{shown} where the latest color is #{latest}"
  end
end
desk.holds("color_lamp", &draws_the_latest)
desk.caught("a refused pixel passed over", "color_lamp",
            library: { "strip" => { "(pause (); set (strip, pixel, color))" => "()" } }, &draws_the_latest)

# Each wave of the light follows its byte of each color of three bytes: 0 blue, 1
# color, 2 green, 3 red.
follows_three_bytes = lambda do |acts|
  read = acts.lent(1)
  colors = read.select { |value| value.size == 3 }
  shown = [3, 2, 0].map { |light| acts.calls(light, 0) }
  expected = [0, 1, 2].map { |byte| colors.map { |color| [[255 * 4000, color[byte] * 4000], [0]] } }
  if colors.empty? || read.count { |value| value.size != 3 } < 2 then "the phone wrote #{read}"
  elsif shown != expected then "of #{read} the light shows #{shown}"
  end
end
desk.holds("rgb_lamp", &follows_three_bytes)
desk.caught("red and green exchanged", "rgb_lamp", program: { "<<r:u8, g:u8," => "<<g:u8, r:u8," }, &follows_three_bytes)

# The rainbow of a step is 8 steps on what the next pixel had, and no two pixels are
# of one color: 0 strip.
moves_along = lambda do |acts|
  frames = acts.frames(0)
  if frames.size < 100 then "it shows #{frames.size} frames"
  elsif frames.any? { |frame| frame.uniq.size != PIXELS } then "two pixels are of one color"
  elsif frames.each_cons(9).any? { |frame, *, later| later[0...-1] != frame[1..] } then "it stands still"
  end
end
desk.holds("rainbow", &moves_along)
desk.caught("a rainbow of one color", "rainbow", library: { "strip" => { " + 8 * pixel" => "" } }, &moves_along)

# The colors of the strip for each pull of the runner's sensor (runner_sensor.c), and
# red, which says that it does not answer: 0 imu, 1 strip.
PULLS = [[0, 0], [500, 0], [1000, 0], [0, 250], [63, 63], [2000, 2000]].freeze
RED = 0xFF0000
tilts = PULLS.map { |pull| pull.map { |axis| [axis * 255 / 1000, 255].min } }.map { |x, y| (x << 8) | y }
shows_colors = lambda do |expected|
  lambda do |acts|
    frames = acts.frames(1).first(expected.size)
    "it shows #{frames}" unless frames == expected.map { |color| [color] * PIXELS }
  end
end
desk.holds("tilt", &shows_colors.call([*tilts, *tilts]))
desk.caught("the bytes of an axis exchanged", "tilt", library: { "mpu6050" => { "x:i16be" => "x:i16le" } }, &shows_colors.call(tilts))

# The sensor is unplugged after its second reading, behind the three exchanges of the
# start, and answers again at the third start behind it.
fated = lambda do |register, *bytes|
  sent = bytes.map { |byte| ", #{byte}:u8" }.join
  { "    find ()\n  end" => "    ignore (I2c.exchange (imu, 0, fn room => Buffer.buildInto (room, <<#{register}:u8#{sent}>>)));\n    find ()\n  end" }
end
unplugged = fated.call(0xF0, 0, 0, 0, 0, 0, 1, 1, 1, 0)
comes_back = shows_colors.call([*tilts.first(2), RED, RED, *tilts.drop(2)])
desk.holds("tilt", program: unplugged, &comes_back)
desk.caught("a failed reading passed over", "tilt", program: { **unplugged, "| Err _ => find ()" => "| Err _ => follow started" }, &comes_back)

# A part of another identity stays red.
another = fated.call(0x75, 0x34)
stays_red = shows_colors.call([RED] * 5)
desk.holds("tilt", program: another, &stays_red)
desk.caught("any part taken for the sensor", "tilt", program: another,
            library: { "mpu6050" => { "| _ => false" => "| _ => true" } }, &stays_red)

# The knob on a converter, which the runners' part on SPI plays to a program that sends
# it 0x18.  Each reply of a converter's shape sets the LED to its ten bits, and neither
# a reply whose second bit is 1 nor a failed exchange changes it.
knob_dims = lambda do |acts|
  shown = acts.calls(1, 0)
  expected = [0, 512, 1023, 700].cycle.first(shown.size).map { |level| [[1_023_000, level * 1000], [0]] }
  if acts.sent(0).uniq != [[0x18]] then "the converter is sent #{acts.sent(0).uniq}"
  elsif !acts.lent(0).include?([0xff, 0xff]) then "no reply has a second bit of 1"
  elsif shown.size < 8 || shown != expected then "of #{acts.lent(0).uniq} the LED shows #{shown.first(8)}"
  end
end
desk.holds("dial", &knob_dims)
desk.caught("the second bit not looked at", "dial", program: { "0:u1" => "_:u1" }, &knob_dims)

# The hand goes on at each second, by so many half steps that it is at the one that is nearest
# to 6 degrees for each: of 4075.77 in a turn.  0 is the pin of the motor's first coil, which is
# set at each half step and once behind the move.
SECONDS_SEEN = 20
goes_on_each_second = lambda do |acts|
  moves = acts.timed_calls(0, 0).chunk_while { |(from, _), (to, _)| to - from < 100 }.first(SECONDS_SEEN)
  times, steps = moves.map { |move| [move.first.first, move.size - 1] }.transpose
  paces = times.each_cons(2).map { |from, to| to - from }.uniq
  expected = (0..SECONDS_SEEN).map { |seconds| (seconds * 4075.77 / 60).round }.each_cons(2).map { |from, to| to - from }
  if steps != expected then "the hand goes on by #{steps} half steps"
  elsif paces != [1000] then "it goes on at a pace of #{paces}"
  end
end
desk.holds("second_hand", lines: 20_000, &goes_on_each_second)
desk.caught("what a move leaves over dropped", "second_hand", lines: 20_000,
            library: { "stepper" => { "over := sum mod inOneHalfStep" => "over := inOneHalfStep div 2" } }, &goes_on_each_second)

# The distances of the runners' part on a line of pulses (runner_pulse.c), which the
# program says about twice a second.
says_distances = lambda do |acts|
  said = acts.said
  none = "nothing in range"
  expected = ["1000 mm", "200 mm", none, "20 mm", "4000 mm", "19 mm", none, "4001 mm", none, none, none, none, none, "1000 mm"]
  paces = said.each_cons(2).map { |(from, _), (to, _)| to - from }
  if said.map(&:last).first(expected.size) != expected then "it says #{said.first(expected.size)}"
  elsif paces.any? { |pace| !pace.between?(560, 640) } then "it speaks at a pace of #{paces.uniq}"
  end
end
desk.holds("sonar", &says_distances)
desk.caught("an echo under way believed", "sonar", library: { "hcsr04" => { "wait = 0w0 orelse " => "" } }, &says_distances)

# What is said of a DHT11 that does not answer, and of one whose answer is broken.
SILENT = "no DHT11 answers: look at its three wires"
BROKEN = "the DHT11's answer is not right: look at its wires, and whether it is a DHT22"

# The readings of the runners' DHT11 (runner_pulse.c), and before a reading one line for all
# the tries that failed since the last.
says_climate = lambda do |acts|
  said = acts.said.map(&:last)
  expected = ["79 F", SILENT, "80 F", BROKEN, "14 F", "~4 F", BROKEN, "140 F", BROKEN, "79 F"]
  "it says #{said.first(expected.size)}" if said.first(expected.size) != expected
end
desk.holds("climate", &says_climate)
desk.caught("a sum that is not held to the bits", "climate", library: { "dht" => { "= sum\n" => "= sum orelse true\n" } }, &says_climate)

# The readings of the runners' DHT11 (runner_pulse.c) as pages of the screen: 0 climate, 1 oled.
# Each page has two readings, and between them a line for the tries that failed.
READINGS = [["79 \u00B0F", "33 %"], ["14 \u00B0F", "5 %"], ["140 \u00B0F", "33 %"]].freeze
# The line that is said of a screen that does not answer.
UNANSWERED = "no screen answers: look at its four wires, then at its address"

# What is wrong with the pages on the screen that DEVICE is, how often it was started, and
# which lines were said first.
pages_differ = lambda do |acts, device, pages, starts, told|
  lines = glasses(acts.sent(device)).map(&:lines)
  expected = pages.map { |page| [*page, "", "", ""].first(4) }
  begun = acts.sent(device).count { |bytes| bytes.first.zero? && bytes.include?(0xAE) }
  if lines.first(expected.size) != expected then "it shows #{lines.first(expected.size)}"
  elsif begun != starts then "the screen is started #{begun} times"
  elsif acts.said.map(&:last).first(told.size) != told then "it says #{acts.said.map(&:last).first(told.size)}"
  end
end
shows_readings = ->(starts, told, acts) { pages_differ.call(acts, 1, READINGS, starts, told) }.curry
desk.holds("screen", &shows_readings[1, [SILENT, BROKEN, BROKEN, BROKEN]])
desk.caught("the sensor's two numbers in one line", "screen", program: { '\\u00B0F\\n"' => '\\u00B0F "' }, &shows_readings[1, []])

# The screen that FIELD names is unplugged behind so many exchanges, and answers again
# behind two more.
loose = lambda do |field, exchanges|
  { /=\s+run \(/ => "= (ignore (I2c.exchange (#{field}, 0, fn room => Buffer.buildInto (room, " \
                 "<<0xF0:u8, #{128 + exchanges}:u8, 1:u8, 1:u8, 0:u8>>))); run) (" }
end
# So in the midst of the second page: a print onto a dark screen is 110 exchanges.
unplugged = loose.call("oled", 110 + 2)
desk.holds("screen", program: unplugged, &shows_readings[3, [SILENT, BROKEN, UNANSWERED, BROKEN]])
desk.caught("a failure that is not told", "screen", program: unplugged,
            library: { "screen" => { "( if isSaid then () else Log.line (explain error)" => "( ()" } }, &shows_readings[3, [SILENT, BROKEN, UNANSWERED, BROKEN]])
desk.caught("a print that gives up", "screen", program: unplugged,
            library: { "screen" => { "; until (true, true) )" => ")" } }, &shows_readings[3, [SILENT, BROKEN, UNANSWERED, BROKEN]])

# The fan runs at 26.0 degrees and at 26.9, and at no other reading, and the screen says each one that it
# is there for: 0 climate, 1 fan, 2 oled.
switches_the_fan = lambda do |pages, starts, told, acts|
  runs = acts.calls(1, 0).map { |(on), _| on }.first(6)
  said = acts.said.map(&:last)
  if runs != [1, 0, 0, 1, 0, 0] then "the fan is #{runs}"
  elsif said != told then "it says #{said.first(told.size + 1)}"
  else pages_differ.call(acts, 2, pages, starts, told)
  end
end.curry
missing = ["no reading"]
warm = [["26 \u00B0C"], missing, missing, ["26 \u00B0C"], missing, ["~10 \u00B0C"]]
desk.holds("fan", &switches_the_fan[warm, 1, []])
desk.caught("a line only as long as its words", "fan",
            program: { "Screen.left (Screen.width screen, Screen.text (Screen.medium, words))" => "Screen.text (Screen.medium, words)" },
            &switches_the_fan[warm, 1, []])

# The screen is unplugged at its second page, behind the 38 exchanges of its start and the
# 11 of the first, and at the next start.
alone = loose.call("oled", 38 + 11)
later = switches_the_fan[[warm.first, *warm.drop(3)], 3, [UNANSWERED] * 2]
desk.holds("fan", program: alone, &later)
desk.caught("a failure that is not told", "fan", program: { **alone, "Log.line (Screen.explain error)" => "()" }, &later)
desk.caught("a screen that is not started again", "fan", program: { **alone, "run (climate, fan, screen, false))" => "run (climate, fan, screen, isStarted))" }, &later)

# The chime of tune and melody: pitches in hertz and lengths in thousandths of a second.
CHIME = [[330, 400], [262, 400], [294, 400], [196, 800], [0, 200], [262, 400], [294, 400], [330, 400], [262, 800]].freeze

# What is wrong with the first waves of a speaker, which are the chime's notes, each
# for its length and little more, and silence.
chime = lambda do |waves|
  pitches = [*CHIME.map(&:first), 0]
  sounded = waves.first(pitches.size).map { |_, (period, high)| high.zero? ? 0 : [period, high] }
  expected = pitches.map { |pitch| pitch.zero? ? 0 : [1_000_000_000 / pitch, 500_000_000 / pitch] }
  late = CHIME.each_with_index.map { |(_, length), at| waves[at + 1][0] - waves[at][0] - length } if sounded == expected
  if late.nil? then "the waves are #{sounded}"
  elsif late.any? { |by| !by.between?(0, 10) } then "the notes are late by #{late}"
  end
end
plays_once = lambda do |acts|
  waves = acts.timed_calls(0, 0)
  chime.call(waves) || ("it goes on after the chime" if waves.size > CHIME.size + 1)
end
desk.holds("tune", &plays_once)
desk.caught("the last note left sounding", "tune",
            library: { "tone" => { "; set (speaker, 0))" => ")" } }, &plays_once)
desk.caught("notes that nothing holds", "tune",
            library: { "tone" => { "Int.max (0, length)" => "Int.min (0, length)" } }, &plays_once)

# A program that a page prints stands in a directory of PRINTED, as an example does.
printed = File.join(work, "printed")

# A row of pitches beside a loop, as the page of tones prints it: 0 button, 1 speaker.
# A press is told at its second look, here the looks 3, 15 and 20, counted from 0, and
# starts the row there: the first is played to its end, and the second gives way to the
# third in its midst.
tones = programs_of(File.read(File.expand_path("../../../docs/language/tones.md", __dir__)))
lay_out(printed, "chirp", tones.find { |_, sml| sml.include?("Tone.next") })
CHIRP = [523, 523, 659, 659, 784, 784, 784].map do |pitch|
  [1_000_000_000 / pitch, 500_000_000 / pitch]
end.freeze
SILENCE = [50_000, 0].freeze
plays_rows = lambda do |acts|
  waves = acts.timed_calls(1, 0).first(40)
  expected = [*[SILENCE] * 3, *CHIRP, *[SILENCE] * 5, *CHIRP.first(5), *CHIRP, *[SILENCE] * 13]
  turns = waves.map(&:first).each_cons(2).map { |from, to| to - from }.uniq
  if waves.map { |_, wave| wave } != expected then "the waves are #{waves.map { |_, wave| wave }}"
  elsif turns.any? { |turn| !turn.between?(30, 40) } then "the turns take #{turns}"
  end
end
pressed = { hands: { 0 => [2, 3, 9, 3, 2, 3, 9999] } }
row_desk = Desk.new(examples: printed, smlmc:, runner:, work: File.join(work, "rows"))
row_desk.holds("chirp", **pressed, &plays_rows)
row_desk.caught("a last pitch that no silence follows", "chirp",
            library: { "tone" => { "    | pitch :: rest" => "    | [pitch] => (set (speaker, pitch); [pitch])\n    | pitch :: rest" } },
            **pressed, &plays_rows)

# The runner's button bounces, up and down by turns, and is held from the sixth look
# on, so a second look in a row finds it down at the seventh.  The light goes on there
# and stays.
# 0 button, 1 lamp.
switches = lambda do |acts|
  looks = acts.calls(0, 0).map { |_, (level)| level }
  lit = acts.calls(1, 0).map { |(on), _| on == 1 }
  if looks.first(8) != [1, 0, 1, 0, 1, 0, 0, 0] then "the looks are #{looks.first(8)}"
  elsif lit.size < 20 || lit.index(true) != 6 || !lit.drop(6).all? then "the light is on at #{lit.first(20)}"
  end
end
an_edge = { "button" => { "step (Up, true) = Closing" => "step (Up, true) = Pressed",
                         "step (Pressed, false) = Opening" => "step (Pressed, false) = Up" } }
desk.holds("switch", &switches)
desk.caught("each contact a press", "switch", library: an_edge, &switches)
desk.caught("the level turned", "switch",
            library: { "button" => { "not (Pin.read button)" => "Pin.read button" } }, &switches)

# A detector of motion whose looks find, from the end of its first minute on: nobody twice,
# somebody, nobody, somebody for two looks, and then nobody any more.  A look that finds what the
# last one found comes when nothing has changed for half a minute.  The lamp is off before all
# else, goes on with the first somebody, stays on over the gap, which takes no time here, and goes
# off half a minute after the last, by the time in seconds.
# 0 motion, 1 relay.
COMES = { 0 => [0, 2, 1, 1, 2, 9999] }.freeze
lights_for_visitors = lambda do |acts|
  lit = acts.timed_calls(1, 0).map { |clock, (on), _| [clock / 1000, on] }
  changes = lit.chunk_while { |(_, one), (_, other)| one == other }.map(&:first)
  "the lamp is #{changes}" if changes != [[0, 0], [60, 1], [120, 0]]
end
visited = { hands: COMES, stop: 200_000 }
desk.holds("visitor", **visited, &lights_for_visitors)
{ "a lamp that goes off at once" => ["if moves then Pin.set (relay, true) else ()", "Pin.set (relay, moves)"],
  "a lamp that goes off beside somebody" => ["NONE => Pin.set (relay, moves)", "NONE => Pin.set (relay, false)"],
  "a lamp that nobody puts out at the start" => ["Pin.set (relay, false)\n  ;", "()\n  ;"],
  "a detector believed in its first minute" => ["Process.sleep (Time.fromSeconds 60)", "()"] }.each do |what, (from, to)|
  desk.caught(what, "visitor", program: { from => to }, **visited, &lights_for_visitors)
end

# The one press draws one picture: 0 button, 1 led.
lights_up = lambda do |acts|
  frames = acts.frames(1)
  "it shows #{frames.first(5)}" unless frames == [[0x00283C] * PIXELS]
end
desk.holds("button", &lights_up)
desk.caught("each contact a press", "button", library: an_edge, &lights_up)

# The first process looks at the button while the second plays.
plays_beside = lambda do |acts|
  looks = acts.timed_calls(0, 0).map(&:first)
  longest = looks.each_cons(2).map { |from, to| to - from }.max
  if longest.nil? || longest > 20 then "between two looks pass #{longest}"
  else switches.call(acts) || chime.call(acts.timed_calls(0, 0, process: 1))
  end
end
desk.holds("melody", &plays_beside)
desk.caught("the tune in the process of the button", "melody",
            project: { "\n[[process]]\nentry = \"music\"\n" => "" },
            program: { "lamp : Pin.output} =\n" => "lamp : Pin.output, speaker : Pwm.output} =\n  play speaker before\n" },
            &plays_beside)

# The pins of the heart's LEDs, in the process that lights them.
LEDS = { process: 1, columns: 0, rows: SIDE }.freeze

# Every round of the rows shows one of the pictures whole, and each of them is shown,
# but for the rounds before the first picture came; every row is lit for 3 thousandths
# of a second, and up to MOST where the processes have their turns when they are over.
shows = lambda do |*pictures, most:, before: 1|
  lambda do |acts|
    rows = acts.led_rows(**LEDS)
    rounds = rows.each_slice(SIDE).select { |round| round.size == SIDE }.map { |round| round.map(&:first) }
    rounds.shift(before)
    times = rows.map(&:last).uniq
    if rounds.size < 20 then "it shows #{rounds.size} rounds"
    elsif rounds.uniq.sort != pictures.sort then "it shows #{rounds.uniq.first(4)}"
    elsif times.any? { |time| !time.between?(3, most) } then "rows are lit for #{times.sort}"
    end
  end
end
HEART = Pictures.kept("heart").map(&:join).freeze
HOLE = HEART.map { |row| row.tr("01", "10") }.freeze

# The heart without the text before it.  One sees nothing of the other process, which
# computes.
still = { /ignore \(Grid\.scroll .*\n  ; / => "" }
steady = shows.call(HEART, most: 5)
desk.holds("heart", program: still, pace: 1, &steady)
desk.caught("the index of a row held", "heart", program: still, pace: 1,
            library: { "grid" => { "turn (shown, wanted, y + 1)" => "turn (shown, wanted, y)" } }, &steady)
desk.caught("a row twice as long", "heart", program: still, pace: 1,
            library: { "grid" => { "fromMilliseconds 3" => "fromMilliseconds 6" } }, &steady)
desk.caught("a picture upside down", "heart", program: still, pace: 1,
            library: { "grid" => { "side * side - 1 - i" => "i" } }, &steady)

# A lamp of 25 LEDs by the light of the room, which the hand on the first row is: dark from 40
# on.  While light is measured each column is high and no row is, and nothing else changes.  A
# row is dark for the four others' time, and once in a measurement for 17 thousandths of a second
# more, and 2 for the steps of the clock here, of a thousandth each: a sleep begins at one and is
# never shorter than it says.
ALL_LIT, NONE_LIT = %w[1 0].map { |led| [led * SIDE] * SIDE }.freeze
ROOM = [200, 39, 40, 0].freeze
lights_in_the_dark = lambda do |acts|
  seen = acts.led_pictures(**LEDS).map(&:first)
  measured = acts.lights(**LEDS)
  dark = acts.dark_times(**LEDS)
  longer = dark.count { |time| time > 12 }
  if measured.map(&:last).first(ROOM.size) != ROOM then "the levels are #{measured.map(&:last)}"
  elsif seen.first(ROOM.size) != [NONE_LIT, ALL_LIT, NONE_LIT, ALL_LIT] then "it shows #{seen}"
  elsif measured.any? { |columns, rows, _| columns.size < SIDE || rows.any? } then "light is measured over #{measured.uniq}"
  elsif dark.max > 31 then "a row is dark for #{dark.max}"
  elsif longer > SIDE * measured.size then "#{longer} times a row is dark for longer, in #{measured.size} measurements"
  end
end
by_the_room = { hands: { SIDE => ROOM }, lines: 60_000, stop: 4_500 }
desk.holds("night_light", **by_the_room, &lights_in_the_dark)
{ "columns left low" => { "Vector.app (fn col => Pin.set (col, true)) cols" => "()" },
  "light measured for longer than it takes" => { "fromMilliseconds 17" => "fromMilliseconds 20" },
  "a measurement in each round" => { "(next, []) => turn" => "(next, []) => (ignore (measure ()); turn", "wanted, 0)" => "wanted, 0))" } }.each do |what, change|
  desk.caught(what, "night_light", library: { "grid" => change }, **by_the_room, &lights_in_the_dark)
end
desk.caught("a lamp that lights by day", "night_light", program: { "light < 40" => "light > 40" }, **by_the_room,
            &lights_in_the_dark)

# A number that the program sent itself before is not taken for the light.
with_a_number = { "case Grid.light" => "case (ignore (Process.send (Process.self self, 7)); Grid.light", "self) of" => "self)) of" }
desk.holds("night_light", program: with_a_number, **by_the_room, &lights_in_the_dark)
desk.caught("any number taken for the light", "night_light", program: with_a_number,
            library: { "grid" => { "SOME _ => answer ()" => "SOME {message, origin = _} => SOME message" } }, **by_the_room,
            &lights_in_the_dark)

# Two processes that ask in one round have one measurement between them.
two_ask = { project: { /\z/ => "\n[[process]]\nentry = \"other\"\n" },
            program: { /\z/ => "\nfun other ((), self : int Process.mailbox) = run self\n" } }
measures_once = lambda do |acts|
  measured, answers = acts.lights(**LEDS).size, acts.answers(process: 1)
  "#{answers} answers have #{measured} measurements" unless measured > 3 && answers == 2 * measured
end
desk.holds("night_light", **two_ask, **by_the_room, &measures_once)
desk.caught("a measurement for each who asks", "night_light", **two_ask, **by_the_room,
            library: { "grid" => { "ignore (Reply.send (replyTo, found))" => "ignore (Reply.send (replyTo, measure ()))" } },
            &measures_once)

# A process that only lights its rows cannot tell, and the lamp stays as it was.
by_scan = { project: { "Grid.scanWithLight" => "Grid.scan" }, program: { "NONE => ()" => 'NONE => Log.line "no light"' } }
desk.holds("night_light", **by_scan, lines: 20_000, stop: 2_500) do |acts|
  said = acts.said.map(&:last)
  "it says #{said}" unless said.size >= 2 && said.uniq == ["no light"]
end

# So it is said where the process of the LEDs has ended, at once, and where it does not answer,
# after a quarter of a second.
{ "turn (dark, (dark, []), 0)" => 1000..1010, "(answer asked; turn" => 1250..1270 }.each do |call, pace|
  silent = { "grid" => { call => call.start_with?("(") ? "(turn" : "()" } }
  desk.holds("night_light", program: by_scan[:program], library: silent, lines: 20_000, stop: 4_500) do |acts|
    times, said = acts.said.transpose
    "it says #{acts.said}" unless said.to_a.uniq == ["no light"] && times.each_cons(2).all? { |from, to| pace.cover?(to - from) }
  end
end

# A press of A is a heart to the other board, whose own, as the answer of the runners' is,
# stays for a second: 0 button, 1 radio.
sends_hearts = lambda do |acts|
  pictures = acts.led_pictures(**LEDS).map(&:first)
  seen = pictures.chunk_while { |one, next_one| one == next_one }.map(&:first)
  if acts.sent(1) != [[1, *"heart".bytes]] then "it sends #{acts.sent(1)}"
  elsif seen.last(2) != [HEART, HEART.map { |row| row.tr("1", "0") }] then "it shows #{seen}"
  end
end
by_a_press = { hands: { 0 => [2, 3, 9999] }, pace: 1, lines: 12_000 }
desk.holds("hearts", **by_a_press, &sends_hearts)
desk.caught("a heart that stays", "hearts", program: { "; show dark" => "" }, **by_a_press, &sends_hearts)

# What is said while A is held comes back from the other board and is played, and B plays it
# again; each with its picture: 0 a, 1 b, 2 microphone, 3 speaker.
passes_voices = lambda do |acts|
  seen = acts.led_pictures(**LEDS).map(&:first).chunk_while { _1 == _2 }.map(&:first)
  heard, played = acts.lent(2), acts.sent(3)
  once = played.first(played.size / 2)
  if seen != VOICE_PICTURES then "it shows #{seen}"
  elsif once.empty? || played != once * 2 || !heard.each_cons(once.size).include?(once)
    "it plays #{played.size} blocks, which are not twice some of the #{heard.size} that it recorded"
  end
end
dark = ["00000"] * SIDE
ear = %w[01110 10001 00110 00000 00100]
waves = %w[11100 00010 11001 00101 10101]
mouth = %w[00000 10001 11111 01110 00000]
VOICE_PICTURES = [dark, ear, waves, dark, mouth, dark, mouth, dark].freeze
a_word = { hands: { 0 => [2, 10, 9999], 1 => [200, 1, 9999] }, pace: 1, lines: 40_000 }
desk.holds("voice_messages", **a_word, &passes_voices)
desk.caught("a message that is not kept for B", "voice_messages",
            program: { "run (given, message)" => "run (given, last)" }, **a_word, &passes_voices)

# The same on a T-Deck, whose word is on the glass before its microphone is asked for anything,
# and still there as it is told to rest: 0 ball, 1 bus, 2 command, 3 keyboard, 4 light,
# 5 microphone, 6 speaker, 7 voice.  The runner's part at 0x68 is a keyboard on which nobody
# types.
SHOWN = ["Hold the ball", "Listening", "Sending", "Hold the ball", "Playing", "Hold the ball"].freeze
passes_on_a_tdeck = lambda do |acts|
  heard, played = acts.lent(5), acts.sent(6)
  glasses = [[], [0, 0]].map { |call| acts.before_call(5, *call).color_glasses(bus: 1, line: 2).last }
  shown = acts.said.map(&:last)
  if shown != SHOWN then "it shows #{shown}"
  elsif played.empty? || !heard.each_cons(played.size).include?(played)
    "it plays #{played.size} blocks, which are not some of the #{heard.size} that it recorded"
  else glasses.filter_map { |glass| Pictures.against("listening", glass ? glass.dots(80, 104, 160, 32) : []) }.first
  end
end
tells = { "in Screen.frame (screen" => "in Log.line word; Screen.frame (screen" }
on_a_tdeck = { project: { "0x55" => "0x68" }, hands: { 0 => [2, 10, 9999] }, lines: 60_000 }
desk.holds("voice_messages_tdeck", program: tells, **on_a_tdeck, &passes_on_a_tdeck)
{ "a microphone that is on before the screen says so" =>
    { 'val () = show (screen, "Listening")' => "val () = ()",
      'show (screen, "Sending");' => 'show (screen, "Listening"); show (screen, "Sending");' },
  "a microphone that is on behind the word" =>
    { "fn () => Button.down ball)" => 'fn () => Button.down ball orelse (show (screen, "Sending"); false))',
      "    show (screen, \"Sending\");\n" => "" } }.each do |what, change|
  desk.caught(what, "voice_messages_tdeck", program: { **tells, **change }, **on_a_tdeck, &passes_on_a_tdeck)
end

# The heart as it is kept.
leaves_a_heart = ->(acts) { Pictures.against("heart", acts.led_pictures(**LEDS).last&.first || []) }
desk.holds("heart", program: still, pace: 1, &leaves_a_heart)
desk.caught("one LED dark", "heart", program: { **still, '"01110"' => '"01100"' }, pace: 1, &leaves_a_heart)

# Of two pictures the later one stays.
hole = { "fun prime" => "val hole = Grid.picture #{HOLE.inspect}\n\nfun prime" }
two = { "case Grid.show" => "case (ignore (Grid.show (Services.screen, hole)); Grid.show",
        "heart) of" => "heart)) of", **still, **hole }
stays = shows.call(HEART, most: 5, before: 3)
desk.holds("heart", program: two, pace: 1, &stays)
desk.caught("a picture laid over the one before", "heart", program: two, pace: 1,
            library: { "grid" => { "latest (inbox, (leds, #2 wanted), until)" =>
                                   "latest (inbox, (U32.orb (#1 wanted, leds), #2 wanted), until)" } }, &stays)

# Pictures by turns, as fast as the ring takes them: some 200 lines for a row.
long = { pace: 1, lines: 30_000 }
stream = { "Ok () => count (2, 0)\n    | Err _ => ()" => "_ => (ignore (Grid.show (Services.screen, hole)); main ())", **still, **hole }
by_turns = shows.call(HEART, HOLE, most: 5)
desk.holds("heart", program: stream, **long, &by_turns)
{ "a row that a picture ends" => { "latest (inbox, (leds, #2 wanted), until)" => "(leds, #2 wanted)" },
  "a picture in the midst of a round" => { "turn (shown, wanted, y + 1)" => "turn (#1 wanted, wanted, y + 1)" },
  "pictures taken for as long as there are any" => { "if Time.reached until then wanted" => "if false then wanted" } }.each do |what, change|
  desk.caught(what, "heart", program: stream, **long, library: { "grid" => change }, &by_turns)
end

# The marble, by the pulls of the runner's sensor (runner_motion.c), of which a start drops
# the first: to the right, to the left, down, nowhere, right and down at once, nowhere, and
# so on, but for the edges.
MARBLE = [[2, 2], [3, 2], [2, 2], [2, 3], [3, 4], [4, 4], [3, 4], [4, 4]].map do |x, y|
  Array.new(SIDE) { |row| Array.new(SIDE) { |column| [column, row] == [x, y] ? "1" : "0" }.join }
end
rolls = lambda do |acts|
  shown = acts.led_pictures(**LEDS).map(&:first).drop(1).first(MARBLE.size)
  "it rolls over #{shown}" unless shown == MARBLE
end
tilted = { pace: 1, lines: 40_000 }
desk.holds("marble", **tilted, &rolls)
{ "two axes exchanged" => ["x = right, y = top", "y = right, x = top"],
  "a marble that rolls uphill" => ["(y, ~top)", "(y, top)"] }.each do |what, (from, to)|
  desk.caught(what, "marble", program: { from => to }, **tilted, &rolls)
end
desk.caught("the scale of another range", "marble",
            library: { "lsm303agr" => { "countsInOneG = 16384" => "countsInOneG = 65536" } }, **tilted, &rolls)

# A board whose sensor is another part has nobody at this address: the marble stays where
# it is, and the program says why, once.
nobody = { "  ; roll (sensor, find sensor, (2, 2)) )" =>
  "  ; ignore (I2c.exchange (sensor, 0, fn room => Buffer.buildInto (room, <<0xF0:u8, 1:u8>>)))\n  ; roll (sensor, find sensor, (2, 2)) )" }
desk.holds("marble", program: nobody, **tilted) do |acts|
  said = acts.said.map(&:last)
  if said.size != 1 || !said.first.start_with?("no LSM303AGR answers") then "it says #{said.first(4)}"
  else shows.call(MARBLE.first, most: 5).call(acts)
  end
end

# What the two sensors of a micro:bit's compass read, in thousandths of g and in counts of the
# field: of a board whose top edge points HEADING degrees to the right of the north, then is LIFTED
# by so many, and whose right edge is then LOWERED.  The field is that of San Francisco, and the
# board has one of its own.  The part lies on its back, its x to the left edge and its y to the
# bottom edge.
OWN_FIELD = [310, -420, 205].freeze
def read_by_the_compass(heading, lifted, lowered)
  turned = lambda do |degrees, one, other|
    angle = degrees * Math::PI / 180
    one.zip(other).map { |a, b| (a * Math.cos(angle)) + (b * Math.sin(angle)) }
  end
  back = ->(way) { way.map(&:-@) }
  north, east, up = [[0, 1, 0], [1, 0, 0], [0, 0, 1]]
  top, right = [turned.call(heading, north, east), turned.call(heading, east, back.call(north))]
  top, out = [turned.call(lifted, top, up), turned.call(lifted, up, back.call(top))]
  right, out = [turned.call(lowered, right, back.call(out)), turned.call(lowered, out, right)]
  read = ->(acts, own) { [right, top, out].zip(own).map { |way, more| more - way.zip(acts).sum { |a, b| a * b }.round } }
  read.call([0, 0, 1000], [0, 0, 0]) + read.call([0, 150, -283], OWN_FIELD)
end

# A hand that turns the board over and over while the ring is there, and then lays it down with
# its top edge near the north, the north-east, the east and so on.  The needle stays with the
# north, so over the LEDs it goes the other way round, to the left first.
COMPASS_HANDS = ((0..30).map { |i| [1, *read_by_the_compass(40 * i, 65 * i, 25 * i)] } +
                 (0..7).map { |i| [4, *read_by_the_compass((45 * i) + 10, 0, 0)] }).freeze
RING = %w[01110 10001 10001 10001 01110].freeze
NEEDLES = [%w[00100 00100 00100 00000 00000], %w[10000 01000 00100 00000 00000], %w[00000 00000 11100 00000 00000],
           %w[00000 00000 00100 01000 10000], %w[00000 00000 00100 00100 00100], %w[00000 00000 00100 00010 00001],
           %w[00000 00000 00111 00000 00000], %w[00001 00010 00100 00000 00000]].freeze
behind_the_words = ->(acts) { acts.led_pictures(**LEDS).map(&:first).drop_while { |picture| picture != RING } }
points_north = lambda do |acts|
  shown = behind_the_words.call(acts)
  if shown.empty? then "there is no ring"
  elsif (shown - NEEDLES - [RING]).any? then "behind the ring there is #{(shown - NEEDLES).uniq}"
  elsif shown.last(NEEDLES.size) != NEEDLES then "the needle goes over #{shown.last(NEEDLES.size)}"
  end
end
turned_hands = { pace: 1, tilts: COMPASS_HANDS, lines: 150_000, stop: 14_000 }
desk.holds("needle", **turned_hands, &points_north)
{ "a needle that turns with the board" => ["360 - heading + 22", "heading + 22"],
  "a needle that waits for the whole of an eighth" => ["heading + 22", "heading"],
  "a ring that is no ring" => ["NONE => ring", "NONE => needle 0"] }.each do |what, (from, to)|
  desk.caught(what, "needle", program: { from => to }, **turned_hands, &points_north)
end

# A board that nobody turns.
desk.holds("needle", **turned_hands, tilts: [[1, *read_by_the_compass(20, 0, 0)]]) do |acts|
  shown = behind_the_words.call(acts).uniq
  "it shows #{shown}" if shown != [RING]
end

# What moves a text of so many rows of columns through, from the first dark picture to
# the last: each column enters at the right and leaves at the left.
def moved(*strip)
  padded = strip.map { |row| "00000#{row}00000" }
  (0..padded.first.size - SIDE).map { |x| padded.map { |row| row[x, SIDE] } }
end

# The pictures that the rounds show, one after another, are these and no other, each
# while MOVING for the time of a step.
moves = lambda do |pictures, moving: (1..pictures.size - 2)|
  lambda do |acts|
    shown = acts.led_pictures(**LEDS)
    at = shown.map(&:first).zip(pictures).find_index { |one, wanted| one != wanted }
    if at then "picture #{at} is #{shown[at].first} and not #{pictures[at]}"
    elsif shown.size < pictures.size then "it stops after #{shown.size} pictures"
    elsif (step = shown[moving].map(&:last).find { |time| !time.between?(130, 170) }) then "a step takes #{step}"
    end
  end
end

# The heart as it stands: HELLO! moves through, and then the heart is there beside the
# process that computes.
HELLO = %w[10010111101000010000011001
           10010100001000010000100101
           11110111001000010000100101
           10010100001000010000100100
           10010111101111011110011001].freeze
hello = moves.call([*moved(*HELLO), HEART])
desk.holds("heart", pace: 1, lines: 20_000, &hello)
desk.caught("a text at twice the pace", "heart", pace: 1, lines: 20_000,
            library: { "grid" => { "fromMilliseconds 150" => "fromMilliseconds 75" } }, &hello)
desk.caught("a text of which a column stays", "heart", pace: 1, lines: 20_000,
            library: { "grid" => { "dark, side - 1)" => "dark, side - 2)" } }, &hello)

# Other texts, in a program that ends, and the pictures that they are.
says = ->(text, **more) { { "\"HELLO!\"" => text, "count (2, 0)" => "()", **more } }
desk.holds("heart", program: says.call('"hello!"'), lines: 20_000, &hello)
desk.caught("small letters left out", "heart", program: says.call('"hello!"'), lines: 20_000,
            library: { "grid" => { "Char.toUpper character" => "character" } }, &hello)

# A space is a gap, and so are characters before, between and behind those of the font.
gaps = moves.call([*moved(*(%w[111 010 010 010 111].map { |row| ([row] * 5).join("000") })), HEART])
desk.holds("heart", program: says.call('"I I@I[I\\tI"'), lines: 20_000, &gaps)
desk.caught("letters that touch across a space", "heart", program: says.call('"I I@I[I\\tI"'), lines: 20_000,
            library: { "grid" => { "then 2 else 1" => "then 0 else 1" } }, &gaps)

# An empty text makes the screen dark, whatever it showed.
DARK = ["00000"] * SIDE
before = { "( ignore (Grid.scroll" => "( ignore (Grid.show (Services.screen, hole)); Process.sleep (Time.fromMilliseconds 150)\n  ; ignore (Grid.scroll", **hole }
desk.holds("heart", program: says.call('""', **before), &moves.call([DARK, HOLE, DARK, HEART], moving: (1..1)))

# A text goes on where the ring is full at its beginning.
full = { "( ignore (Grid.scroll" => "( fill ()\n  ; ignore (Grid.scroll",
         "fun prime" => "fun fill () = case Grid.show (Services.screen, heart) of Ok () => fill () | Err _ => ()\n\nfun prime" }
desk.holds("heart", program: says.call('"HELLO!"', **full), lines: 20_000, &hello)
desk.caught("a text given up at a full ring", "heart", program: says.call('"HELLO!"', **full), lines: 20_000,
            library: { "grid" => { "Err Process.Full => (Process.sleep (Time.fromMilliseconds 1); put (screen, picture))" =>
                                   "Err Process.Full => Err Process.Full" } }, &hello)

# Each character of the font has a picture of its own.
FONT = [*"A".."Z", *"0".."9", *".,!?-+:/'".chars].freeze
one_each = lambda do |acts|
  shown = acts.led_pictures(**LEDS).map(&:first)
  entered = shown.take_while { |picture| picture != HEART }.map { |picture| picture.map { |row| row[-1] }.join }
  glyphs = entered.chunk { |column| column == "00000" ? nil : true }.map(&:last)
  "#{glyphs.size} characters, #{glyphs.uniq.size} of them different" unless [glyphs.size, glyphs.uniq.size] == [FONT.size] * 2
end
desk.holds("heart", program: says.call(FONT.join.dump), lines: 200_000, &one_each)

# The dot that bounces on a bar, as the page of screens prints it: six frames at each height.
bounces = lambda do |acts|
  shown = acts.led_pictures(**LEDS).drop(1).first(13)
  heights = shown.map { |rows, _| rows.first(4).index("00100") }
  if heights != [0, 1, 2, 3, 2, 1, 0, 1, 2, 3, 2, 1, 0] || shown.any? { |rows, _| rows[4] != "01110" } then "it shows #{shown.map(&:first)}"
  elsif shown[1..-2].any? { |_, time| !time.between?(180, 240) } then "each height stays for #{shown.map(&:last)}"
  end
end
on_leds = File.read(File.expand_path("../../../docs/language/screens.md", __dir__))[/^## LEDs as a screen\n(.*?)^## /m, 1]
lay_out(printed, "bounce", [on_leds[/^```toml\n(.*?)^```$/m, 1], on_leds[/^```sml\n(.*?)^```$/m, 1]])
led_desk = Desk.new(examples: printed, smlmc:, runner:, work: File.join(work, "leds"))
led_desk.holds("bounce", lines: 30_000, &bounces)
led_desk.caught("a height that lasts too long", "bounce", program: { "div 6" => "div 9" }, lines: 40_000, &bounces)

# The fortieth picture of the flames, which reach the top by then, in sixteen steps of heat, so that
# a file has a character for each color, and beside a process that makes no mistake: 0 panel.
burns = lambda do |acts|
  picture = acts.panel_pictures(0, width: 64, height: 32)[39] or return "it shows no fortieth picture"
  Pictures.against("flames", picture)
end
calm = { "(256, color)" => "(256, fn heat => color (heat div 16 * 16))", "share (left - 1)" => "share left" }
burning = { lines: 90_000 }
desk.holds("flames", program: calm, **burning, &burns)
desk.caught("one pixel of another color", "flames",
            program: { **calm, "Array.sub (colors, heat))" => "Array.sub (colors, if i = 1000 then 255 else heat))" }, **burning, &burns)
desk.caught("a picture drawn while one is on its way", "flames",
            program: { **calm, "ColorLed.show panel;" => "ColorLed.show panel; ColorLed.show panel;" }, **burning, &burns)

# What a GPS module sends, in the pieces that it arrives in, each piece behind what
# the one before it left: a line that is whole in one piece and in three; one of another
# sort; and what says nothing, a line with one byte changed, a line that lost its middle,
# one with nothing behind its first comma, line ends alone, and a room that is full
# with no end and loses what follows.  The module knows its place, then does not, then does.
nmea = ->(text) { format("$%s*%02X\r\n", text, text.bytes.reduce(:^)) }
KNOWN = nmea.call("GPRMC,081836,A,3751.65,S,14507.36,E,000.0,360.0,130998,011.3,E")
UNKNOWN = nmea.call("GNRMC,081837.00,V,,,,,,,130998,,,N")
SENTENCE = nmea.call("GPGGA,081836,3751.65,S,14507.36,E,1,05,1.5,280.2,M,-34.0,M,,")
pieces = [SENTENCE, UNKNOWN.sub("V", "A"), KNOWN, UNKNOWN[0, 5], UNKNOWN[5, 12], UNKNOWN[17..],
          KNOWN[0, 14] + KNOWN[30..], nmea.call("GPRMC,"), nmea.call("GPRMC"), "\r\n\n*\n$\n", "x" * 90, SENTENCE, KNOWN]
hears = {
  "fun main (" => <<~SML + "fun main (",
    fun hear (_, _, []) = ()
      | hear (led, held, text :: rest) =
          let val all = Bytes.concatHeap [held, text]
              val input = Bytes.slice (all, 0, Int.min (90, Bytes.length all))
              val used = useLine (led, 90, input)
              val left = Bytes.copyHeap (Bytes.slice (input, used, Bytes.length input - used))
          in hear (led, left, if used = 0 then rest else Bytes.empty :: rest) end

  SML
  "  ; run (self, gps, led, Stream.room gps) )" =>
    "  ; hear (led, Bytes.empty, [#{pieces.map { |piece| "Bytes.fromList [#{piece.bytes.map { |b| "0w#{b}" }.join(", ")}]" }.join(", ")}])\n" \
    "  ; run (self, gps, led, Stream.room gps) )"
}
lights = lambda do |acts|
  lit = acts.levels(0).map(&:last)
  "the LED goes #{lit}" unless lit == [true, false, true]
end
desk.holds("gps", program: hears, &lights)
desk.caught("a damaged line believed", "gps", program: { **hears, "if not (whole line) then NONE" => "if false then NONE" }, &lights)
desk.caught("a line kept that no room holds", "gps", program: { **hears, "= room then room else 0" => "= room then 0 else 0" }, &lights)

# What is on the glass of a game each time that it waits, where it sent anything since the
# last time: at a frame that changed something, and at a print.  The first frame of a screen,
# and one behind a print, does not wait, so the one after it is the first that is seen.
def seen(acts, device)
  glass = Glass.new
  acts.sent_before_waits(device).map do |sent|
    sent.each { glass.take(_1) }
    glass.dup
  end
end

# The score in the left top corner, or nil while the ball flies over it.
def score_on(glass)
  [0, 5].map { |x| DIGITS.fetch(glass.dots(x, 0, 5, 8).map { _1.to_i(2) << 3 }, "?") }.join[/\A\d+(?= *\z)/]
end

# Where the ball is, if nothing lies over its four rows and all of it is seen.
BALL = %w[0110 1111 1111 0110].freeze
def ball_on(glass)
  rows = glass.dots(0, 0, 128, 64)
  (0..60).each do |y|
    (0..124).each { |x| return [x, y] if BALL.each_with_index.all? { |dots, down| rows[y + down][x, 4] == dots } }
  end
  nil
end

# The first and the last lit dot of the bat's middle row, which are the bat's but where the ball
# is beside it.
def bat_on(glass) = glass.dots(0, 61, 128, 1).first.then { |row| [row.index("1"), row.rindex("1")] }

# What a game prints below these words when it is over, and the glasses before that and behind it.
def one_game(glasses, words = "Game over")
  over = glasses.index { |glass| glass.line(0) == words } or return [nil, glasses, []]
  [glasses[over].line(1), glasses.first(over), glasses.drop(over + 1)]
end

# What is wrong with the picture of this game that is kept, which is its glass at this frame, and which
# the page of the games shows (games.rb).
def pictured(name, game, frame) = Pictures.against(name, game[frame]&.dots || [])

# What a run took: the steps, and the bytes and the exchanges of the screen.
def taken(acts, screen)
  sent = acts.sent(screen)
  [acts.steps, sent.sum(&:size), sent.size]
end

# So many frames took no more steps, bytes and exchanges for each, all of it counted, than one
# frame of a game like theirs is stated to.
def dear(frames, taken, steps:, bytes:, exchanges:)
  [steps, bytes, exchanges].zip(taken) do |most, all|
    return "#{frames} frames take #{all}, where #{most} are the most for each" if all.zero? || all > most * frames
  end
  nil
end

# The same of a game's play from its start to the print behind it, by the looks at its first button.
def dear_play(acts, **most) = dear(acts.calls(0, 0).size, taken(acts, 1), **most)

# A stick that rests off its middle on both contacts, is pushed to the right a little and then all
# the way, and then up; pressed in there, and let go.  0 across, 1 down, 2 oled, 3 press.
STICK = { 0 => [*[36_000] * 3, *[46_868] * 5, *[65_535] * 20, 36_000], 1 => [*[29_000] * 28, *[0] * 9, 29_000],
          3 => [40, 1, 9999] }.freeze
PUSHED = [*[[0, 0]] * 3, *[[25, 0]] * 5, *[[100, 0]] * 20, *[[0, -100]] * 9, *[[0, 0]] * 5].freeze

# Where a square of 4 by 4 dots is, if nothing else is lit.
def square_on(glass)
  lit = glass.dots.each_with_index.flat_map { |row, y| row.each_char.with_index.filter_map { |dot, x| [x, y] if dot == "1" } }
  lit.first if lit.any? && lit == [*0..3].product([*0..3]).map { |down, across| [lit[0][0] + across, lit[0][1] + down] }
end

goes_with_the_stick = lambda do |acts|
  way = [62 * 25, 30 * 25]
  expected = PUSHED.each_with_index.map do |pushes, picture|
    way = [62 * 25, 30 * 25] if picture == 40
    way = way.zip(pushes, [124, 60]).map { |place, push, most| (place + push).clamp(0, most * 25) }
    way.map { |place| place / 25 }
  end
  expected = expected.chunk_while(&:==).map(&:first)
  places = seen(acts, 2).map { |glass| square_on(glass) }.chunk_while(&:==).map(&:first).first(expected.size)
  "the dot goes over #{places}, and not #{expected}" if places != expected
end
desk.holds("joystick", hands: STICK, &goes_with_the_stick)
{ "a push that counts twice" => ["left + x", "left + x + x"], "a press not looked at" => ["if Button.down press", "if false"],
  "an edge not stopped at" => ["Int.min (124 * 25, left + x)", "left + x"] }.each do |what, (from, to)|
  desk.caught(what, "joystick", program: { from => to }, hands: STICK, &goes_with_the_stick)
end

# The games are run by the runner that counts.  Of catch and snake: 0 left, 1 oled, 2 right; of
# gaps: 0 button, 1 oled, 2 speaker.
counting = { smlmc:, runner: File.join(File.dirname(runner), "app_runner_counts"), work: }
games = Desk.new(examples:, **counting)

# Hands that keep the ball in the air: the bat goes to the left edge and then to where the ball
# comes down, four times.  The fifth time it comes from the side, onto the ball, and goes on to
# the right edge.  So the hits are five, though the ball then touches the bat in four frames.
CATCHES = { 0 => [0, 20, 550, 30, 9999], 2 => [25, 5, 70, 10, 90, 8, 92, 8, 206, 40, 9999] }.freeze
SCORES = %w[0 1 2 3 4 5].freeze
catches = lambda do |acts|
  said, game, behind = one_game(seen(acts, 1))
  scores = game.filter_map { score_on(_1) }.uniq
  starts, ends = game.map { bat_on(_1) }.transpose
  if said != "score 5" then "the game ends with #{said.inspect}"
  elsif scores != SCORES then "it shows the scores #{scores}"
  elsif [starts.min, ends.min, starts.max, ends.max] != [0, 23, 104, 127] then "the bat goes from #{starts.min}..#{ends.min} to #{starts.max}..#{ends.max}"
  elsif (falls = game.last(2).map { _1.dots(0, 63, 128, 1).first.count("1") }) != [2, 0] then "at the end the lowest row has #{falls} dots of the ball"
  elsif behind.empty? || score_on(behind.first) != "0" then "no game follows"
  else pictured("catch", game, 500) || dear_play(acts, steps: 4_174, bytes: 54.9, exchanges: 5)
  end
end
played = { hands: CATCHES, lines: 60_000, stop: 26_500 }
games.holds("catch", **played, &catches)
{ "a ball that touches the bat on its way up hit again" => { "dy > 0 andalso " => "" },
  "a bat that leaves the screen" => { "Int.max (batX - 3, 0)" => "batX - 3" },
  "a ball that flies through the bat" => { "else if isHit then ~1 else dy" => "else dy" },
  "a ball that is lost before it is gone" => { "if y < 64" => "if y < 62" },
  "a score that is not shown" => { "Int.toString score)), bat" => "\"0\")), bat" },
  "a list that is turned round at each frame" => { "(screen, [(0" => "(screen, (if y mod 2 = 0 then List.rev else fn things => things) [(0" } }.each do |what, change|
  games.caught(what, "catch", program: change, **played, &catches)
end

# The screen in squares of 8 by 8 dots: # for one of the snake, o for the apple.
SQUARES = { ["11111110"] * 7 + ["00000000"] => "#", ["00000000"] * 8 => ".",
            %w[00010000 00111000 01111100 11111110 01111100 00111000 00010000 00000000] => "o" }.freeze
def squares_on(glass)
  [*0...8].map { |y| [*0...16].map { |x| SQUARES.fetch(glass.dots(8 * x, 8 * y, 8, 8), "?") }.join }
end

# Hands that turn the snake to its left before the second and the third apple, and twice more, so
# that it bites itself.  The last press goes on into the next game, where it turns nothing, and
# there the right button is held for 40 frames, which is one turn, down to the apple.  Before it is
# let go the left one is pressed, which is a turn of its own.
TURNS = { 0 => [50, 2, 14, 2, 13, 2, 1, 2, 1, 2, 51, 5, 9999], 2 => [110, 40, 9999] }.freeze
BITTEN = %w[................
            .........####...
            .........##.....
            ................
            ................
            ................
            ................
            ................].freeze
bites = lambda do |acts|
  said, game, behind = one_game(seen(acts, 1))
  maps = game.map { squares_on(_1) }
  lengths = maps.map { |map| map.join.count("#") }.uniq
  apples = maps.map { |map| map.join.index("o") }.uniq
  rows = behind.map { |glass| squares_on(glass).map { _1.count("#") } }
  across = rows.take_while { |row| row.count(&:positive?) == 1 }
  down = rows.count { |row| row.count(&:positive?) == 4 }
  if said != "3 apples" then "the game ends with #{said.inspect}"
  elsif lengths != [3, 4, 5, 6] then "the snake is #{lengths} squares long"
  elsif apples.size != 4 || apples.include?(nil) then "the apples lie at #{apples}"
  elsif maps.last.map { _1.tr("o", ".") } != BITTEN then "at the end it is #{maps.last}"
  elsif across.size < 4 then "the next snake turns at its step #{across.size}"
  elsif down.zero? || rows.last.max != 4 then "the next snake goes down #{down} times and then lies in the rows #{rows.last}"
  else pictured("snake", game, 12) || dear_play(acts, steps: 4_342, bytes: 36, exchanges: 6)
  end
end
played_too = { hands: TURNS, lines: 40_000, stop: 9_000 }
games.holds("snake", **played_too, &bites)
{ "a snake that does not grow" => { "if isEaten then snake else" => "if false then snake else" },
  "a press that turns at each frame" => { "isRight andalso not wasRight" => "isRight" },
  "a press lost while the other button is held" => { "isLeft andalso not wasLeft" => "isLeft andalso not (wasLeft orelse wasRight)" },
  "a press of the last game that turns the next snake" => { "(true, true)" => "(false, false)" },
  "an apple that is not eaten" => { "then newApple grown else apple" => "then apple else apple" },
  "a list that is turned round at each frame" => { "apple :: snake" => "if frames mod 2 = 0 then List.rev (apple :: snake) else apple :: snake" } }.each do |what, change|
  games.caught(what, "snake", program: change, **played_too, &bites)
end

# A snake on all squares but one, which are the rows by turns to the right and to the left, takes the
# last apple, and the game is over.
nearly = { "[(32, 32, squarePicture), (24, 32, squarePicture), (16, 32, squarePicture)]" =>
             "List.tabulate (127, fn i => let val row = (126 - i) div 16 val x = (126 - i) mod 16 in (8 * (if row mod 2 = 0 then x else 15 - x), 8 * row, squarePicture) end)",
           "(8, 0), newApple" => "(~8, 0), newApple" }
fills = lambda do |acts|
  said, = one_game(seen(acts, 1))
  "the game ends with #{said.inspect}" if said != "125 apples"
end
filled = { hands: { 0 => [9999], 2 => [9999] }, stop: 3_000 }
games.holds("snake", program: nearly, **filled, &fills)
games.caught("an apple sought where no square is free", "snake", program: { **nearly, " orelse List.length grown = 128" => "" }, **filled, &fills)

# The snake on 25 LEDs at each place where the apple goes dark once, the maps beside one another: # for
# one of the snake, o for the apple, which is the LED that is lit in the first of two pictures and dark
# in the second.
def crawls_on(pictures)
  maps = pictures.each_cons(2).filter_map do |(lit, _), (dark, _)|
    cells = lit.zip(dark).map { |one, other| one.tr("1", "o").chars.zip(other.chars).map { |a, b| b == "1" ? "#" : a }.join }
    cells.map { _1.tr("0", ".") } if cells.join.count("o") == 1 && lit.join.count("1") == dark.join.count("1") + 1
  end
  maps.chunk_while { |one, other| one == other }.map(&:first).transpose.map { _1.join(" ") }
end

# Hands that turn the snake up, to its right to the second apple, down to the third, and round until it
# bites itself.  The last press goes on into the next game, where it turns nothing, and there the
# other button is pressed beside it.  That snake leaves the LEDs at the top, eats at the bottom, and
# goes round in a square, onto the LED that its tail leaves: 0 left, 1 right.
TURNS_ON_LEDS = { 0 => [29, 2, 97, 2, 25, 2, 9999], 1 => [47, 3, 24, 2, 25, 2, 2, 2, 2, 30, 34, 2, 6, 2, 6, 2, 9999] }.freeze
CRAWLED = ["..... ..... o.... o.... o...# #...# ##..# ###.# ###.# ###.. ###.. .##.. ..#..",
           "..... ..... ..... ....# ....# ....# ....# ....# ..#.. ..#.. ..#.. ..#.. ..#..",
           "###.o .###o .#### ..### ...## ...## ....# ..... ..... ..#.. ..#.. ..#.. .##..",
           "..... ..... ..... ..... ..... ..o.. ..o.. ..o.. ..o.. ..o.. ..#.. .##.. .##..",
           "..... ..... ..... ..... ..... ..... ..... ..... ..... ..... .o... .o... .o..."].freeze
CRAWLED_NEXT = ["..... ..... ..... ...#. ...#. ...#. ...#. ..... ..... ..#..",
                "..... ..... ...#. ...#. ...#. ..... ..... ..... ..... .....",
                "###.. .###. ..##. ...#. ..... ..... ....o ....o ....o ....o",
                "..... ..... ..... ..... ..... ..... ..... .#... .##.. .##..",
                ".o... .o... .o... .o... .o.#. .o##. .###. .###. .##.. ..#.."].freeze
THREE = %w[1111 0001 0110 0001 1110].freeze
crawls = lambda do |acts|
  shown = acts.led_pictures(**LEDS)
  number = moved(*THREE).drop(1)
  over = (0..shown.size - number.size).find { |at| shown[at, number.size].map(&:first) == number } or return "no 3 goes by behind a game"
  game = shown[1...over]
  crawled, next_crawled = [game, shown.drop(over + number.size)].map { crawls_on(_1) }
  times = game[5, 5].map(&:last) # from the first step to the second
  if crawled != CRAWLED then "the snake goes\n#{crawled.join("\n")}"
  elsif !times.sum.between?(420, 450) || times[1..3].any? { !_1.between?(90, 135) } then "between two steps the pictures stay for #{times}"
  elsif (still = game.last.last) < 900 then "the snake stands still for #{still} at the end"
  elsif next_crawled != CRAWLED_NEXT then "the next snake goes\n#{next_crawled.join("\n")}"
  else Pictures.against("snake_leds", game[43].first)
  end
end
played_on_leds = { hands: TURNS_ON_LEDS, lines: 60_000 }
games.holds("snake_leds", **played_on_leds, stop: 9_700, &crawls)
{ "a snake that does not grow" => { "if isEaten then snake else" => "if false then snake else" },
  "an apple that does not blink" => { "frames mod 6 < 3" => "true" },
  "an apple that flickers" => { "frames mod 6 < 3" => "frames mod 2 < 1" },
  "a snake that is too fast" => { "frames < 12" => "frames < 11" },
  "a snake that leaves the LEDs at the top" => { "(y + dy) mod 5" => "y + dy" },
  "a snake that bites the LED which its tail leaves" => { "isOn (rest, head)" => "isOn (snake, head)" },
  "a press that turns at each frame" => { "isRight andalso not wasRight" => "isRight" },
  "a press lost while the other button is held" => { "isLeft andalso not wasLeft" => "isLeft andalso not (wasLeft orelse wasRight)" },
  "a press of the last game that turns the next snake" => { "(true, true)" => "(false, false)" },
  "the two buttons exchanged" => { "(dy, ~dx) else if turnsRight then (~dy, dx)" => "(~dy, dx) else if turnsRight then (dy, ~dx)" },
  "a number that is the snake's length" => { "List.length snake - 3" => "List.length snake" },
  "a number that comes at once" => { "Process.sleep (Time.fromSeconds 1);" => "" } }.each do |what, change|
  games.caught(what, "snake_leds", program: change, **played_on_leds, stop: 9_700, &crawls)
end

# The steps of a frame behind the first ones, those of the process that lights the LEDs among them.
crawl_cost = lambda do |program|
  early, late = [500, 3_300].map { |stop| games.play("snake_leds", program:, **played_on_leds, stop:) }
  frames, steps = [late, early].map { |acts| [acts.calls(0, 0).size, acts.steps] }.reduce { |one, other| one.zip(other).map { _1 - _2 } }
  "#{frames} frames take #{steps} steps" if steps.zero? || steps > 2_544 * frames
end
crawl_cost.call(nil)&.then { games.wrong("snake_leds", _1) }
reversed = { "else snake\n  in" => "else snake\n    val things = if frames mod 2 = 0 then List.rev things else things\n  in" }
games.wrong("snake_leds, a list that is turned round at each second frame", "not found out") unless crawl_cost.call(reversed)

# The same on all LEDs but one, which is the last apple.
nearly_on_leds = { "[(2, 2, light), (1, 2, light), (0, 2, light)]" =>
                     "List.tabulate (24, fn i => let val row = (23 - i) div 5 val x = (23 - i) mod 5 in (if row mod 2 = 0 then x else 4 - x, row, light) end)" }
fills_leds = lambda do |acts|
  pictures = acts.led_pictures(**LEDS).map(&:first)
  "no 22 goes by" unless pictures.each_cons(8).include?(moved(*%w[111001110 000100001 011000110 100001000 111101111])[1, 8])
end
filled_leds = { hands: { 0 => [9999], 1 => [9999] }, lines: 60_000, stop: 4_000 }
games.holds("snake_leds", program: nearly_on_leds, **filled_leds, &fills_leds)
games.caught("an apple sought where no LED is dark", "snake_leds", program: { **nearly_on_leds, " orelse List.length grown = 25" => "" }, **filled_leds, &fills_leds)
games.caught("an apple that lies on the snake", "snake_leds", program: { **nearly_on_leds, "if isOn (snake, apple) then newApple snake else apple" => "apple" }, **filled_leds, &fills_leds)

# The screen in squares of 4 by 4 dots: # where each dot is lit, + where some are.
def shades_on(glass)
  [*0...16].map do |y|
    [*0...32].map { |x| { 0 => ".", 16 => "#" }.fetch(glass.dots(4 * x, 4 * y, 4, 4).join.count("1"), "+") }.join
  end
end

# The row of the flier's top, or nil where it is not seen whole or is at a wall.
FLIER = %w[110000000 011100000 011111100 001111111 011110000 110000000].freeze
def flier_on(glass) = (0..58).find { |y| glass.dots(24, y, 9, 6) == FLIER }

# Hands that lift the flier through five gaps and against the sixth wall.  The button is held for
# 24 frames there, which is one lift, and is let go in the next game, where it lifts nothing.  In
# that one the flier is lifted to the top and stays there until the first wall, and in the third it
# is lifted once and falls to the ground, which it is in with two of its six rows.
LIFTS = { 0 => [20, 2, 18, 2, 19, 2, 17, 2, 19, 2, 16, 2, 8, 2, 17, 2, 22, 2, 18, 2, 8, 24, *[3, 2] * 8, 16, 2, 9999] }.freeze
AT_THE_WALL = %w[+.......##...............+#+....
                 +.......##...............+#+....
                 ........++...............+#+....
                 .........................+#+....
                 .........................+#+....
                 .........................+#+....
                 .........................+#+....
                 ................................
                 ......+.++......................
                 ......++##......................
                 ......+.##......................
                 ........##......................
                 ........##......................
                 ........##...............+++....
                 ........##...............+#+....
                 ........##...............+#+....].freeze
POINT = 988
OVER = [660, 440, 220, 0].freeze
flies = lambda do |acts|
  said, game, behind = one_game(seen(acts, 1))
  said_next, lifted, behind = one_game(behind)
  said_last, fallen, = one_game(behind)
  scores = game.filter_map { score_on(_1) }.uniq
  tops = lifted[0...-1].map { flier_on(_1) }
  falls = fallen.filter_map { flier_on(_1) }
  pitches = acts.calls(2, 0).map { |(period, high), _| high.zero? ? 0 : 1_000_000_000 / period }
  sounds = pitches.chunk_while { |one, next_one| one.zero? && next_one.zero? }.map(&:first)
  expected = [0, POINT] * 5 + [0] + OVER * 3
  if [said, said_next, said_last] != ["score 5", "score 0", "score 0"] then "the games end with #{[said, said_next, said_last]}"
  elsif scores != %w[0 1 2 3 4 5] then "it shows the scores #{scores}"
  elsif shades_on(game.last) != AT_THE_WALL then "at the end it is #{shades_on(game.last)}"
  elsif tops.first(3) != [20, 18, 17] then "the next flier begins at #{tops.first(3)}"
  elsif tops.last(20) != [0] * 20 then "at the top the flier is at #{tops.last(20)}"
  elsif falls.last != 55 || fallen.last.dots(24, 60, 9, 4) != FLIER.first(4) then "the flier falls to #{falls.last} and then not to 60"
  elsif sounds.first(expected.size) != expected then "it sounds #{sounds}"
  else pictured("gaps", game, 180) || dear_play(acts, steps: 9_340, bytes: 169.3, exchanges: 13.4)
  end
end
flown = { hands: LIFTS, lines: 40_000, stop: 21_000 }
games.holds("gaps", **flown, &flies)
{ "gaps that are all in one place" => { "4 + Random.below 31" => "19" },
  "a flier that goes through walls" => { "\n      orelse List.exists (fn box => Screen.overlap (flier, box)) wallBoxes" => "" },
  "a flier that falls through the ground" => { "height div 4 > 58\n      orelse " => "" },
  "a flier that leaves the screen at the top" => { "Int.max (height + speed, 0)" => "height + speed" },
  "a press that lifts at each frame" => { "isDown andalso not wasDown" => "isDown" },
  "a press of the last game that lifts the next flier" => { "walls, 0, true)" => "walls, 0, false)" },
  "a ground that lies too low" => { "div 4 > 58" => "div 4 > 60" },
  "a wall passed without a beep" => { "if isPoint then 988 else 0" => "0" },
  "a beep that does not end" => { "Tone.set (speaker, if isPoint then 988 else 0)" => "if isPoint then Tone.set (speaker, 988) else ()" },
  "a list that is turned round at each frame" => { "scoreText :: flier :: wallBoxes" => "if speed mod 2 = 0 then List.rev (scoreText :: flier :: wallBoxes) else scoreText :: flier :: wallBoxes" } }.each do |what, change|
  games.caught(what, "gaps", program: change, **flown, &flies)
end

# Hands that break the three rocks of the first wave to the last piece with 21 shots, and one of the
# next wave with another.  Then they turn
# the ship to its left and push it for 20 frames, and it drifts over two edges into a rock of the next
# wave.  The button that shoots is held from there into the next game, where it shoots nothing, and once
# more for 24 frames, which is one shot; then the ship turns once round.  Of rocks: 0 left, 1 oled,
# 2 push, 3 right, 4 shoot, 5 speaker.
VOYAGE = { 0 => [1, 5, 12, 1, 32, 8, 38, 1, 32, 1, 32, 1, 10, 2, 38, 2, 50, 3, 13, 1, 16, 13, 9999],
           2 => [312, 20, 9999],
           3 => [36, 2, 31, 2, 10, 2, 30, 4, 27, 9, 31, 4, 9, 1, 25, 3, 17, 5, 182, 32, 9999],
           4 => [6, 1, 14, 1, 16, 1, 20, 1, 12, 1, 11, 1, 13, 1, 18, 1, 13, 1, 21, 1, 12, 1, 9, 1, 13, 1,
                 8, 1, 8, 1, 8, 1, 10, 1, 6, 1, 12, 1, 7, 1, 17, 1, 9, 1, 127, 13, 5, 24, 9999] }.freeze
# How often each pitch sounds, a silence of some frames as one: 24 shots, and 22 hits and the end of the game, of which
# three are cut short by the next shot.
HEARD = { 0 => 39, 1320 => 24, 880 => 24, 220 => 23, 165 => 23, 110 => 20 }.freeze
drifts = lambda do |acts|
  said, game, behind = one_game(seen(acts, 1))
  scores = game.filter_map { score_on(_1) }.uniq
  headings = behind.map { |glass| glass.dots(60, 28, 9, 9) }
  above = behind.values_at(0, -1).compact.map { |glass| glass.dots(60, 0, 9, 64) } # the ship and what it shot
  pitches = acts.calls(5, 0).map { |(period, high), _| high.zero? ? 0 : 1_000_000_000 / period }
  heard = pitches.chunk_while { |one, next_one| one.zero? && next_one.zero? }.map(&:first).tally
  if said != "score 22" then "the game ends with #{said.inspect}"
  elsif scores != %w[0] + [*"2".."22"] then "it shows the scores #{scores}" # a rock lies over the 1
  elsif headings.uniq.size != 20 || # sixteen, and four with the shot over the ship
         above.uniq.size != 1 then "the next ship has #{headings.uniq.size} headings, and at the end there is #{above.last}"
  elsif heard != HEARD then "it sounds #{heard}"
  elsif game.last.dots(107, 56, 2, 2) != %w[11 11] then "the last shot is not in front of the ship, which moves"
  else pictured("rocks", game, 325) || dear_play(acts, steps: 13_190, bytes: 120, exchanges: 10.8)
  end
end
sailed = { hands: VOYAGE, lines: 40_000, stop: 19_300 }
games.holds("rocks", **sailed, &drifts)
{ "a rock that does not break" => { "List.concat (List.map pieces hitRocks) @ wholeRocks" => "wholeRocks" },
  "a shot that goes on behind a rock that it hits" => { "not (touches (shotThing shot, hitThings))" => "true" },
  "a shot without the ship's own speed" => { "(x, y, dx + moreX, dy + moreY), 20" => "(x, y, moreX, moreY), 20" },
  "a shot that flies for ever" => { "frames > 0" => "true" },
  "a press that shoots at each frame" => { "isDown andalso not wasDown" => "isDown" },
  "a press of the last game that shoots in the next" => { "sound, true)" => "sound, false)" },
  "a ship that stops when no one pushes" => { "dx + moreX - Int.quot (dx, 32)" => "8 * moreX" },
  "a ship that loses no speed" => { " - Int.quot (dx, 32)" => "" },
  "a ship that leaves the screen for good" => { "(y + dy) mod (64 * 256)" => "y + dy" },
  "a ship that is not seen to turn" => { "Vector.sub (shipShapes, heading mod 16)" => "Vector.sub (shipShapes, 0)" },
  "a ship that is not seen in its last heading" => { "heading mod 16))" => "Int.min (heading mod 16, 14)))" },
  "a ship that is hit at its empty corners" => { "thing (ship, hullShape)" => "shipThing" },
  "waves that are all as fast" => { "wave + 3" => "4" },
  "a hit without its sound" => { "if isHit then [220, 165, 110] else " => "" },
  "a sound that does not end" => { "Tone.next (speaker, sound)" => "if List.null sound then [] else Tone.next (speaker, sound)" } }.each do |what, change|
  games.caught(what, "rocks", program: change, **sailed, &drifts)
end

# The most that the first wave leaves adrift but one: ten small rocks and one of the middle size, in
# frames behind the first second, where nothing hits and each ninth frame has a shot.  A list that is
# turned round costs a quarter more there.
adrift = { "([], [], [])" => "([], eleven (), [])", "(wave, score) = (0, 0)" => "(wave, score) = (1, 0)",
           "Screen.overlap (thing, other)" => "Screen.overlap (thing, other) andalso false",
           "(* One game after another." => <<~SML + "(* One game after another." }
             fun eleven () =
               let val middle = List.concat (List.map pieces (List.tabulate (3, fn _ => newRock (64 * 256, 1))))
               in List.hd middle :: List.concat (List.map pieces (List.tl middle)) end
           SML
crowd = lambda do |change|
  hands = VOYAGE.transform_values { [9999] }.merge(4 => [5, *[2, 7] * 60, 9999])
  early, late = [1_000, 5_000].map do |stop|
    acts = games.play("rocks", program: { **adrift, **change }, hands:, lines: 80_000, stop:)
    abort "desk.rb: rocks, eleven adrift: #{acts.fault}" if acts.fault
    [acts.calls(0, 0).size, *taken(acts, 1)]
  end
  frames, *behind = late.zip(early).map { _1 - _2 }
  dear(frames, behind, steps: 29_380, bytes: 187, exchanges: 22)
end
crowd.call({})&.then { games.wrong("rocks, eleven adrift", _1) }
games.wrong("rocks, eleven adrift in a list that is turned round", "not found out") unless crowd.call({ "@ wholeRocks" => "@ List.rev wholeRocks" })

# The place of each brick of the wall, and those that are seen, by the dots of two corners.
BRICKS = [24, 34, 44, 54].product([*0...10]).map { |y, column| [32 * column + 1, y] }.freeze
def bricks_on(glass) = BRICKS.select { |x, y| glass.dots(x, y, 1, 1) + glass.dots(x + 29, y + 7, 1, 1) == %w[1 1] }

# The sounds of the wall: how many thousandths of a second each lasts, and how many samples the first
# half wave of each of its notes has.  The pop of a brick is named by how far down the brick is.
NOISES = { [20, 19] => "bat", [10, 37] => "side", [40, 10] => 24, [40, 12] => 34, [40, 14] => 44, [40, 16] => 54,
           [240, 21, 25, 31] => "lost", [240, 16, 13, 11] => "broken" }.freeze
def noises(acts)
  acts.sounds(5).map do |blocks|
    samples = blocks.flat_map(&:last)
    notes = samples.each_slice(80 * 16).map { |note| note.take_while { _1 == 0xAF }.size }
    NOISES.fetch([samples.size / 16, *notes], "a sound of #{samples.size} samples, its notes #{notes}")
  end
end

# A trackball that is rolled by so many steps, a look apart, so many looks after one another.
def rolls(*looks) = looks.flat_map { |wait, steps| [wait, *[1] * (steps - 1)] }

# Hands on the trackball for a game of three balls.  The bat hits the first one twice, and between
# them goes to the right edge and to the left one; the second ball falls beside it; and the third it
# hits once.  Twice a ball comes down onto a brick from above.  Of the wall: 0 bus, 1 command,
# 2 left, 3 light, 4 right, 5 speaker.
ROLLS = { 2 => [*rolls([1, 12], [110, 3], [4, 12], [120, 6], [87, 12]), 164, 9999],
          4 => [*rolls([37, 23], [66, 3], [45, 8], [249, 5]), 94, 9999] }.freeze
breaks = lambda do |acts|
  said, game, behind = one_game(acts.color_glasses(bus: 0, line: 1))
  scores = game.map { _1.line(0) }
  walls = game.map { bricks_on(_1) }
  left = walls.map(&:size)
  gone = walls.each_cons(2).filter_map { |before, after| (before - after).first&.last }
  heard = noises(acts).slice_after("lost").first(3).flatten
  looks = acts.timed_calls(2, 0).map(&:first).first(game.size)
  bats = game.map { |glass| glass.dots(0, 233, 320, 1).first }
  starts, ends = [bats.map { _1.index("1") }, bats.map { _1.rindex("1") }]
  if said != "score 10" then "the game ends with #{said.inspect}"
  elsif scores != left.map { (40 - _1).to_s } then "it shows the scores #{scores.uniq} for #{left.uniq} bricks"
  elsif looks.each_cons(2).any? { |one, next_one| next_one - one > 36 } then "a frame is longer than the runner's 36 ms"
  elsif game.size != 523 then "the game has #{game.size} frames"
  elsif [starts.min, ends.min, starts.max, ends.max] != [0, 47, 272, 319] then "the bat goes from #{starts.min}..#{ends.min} to #{starts.max}..#{ends.max}"
  elsif acts.timed_calls(3, 0) != [[acts.timed_calls(2, 0).first.first, [1], []]] then "the light is #{acts.timed_calls(3, 0)}, not on as the first ball starts"
  elsif heard.grep(Integer) != gone then "bricks go at #{gone}, and it sounds #{heard}"
  elsif heard.grep(String).tally != { "side" => 4, "bat" => 3, "lost" => 3 } then "beside the bricks it sounds #{heard.grep(String).tally}"
  elsif behind.empty? || [behind.first.line(0), bricks_on(behind.first).size] != ["0", 40] then "no game follows"
  else Pictures.against("wall", game[-20].rows) # the last ball falls
  end
end
rolled = { hands: ROLLS, lines: 60_000, stop: 21_500 }
games.holds("wall", **rolled, &breaks)
{ "a brick that stays" => { "val (hitBricks, wall)" => "val (hitBricks, _)" },
  "a ball that flies through bricks" => { "else ~dyBefore" => "else dyBefore" },
  "a ball that flies through the bat" => { "if isHit then ~ballSpeed" => "if false then ~ballSpeed" },
  "a bat that does not aim" => { "if isHit then Int.quot (x + 4 - batX - batWidth div 2, 6)" => "if isHit then dxBefore" },
  "a bat that leaves the screen" => { "Int.max (batX - batStep, 0)" => "batX - batStep" },
  "a step of which every second is lost" => { "leftNow <> leftBefore" => "leftBefore andalso not leftNow" },
  "a level of the last ball that moves the next bat" => { "(Pin.read left, Pin.read right)" => "(not (Pin.read left), Pin.read right)" },
  "a light that comes on over nothing" => { "Screen.frame (screen, wholeWall);" => "", "Pin.set (light, true);" => "Pin.set (light, true); Screen.frame (screen, wholeWall);" },
  "a whole wall for each ball" => { "right, wall, count - 1)" => "right, wholeWall, count - 1)" },
  "one color that is wrong" => { "Color.rgb (255, 170, 0)" => "Color.rgb (255, 170, 8)" },
  "a pop that is lower for a higher brick" => { "1040 - 10 * y" => "260 + 10 * y" },
  "a bat without its click" => { "else if isHit then SOME Bat\n      else" => "else" },
  "a game that waits for its sounds" => { "Sound.start (speaker, noise event)" => "Sound.play (speaker, noise event)" } }.each do |what, change|
  games.caught(what, "wall", program: change, **rolled, &breaks)
end

# What a frame takes is what lies between two times of one play, since the first frame and a print are
# the whole glass, which is over three hundred times as much.
cost = lambda do |program|
  early, late = [1_000, 17_000].map { |stop| games.play("wall", program:, **rolled, stop:) }
  frames = [late, early].map { _1.color_glasses(bus: 0, line: 1).size }.reduce(:-)
  dear(frames, taken(late, 0).zip(taken(early, 0)).map { _1 - _2 }, steps: 10_160, bytes: 395, exchanges: 7.7)
end
cost.call(nil)&.then { games.wrong("wall", _1) }
turned = { "bat :: ball :: wall)" => "bat :: ball :: (if y mod 8 = 0 then List.rev wall else wall))" }
games.wrong("wall, a wall that is turned round at each second frame", "not found out") unless cost.call(turned)

# A wall of one brick is beside the first ball's way up.  The ball turns at the top of the screen,
# breaks the brick on its way down, and the game is over before that ball is lost.  The frame of that
# tune, which has the most half waves, is the one that a sound makes the dearest.
one_brick = { /^val wholeWall = .*?\]\n/m => "val wholeWall = [(270, 54, Screen.box (30, 8, white))]\n" }
wins = lambda do |acts|
  said, game, = one_game(acts.color_glasses(bus: 0, line: 1), "You broke the wall!")
  if [said, game.size, game.last&.line(0)] != ["", 63, "1"] then "the game says #{said.inspect} behind #{game.size} frames, at the score #{game.last&.line(0)}"
  elsif noises(acts) != %w[side broken] then "it sounds #{noises(acts)}"
  end
end
won = { hands: { 2 => [9999], 4 => [9999] }, lines: 20_000, stop: 3_500 }
games.holds("wall", program: one_brick, **won, &wins)
{ "a game that goes on with no brick" => { "    | SOME Broken => wall\n" => "" },
  "a ball that leaves the screen at the top" => { "else if y <= 0 then ballSpeed" => "" },
  "a broken wall without its tune" => { "else if List.null wall then SOME Broken\n" => "\n" } }.each do |what, change|
  games.caught(what, "wall", program: { **one_brick, **change }, **won, &wins)
end
breaking = games.play("wall", program: one_brick, **won).sounds(5).last.first.first
before, behind = [breaking - 18, breaking + 18].map { |stop| games.play("wall", program: one_brick, **won, stop:).steps }
games.wrong("wall, the frame in which it is broken", "it takes #{behind - before} steps") unless (behind - before).between?(1, 26_580)

# Hands that hold the board level for two readings of the sensor behind the one of its start, tilt it
# until the marble is at each of six lights, and then hold it at the top edge until the seventh has
# waited in vain.  Behind the first light the marble is held against the right edge for twelve frames.
TILTS = [[3, 0, 0], [18, 500, 0], [2, 0, -500], [8, -500, 0], [5, 0, 500], [5, 500, 0], [9, -500, 0],
         [9, 0, -500], [13, 0, 500]].freeze
WAITING = [[4, 2], [4, 3], [2, 1], [4, 1], [1, 4], [1, 0], [1, 2]].freeze
ROLLED = [[2, 2], [3, 2], [4, 2], [4, 3], [3, 3], [2, 3], [2, 2], [2, 1], [3, 1], [4, 1], [3, 1], [2, 1],
          [1, 1], [1, 2], [1, 3], [1, 4], [1, 3], [1, 2], [1, 1], [1, 0]].freeze
SIX_LIGHTS = moved("0110", "1000", "1110", "1001", "0110").drop(1).freeze

# The lit LEDs of a picture, each by its column and its row.
def lit_on(picture) = [*0...SIDE].product([*0...SIDE]).select { |x, y| picture[y][x] == "1" }

# The place of the marble in each picture, up to the first that has more than the marble and the
# light that waits.
def marbles_on(pictures)
  waiting = WAITING.dup
  pictures.each_with_object([]) do |picture, places|
    marble, *others = lit_on(picture) - waiting.first(1)
    return places unless others.empty?

    places << (marble || waiting.shift) # with none beside the light it is there, and the next one waits
  end
end

# A game of six lights, whose seventh waits for 49 frames.
rolls_to_lights = lambda do |acts|
  shown = acts.led_pictures(**LEDS).drop(1)
  marbles = marbles_on(shown.map(&:first))
  game, behind = [shown.first(marbles.size), shown.drop(marbles.size)]
  at_the_end = game.zip(marbles).reverse.take_while { |_, marble| marble == ROLLED.last }.map(&:first)
  last_wait = at_the_end.sum { |_, time| time }
  if marbles.chunk_while { _1 == _2 }.map(&:first) != ROLLED then "the marble rolls over #{marbles}"
  elsif game.any? { |_, time| time > 170 } then "a picture stays for #{game.map(&:last).max}"
  elsif !last_wait.between?(1_600, 1_850) then "the seventh light waits for #{last_wait}"
  elsif behind.first(SIX_LIGHTS.size).map(&:first) != SIX_LIGHTS then "the score is #{behind.map(&:first).first(SIX_LIGHTS.size)}"
  elsif !lit_on(behind[SIX_LIGHTS.size].first).include?([2, 2]) then "no game follows"
  else Pictures.against("roll", game.last.first)
  end
end
tilted_hands = { tilts: TILTS, lines: 60_000, stop: 7_500 }
games.holds("roll", **tilted_hands, &rolls_to_lights)
{ "a marble that rolls uphill" => { "~pullUp" => "pullUp" },
  "a marble that leaves the LEDs" => { "Int.max (0, Int.min (way + pull, 5 * led - 1))" => "way + pull" },
  "a light that is where the marble is" => { "x + 1 + Random.below 24" => "x" },
  "a light that waits as long as the one before" => { "wait - wait div 10" => "wait" },
  "a light that waits without end" => { "else if waited + 1 = wait then score" => "" },
  "a light that does not blink" => { "waited mod 8 < 4" => "true" },
  "a light that is no point" => { "score + 1" => "score" } }.each do |what, change|
  games.caught(what, "roll", program: change, **tilted_hands, &rolls_to_lights)
end

# What a frame takes of both processes, between two times of the game, by the readings of the sensor.
roll_cost = lambda do |program|
  early, late = [500, 4_000].map { |stop| games.play("roll", program:, **tilted_hands, stop:) }
  frames = [late, early].map { _1.sent(0).size }.reduce(:-)
  dear(frames, taken(late, 0).zip(taken(early, 0)).map { _1 - _2 }, steps: 2_300, bytes: 1, exchanges: 1)
end
roll_cost.call(nil)&.then { games.wrong("roll", _1) }
turned_lights = { "(x, y, dot) :: lights" => "if waited mod 2 = 0 then List.rev ((x, y, dot) :: lights) else (x, y, dot) :: lights" }
games.wrong("roll, a list that is turned round at each second frame", "not found out") unless roll_cost.call(turned_lights)

# The sensor loses its power while the marble is held against the edge: behind the four exchanges of
# its start and 13 readings.  The game stands still, starts it again and goes on.
cut = { "= games (Screen.grid Services.screen, sensor)" =>
  "=\n  ( ignore (I2c.exchange (sensor, 0, fn room => Buffer.buildInto (room, <<0xF0:u8, 144:u8, 7:u8, 0:u8>>)))\n" \
  "  ; games (Screen.grid Services.screen, sensor) )" }
games.holds("roll", program: cut, **tilted_hands, &rolls_to_lights)
games.caught("a sensor that is not started again", "roll",
             program: { **cut, "find sensor, (right" => "started, (right" }, **tilted_hands, &rolls_to_lights)

# Where the left side of the player's car is, if nothing lies over its lower seven rows.
CAR = %w[01111111111111110 11111111111111111 10011111111111001 10011111111111001 11111111111111111 11110000000001111 11110000000001111].freeze
def car_on(glass) = glass.dots(0, 56, 128, 7).then { |rows| (0..111).find { |x| rows.map { _1[x, 17] } == CAR } }

# Hands that steer against each bend and past each car, until the car is steered into one from the
# side.  The second game goes straight behind a car and into it, which its count of frames tells.  In
# the third the car goes to the right edge of the screen and then to the left one, where it stands
# still on the grass.  Of bends: 0 left, 1 oled, 2 right, 3 speaker.
STEERS = { 0 => [189, 16, 5, 4, 7, 4, 12, 4, 17, 4, 236, 2, 181, 50, 9999],
           2 => [0, 8, 34, 4, 30, 4, 26, 4, 182, 4, 6, 4, 5, 4, 1, 8, 3, 4, 3, 4, 4, 4, 4, 4, 3, 4, 4, 4, 3, 4, 3, 4, 3, 4, 4, 4, 3, 4, 4, 4, 24, 4, 31, 7, 44, 12, 86, 45, 9999] }.freeze
CRASH = [220, 110, 55, 0].freeze
drives = lambda do |acts|
  said, game, behind = one_game(seen(acts, 1))
  said_next, _, behind = one_game(behind)
  scores = game.filter_map { score_on(_1)&.to_i }.uniq # by its first two digits
  places = behind.filter_map { car_on(_1) }
  pitches = acts.calls(3, 0).map { |(period, high), _| high.zero? ? 0 : 1_000_000_000 / period }
  first, second, third = pitches.join(" ").split(CRASH.join(" ")).map { |hum| hum.split.map(&:to_i) }
  rise = first.first(440)
  if [said, said_next] != ["score 109", "score 13"] then "the games end with #{[said, said_next]}"
  elsif second.size != 108 then "the car ahead is hit at frame #{second.size}"
  elsif scores != [*0..99] then "it shows the scores #{scores}"
  elsif places.minmax != [0, 111] then "the car goes from #{places.min} to #{places.max}"
  elsif rise != rise.sort || [rise.first, rise.last, first.max] != [200, 420, 420] then "the hum goes from #{rise.first} to #{rise.last} and is #{first.max} at the most"
  elsif third.last(10) != [100] * 10 then "the car on the grass ends at a hum of #{third.last(10)}"
  else pictured("bends", game, 450) || dear_play(acts, steps: 29_200, bytes: 373.1, exchanges: 14.3)
  end
end
driven = { hands: STEERS, lines: 90_000, stop: 32_000 }
games.holds("bends", **driven, &drives)
{ "a road that does not bend" => { "val bend = bend + Int.sign (nextBend - bend)" => "val bend = 0" },
  "a bend that does not push" => { "steered - bend * speed div 1024" => "steered" },
  "marks that stand still" => { " - way div 64 mod 40" => "" },
  "cars ahead that a slow car does not reach" => { "way div 128 - wayBefore div 128" => "speed div 128" },
  "a car hit before it is there" => { "distance < 8" => "distance < 10" },
  "a car hit too late" => { "distance < 8" => "distance < 6" },
  "a car that drives through others" => { "if List.exists isHit cars then" => "if false then" },
  "a car that leaves the screen" => { "Int.min (steered - bend * speed div 1024, farthestAside)" => "steered - bend * speed div 1024" },
  "grass as fast as the road" => { "if isOnGrass then" => "if false then" },
  "a hum that stays the same" => { "100 + speed div 2" => "200" },
  "a list that is turned round at each frame" => { "Screen.frame (screen,\n      (0" => "Screen.frame (screen, (if way mod 2 = 0 then List.rev else fn things => things) (\n      (0", "hills)]);" => "hills)]));" } }.each do |what, change|
  games.caught(what, "bends", program: change, **driven, &drives)
end
higher = games.play("bends", program: { "val rows = 24" => "val rows = 32" }, **driven, stop: 10_000)
dear_play(higher, steps: 32_080, bytes: 548.4, exchanges: 19.8)&.then { games.wrong("bends with 32 rows of road", _1) }

# The programs that the page prints, as examples of their own, and the changes that it prints for the game.
PAGE = File.read(File.expand_path("../../../docs/language/games.md", __dir__))
PRINTED = %w[moves follows bounces catch counts snake].freeze
programs = programs_of(PAGE)
abort "desk.rb: the page prints #{programs.size} programs, where #{PRINTED.size} are played" if programs.size != PRINTED.size
PRINTED.zip(programs) { |name, program| lay_out(printed, name, program) }
page = Desk.new(examples: printed, smlmc:, runner: counting[:runner], work: File.join(work, "page"))
uncommented = ->(text) { text.gsub(/ *#.*$/, "").lines.reject { _1.strip.empty? } }
same = %w[catch snake].all? do |name|
  toml, sml = programs[PRINTED.index(name)]
  sml == File.read(File.join(examples, name, "#{name}.sml")) &&
    uncommented.(toml) == uncommented.(File.read(File.join(examples, name, "#{name}.toml")))
end
page.wrong("the page", "a game that it prints is not the example") unless same

# The ball crosses the screen, down and to the right, and begins again: 0 oled.
crosses = lambda do |acts|
  balls = seen(acts, 0).first(200).map { ball_on(_1) }
  expected = (1..200).map { |frame| [2 * frame % 128, frame % 64] }.map { |x, y| x > 124 || y > 60 ? nil : [x, y] }
  "the ball is at #{balls.first(70)}" if balls != expected
end
page.holds("moves", lines: 20_000, &crosses)
page.caught("a ball that does not fall", "moves", program: { "(y + 1) mod 64" => "y" }, lines: 20_000, &crosses)

# The bat goes to each edge and stops there.
follows = lambda do |acts|
  starts, ends = seen(acts, 1).map { bat_on(_1) }.transpose
  "the bat goes from #{starts.min}..#{ends.min} to #{starts.max}..#{ends.max}" if [starts.min, ends.min, starts.max, ends.max] != [0, 23, 104, 127]
end
to_the_edges = { hands: { 0 => [5, 20, 9999], 2 => [30, 40, 9999] }, lines: 5_000 }
page.holds("follows", **to_the_edges, &follows)
page.caught("a bat that no button moves to the right", "follows", program: { "if Button.down right" => "if false" }, **to_the_edges, &follows)

# The ball falls onto the bat, flies up to the top, falls beside the bat and begins again.
bounces = lambda do |acts|
  balls = seen(acts, 1).map { ball_on(_1) }.compact
  downs = balls.map(&:last)
  flight = [*1..56, *56.downto(0), *1..60]
  "the ball is at #{balls.first(180)}" if downs.first(flight.size) != flight || balls[flight.size] != [60, 0]
end
untouched = { hands: { 0 => [9999], 2 => [9999] }, lines: 20_000 }
page.holds("bounces", **untouched, &bounces)
page.caught("a ball that flies through the bat", "bounces", program: { "else if isHit then ~1" => "" }, **untouched, &bounces)

page.holds("catch", **played, &catches)
page.holds("snake", **played_too, &bites)

# A cheap picture leaves the most frames that a second can have, behind the first second, which
# has the start.
thirty = lambda do |acts|
  counts = acts.said.map(&:last).drop(1)
  "it says #{counts.uniq}" if counts.size < 3 || counts.any? { |line| ![28, 29, 30].map { "#{_1} frames in this second" }.include?(line) }
end
page.holds("counts", lines: 10_000, &thirty)
page.caught("a second that is two", "counts", program: { "Time.fromSeconds 1" => "Time.fromSeconds 2" }, lines: 10_000, &thirty)

# The changes for fun: whole lines, each time those without a sign and with a -, and those that are there
# then.
smaller, aiming, wired, beeping = PAGE.scan(/^```diff\n(.*?)^```$/m).map do |(text)|
  text.split("\n\n").to_h do |change|
    lines = change.lines(chomp: true)
    before, after = ["+", "-"].map { |sign| lines.reject { _1.start_with?(sign) }.map { "#{_1[1..]}\n" }.join }
    [/^#{Regexp.escape(before)}/, after]
  end
end
page.holds("catch", program: smaller, **played) do |acts|
  first, last = bat_on(seen(acts, 1).first)
  "the bat is from #{first} to #{last}" if last - first != 11
end

# The ball comes down with its middle in the middle fifth of the bat, at 27, and goes straight up.
page.holds("catch", program: aiming, **played) do |acts|
  balls = seen(acts, 1).map { ball_on(_1) }[57, 3]
  "the ball is at #{balls}" if balls != [[27, 56], [27, 55], [27, 54]]
end

# Each hit sounds for one frame: 3 speaker.
page.holds("catch", project: wired, program: beeping, **played) do |acts|
  tones = acts.calls(3, 0).map { |(period, high), _| high.zero? ? 0 : period }
  "it sounds #{tones.tally}" if tones.count(1_000_000_000 / 880) != 5 || tones.uniq.size != 2 || tones.each_cons(2).any? { |pair| pair.min.positive? } || tones.last != 0
end

# The clock that the page of screens prints: in each second of a minute the twelve hours as
# dots, and one hand from the middle that is 26 dots long and points at the second.
SCREENS = File.read(File.expand_path("../../../docs/language/screens.md", __dir__))
clock = SCREENS[/^### A clock's hand\n.*?(?=^##)/m].scan(/^```(toml|sml)\n(.*?)^```$/m).to_h
FileUtils.mkdir_p(File.join(printed, "clock"))
clock.each { |kind, text| File.write(File.join(printed, "clock/clock.#{kind}"), text) }
turns = lambda do |acts|
  faces = seen(acts, 0).first(60).map do |glass|
    lit = [*0...64].product([*0...64]).filter_map { |y, x| Complex(x - 32, 32 - y) if glass.lit?(32 + x, y) }
    lit.partition { _1.abs < 28 }
  end
  wrong = faces.each_with_index.find_index do |(hand, hours), index|
    toward = Complex.polar(1, Math::PI / 2 - index * Math::PI / 30)
    beside = hand.map { (_1 / toward).imaginary.abs }.max
    hours.size != 12 || !hand.include?(0) || beside > 1.2 || !(hand.map(&:abs).max - 26).between?(-1, 1) || hand.map { (_1 / toward).real }.min < -1
  end
  "of #{faces.size} faces that of second #{wrong} is wrong" if faces.size != 60 || wrong
end
page.holds("clock", lines: 60_000, &turns)
page.caught("a hand that goes the other way", "clock", program: { "32 + Real.round" => "32 - Real.round" }, lines: 60_000, &turns)

exit 1 if [desk, row_desk, led_desk, games, page].sum(&:failures).positive?
puts "desk: the programs do on a desk what they are for, and the changed ones do not"
