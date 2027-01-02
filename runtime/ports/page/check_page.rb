#!/usr/bin/env ruby
# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# check_page.rb SMLMC RUNNERS WORK [NODE MODULES]
#
# Programs on the boards that a page draws, the Pico where no other is named. SMLMC builds
# each, and page_runner_BOARD, which is in the directory RUNNERS, says what a page would
# see of it: which level a pin has and when,
# how bright its light was, how high its buzzer sounds, the colors of its strip, what is on
# its screen, and what the program said. The pins of examples/blink are told line by line,
# and so is every image that the board refuses. The other examples run under presses and
# turns at stated times, with their own project files, whose contacts are named as the Pico
# prints them. The flames burn on the Interstate 75 W, and each picture on its panel is the
# one that this file works out by itself. The snake crawls on the BBC micro:bit V2, turned by
# both of its buttons, and each picture on its LEDs is the one that the levels of their pins mean.
# There too a clap switches a lamp, a recording is said again, and the other board answers.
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
# changed, each in the native build and in the module, a run that goes past its grant, a
# button that gives the level of its pull while it is down, a strip without its last LED, a
# humidity with two bits in each other's place, a panel with a row in another's place and one
# with red for blue, a table with one name wrong, LEDs one column to the right, LEDs whose rows
# are taken for their columns, an LED that is lit for a third of its turn taken for a whole one,
# the two buttons in each other's place, a clap that lasts, a voice that goes on behind a recording,
# a run of sound played twice, a parrot that keeps what it said, and a module that loads without
# judging.
#
# Prints a line for each failure and exits 1 if there was any.

require "fileutils"
require "timeout"

require_relative "../../../compiler/test/end_to_end/acts"
require_relative "../../../compiler/test/end_to_end/fault_lines"
require_relative "../../../compiler/test/end_to_end/pictures"

# The glass of a screen by the dots that page_runner_BOARD tells: eight in two digits of hex.
class ToldGlass < Glass
  def initialize(told)
    super()
    @rows = told.scan(/\h{32}/).map { _1.to_i(16).to_s(2).rjust(128, "0") }
  end

  def lit?(x, y) = @rows.fetch(y)[x] == "1"
end

class PageCheck
  EXAMPLES = File.expand_path("../../../examples", __dir__)
  BLINK = File.join(EXAMPLES, "blink/blink")
  IN_NODE = File.expand_path("../../../web/test", __dir__)
  SECONDS = 60
  GRANT = 2000
  # The most bytes of an image that the board has room for.
  ROOM = 256 * 1024
  # The answers of a start (page.h).
  REFUSED = "start 2\n"
  NO_DEVICE = "start 4\n"
  NO_MEMORY = "start 5\n"
  # What a hand sets, and the libraries that tell a part, each by its bit (spec/page).
  PRESSED = 1
  TURN = 2
  DHT11_TEMPERATURE = 3
  DHT11_HUMIDITY = 4
  DHT22_TEMPERATURE = 5
  DHT22_HUMIDITY = 6
  DHT11 = 1 << 1
  DHT22 = 1 << 2
  TONE = 1 << 4

  BLINKS = <<~LINES
    start 0
    device 0 1 15 GP15 6c6564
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
  # A program that a press alone wakes: its lamp is lit while the button is down.
  WAITS_FOR_A_PRESS = <<~SML
    datatype message = Changed
    fun follow (button, lamp, inbox) =
      ( Pin.set (lamp, not (Pin.read button))
      ; case Process.receive inbox of Changed => follow (button, lamp, inbox) )
    fun main ({button : Pin.input, lamp : Pin.output}, inbox) =
      (Process.watch (button, inbox, Changed); follow (button, lamp, inbox))
  SML
  BUTTON_AND_LAMP = <<~TOML
    [devices]
    button = { at = "GP14", pull = "up" }
    lamp = "GP15"
  TOML
  # What examples/screen shows of the sensor that no hand has moved.
  IN_THE_ROOM = ["70 \u00B0F", "45 %", "", ""].freeze
  IN_THE_COLD = ["~4 \u00B0F", "100 %", "", ""].freeze
  # What the library screen says where nothing answers at its address.
  UNANSWERED = "no screen answers: look at its four wires, then at its address"
  # Both numbers of a DHT22, in tenths, every two seconds.
  BOTH_NUMBERS = <<~SML
    fun tenths number = Int.toString (Int.quot (number, 100))
    fun run climate =
      ( Process.sleep (Time.fromSeconds 2)
      ; case Dht22.read climate of
          Ok {temperature, humidity} => Log.line (tenths temperature ^ " " ^ tenths humidity)
        | Err error => Log.line (Dht22.explain error)
      ; run climate )
    fun main {climate : Dht22.sensor} = run climate
  SML
  # A program that the end of a turn alone wakes: how many times the wire had.
  WAITS_FOR_PULSES = <<~SML
    datatype message = Answered
    fun times (reply : local bytes, count) =
      case reply of <<_:u16le, rest:bytes>> => times (rest, count + 1) | _ => count
    fun told (climate, inbox) =
      case Process.receive inbox of Answered =>
        case Pulse.answer (climate, fn reply => times (reply, 0)) of
          Ok count => Log.line (Int.toString count)
        | Err Pulse.Answer.Empty => told (climate, inbox)
        | Err Pulse.Answer.Lost => Log.line "lost"
    fun main ({climate : Pulse.line}, inbox) =
      ( Process.watch (climate, inbox, Answered)
      ; ignore (Pulse.exchange (climate, 2000, 84))
      ; told (climate, inbox) )
  SML
  CLIMATE = "[devices]\nclimate = { at = \"PULSES\", line = \"GP17\" }\n"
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

  # The board with the panel, whose program has more to do in a turn, and what is on it.
  WALL = { board: "interstate75w", grant: 500_000 }.freeze
  WALL_WIDTH = 64
  WALL_LEDS = WALL_WIDTH * 32
  # The panel and the board's own light and button at once: a press lights the one, and an
  # LED in a corner of the other.
  ALL_AT_ONCE = <<~SML
    val (red, black) = (Color.rgb (200, 0, 0), Color.rgb (0, 0, 0))
    fun main {panel : ColorLed.strip, led : ColorLed.strip, a : Pin.input} =
      let
        val color = if Pin.read a then black else red
      in
        ( ColorLed.set (panel, 2047, color); ColorLed.show panel
        ; ColorLed.set (led, 0, color); ColorLed.show led
        ; Process.sleep (Time.fromMilliseconds 50)
        ; main {panel = panel, led = led, a = a} )
      end
  SML
  OWN_PARTS = <<~TOML
    [devices]
    panel = { at = "HUB75", pixels = 2048 }
    led = { at = "LED", pixels = 1 }
    a = { at = "A", pull = "up" }
  TOML
  # The names that the table of the board has for an output pin.
  NO_SUCH_PIN = 'this board has no output pin GP15. It has: SDA SCL$'

  # The board with 25 LEDs, and the pins of their rows from the top and columns from the left.
  FACE = { board: "microbit" }.freeze
  ROW_PINS = [21, 22, 15, 24, 19].freeze
  COLUMN_PINS = [28, 11, 31, 37, 30].freeze
  # Two LEDs of a round of 15 ms, one lit for a row's turn and one for a third of it.
  A_THIRD = <<~SML
    fun light (row, lit, dark) =
      ( Pin.set (row, true); Process.sleep (Time.fromMilliseconds lit)
      ; Pin.set (row, false); Process.sleep (Time.fromMilliseconds dark) )
    fun main {row1 : Pin.output, row2 : Pin.output, col1 : Pin.output} =
      ( Pin.set (col1, false); light (row1, 3, 0); light (row2, 1, 11)
      ; main {row1 = row1, row2 = row2, col1 = col1} )
  SML
  TWO_LEDS = "[devices]\nrow1 = \"ROW1\"\nrow2 = \"ROW2\"\ncol1 = \"COL1\"\n"

  # What the board with the 25 LEDs hears and says: a lamp that a clap switches, somebody who says
  # twice what it heard, and somebody who sends a text and then a voice and says what comes back.
  CLAP = 7
  CLAPS = <<~SML
    fun run (microphone, lamp, lit) =
      ( Pin.set (lamp, lit); Process.sleep (Time.fromMilliseconds 300); Microphone.waitFor (microphone, 80)
      ; run (microphone, lamp, not lit) )
    fun main {microphone : Microphone.microphone, lamp : Pin.output} = run (microphone, lamp, false)
  SML
  CLAPS_TOML = "libraries = [\"microphone\"]\n[devices]\nmicrophone = \"MICROPHONE\"\nlamp = \"P0\"\n"
  SAYS_AGAIN = <<~SML
    fun main {microphone : Microphone.microphone, speaker : Sound.speaker} =
      ( Sound.play (speaker, Microphone.record (microphone, 1200)); Process.sleep (Time.fromMilliseconds 300)
      ; Sound.play (speaker, Microphone.record (microphone, 1200)) )
  SML
  SAYS_AGAIN_TOML = "libraries = [\"microphone\", \"sound\"]\n[devices]\nmicrophone = \"MICROPHONE\"\nspeaker = \"SPEAKER\"\n"
  TALKS = <<~SML
    fun told radio =
      case Radio.heard radio of
        SOME (Radio.Text text) => (Log.line text; told radio)
      | SOME _ => told radio
      | NONE => ()
    fun main {radio : Radio.radio, voice : Voice.radio, microphone : Microphone.microphone, speaker : Sound.speaker} =
      let
        fun listen 0 = ()
          | listen left =
              ( told radio
              ; case Voice.heard (voice, 2000) of SOME said => Sound.play (speaker, said) | NONE => Process.sleep (Time.fromMilliseconds 10)
              ; listen (left - 1) )
      in
        Radio.send (radio, "hello"); Radio.send (radio, "again"); listen 120;
        let val said = Microphone.record (microphone, 900)
        in Radio.send (radio, "bye"); Voice.send (voice, said); listen 250 end
      end
  SML
  TALKS_TOML = "libraries = [\"microphone\", \"sound\", \"radio\", \"voice\"]\n[devices]\nmicrophone = \"MICROPHONE\"\nspeaker = \"SPEAKER\"\n" \
               "radio = \"RADIO\"\nvoice = \"RADIO\"\n"

  # Of the wave of examples/dimmer.
  PERIOD_US = 983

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

  # The light is as bright as the knob is turned: about half before a hand, dark at one
  # end and full at the other.  A share of less than a period of the wave says nothing.
  def dims
    image = example("dimmer", {})
    seen = run("examples/dimmer", image, 80, hands: hands(TURN, 200_000 => 0, 400_000 => 65_535))
    shares = [[0, 0]] + seen.scan(/^(\d+) light 15 (\d+)$/).map { |pair| pair.map { Integer(_1) } }
    middle = shares.each_cons(2).filter_map { |(before, _), (time, share)| share if time < 200_000 && time - before > PERIOD_US }
    ends = [400_000, 700_000].map { |before| shares.reverse.find { |time, _| time < before }.last }
    told = [middle.size > 3 && middle.all?(480..520), *ends]
    wrong("examples/dimmer", "the light is #{told}:\n#{seen}") unless told == [true, 0, 1000]
  end

  # Each press switches the lamp, at one of the looks that the program takes at the button.
  def switches
    image = example("switch", "D5" => "GP14", "D7" => "GP15")
    presses = hands(PRESSED, 100_000 => 1, 200_000 => 0, 300_000 => 1, 400_000 => 0)
    seen = run("examples/switch", image, 100, hands: presses)
    told = seen.scan(/^(\d+) pin 15 (low|high)$/).map { |time, level| [level, Integer(time) / 50_000] }
    wrong("examples/switch", "the lamp was #{told}:\n#{seen}") unless told == [["low", 0], ["high", 2], ["low", 6]]
    found_out("a button that answers its pull while it is down", native(image, 100, "_seed_pulled", hands: presses), seen)
  end

  # The servo's wave is high for 1.5 ms of its 20 with the knob in the middle. With no turn
  # and with all of it the servo gets there in less than 400 ms and stops 3 degrees before the
  # end, where the wave is high for 0.533 ms and for 2.466 ms. The light is asked for twice in
  # each period, and the first time within its first millionths of a second. A wave comes at
  # the end of the one before it.
  def follows_the_knob
    image = example("knob", "D9" => "GP9")
    turns = hands(TURN, 200_000 => 0, 800_000 => 65_535, 1_400_000 => 65_536)
    seen = run("examples/knob", image, 160, hands: turns)
    shares = seen.scan(/^(\d+) light 9 (\d+)$/).map { |found| found.map(&:to_i) }.reject { |_, share| share == 1000 }
    told = [0...200_000, 600_000...800_000, 1_200_000...1_400_000].map do |span|
      shares.select { |time, _| span.cover?(time) }.map(&:last).uniq
    end
    wrong("examples/knob", "the light is #{told}:\n#{seen}") unless told == [[75], [26], [123]]
    wrong("examples/knob", "a turn past the last was taken:\n#{seen}") unless seen.match?(/ hand 0 2 65536 refused$/)
  end

  # The notes, each as long as the program has it: a buzzer, by the library that it names.
  def plays
    seen = run("examples/tune", example("tune", "D9" => "GP9"), 40, libraries: TONE)
    heard = seen.scan(/^\d+ pitch 9 (\d+)$/).flatten.map(&:to_i)
    wrong("examples/tune", "it plays #{heard}:\n#{seen}") unless heard == [330, 262, 294, 196, 0, 262, 294, 330, 262, 0]
  end

  # The LED of the button's program is lit at one press and dark at the next.
  def lights_a_color
    image = example("button", "BOOT" => "GP14", "NEOPIXEL" => "GP15")
    presses = hands(PRESSED, 100_000 => 1, 200_000 => 0, 300_000 => 1, 400_000 => 0)
    seen = run("examples/button", image, 80, hands: presses)
    told = strips(seen).map { |time, colors| [colors, time / 50_000] }
    wrong("examples/button", "the LED was #{told}:\n#{seen}") unless told == [[[[0, 40, 60]], 2], [[[0, 0, 0]], 6]]
  end

  # Each picture of the rainbow is a step further round the wheel of colors, whole on the
  # strip's 30 LEDs.
  def runs_a_rainbow
    image = example("rainbow", "D5" => "GP5")
    seen = run("examples/rainbow", image, 60)
    pictures = strips(seen).map(&:last)
    expected = pictures.each_index.map { |step| Array.new(30) { |pixel| dimmed_wheel(step + 8 * pixel) } }
    wrong("examples/rainbow", "it shows #{pictures}:\n#{seen}") unless pictures.size > 10 && pictures == expected
    found_out("a strip without its last LED", native(image, 60, "_seed_one_short"), seen)
  end

  # Each picture of the fire, from the first that is not black, and no other: the program
  # shows thirty in a second, and the panel has each before the next.
  def burns
    image = example("flames", {})
    seen = run("examples/flames", image, 150, **WALL)
    pictures = panels(seen).map(&:last)
    expected = fires.lazy.drop_while { |picture| picture.flatten.sum.zero? }.first(pictures.size)
    unlike = pictures.zip(expected).index { |shown, burnt| shown != burnt }
    wrong("examples/flames", "picture #{unlike} of #{pictures.size} is another") if unlike || pictures.size < 40
    ["a row in another's place", "red for blue"].zip(%w[_seed_row_shifted _seed_red_for_blue]) do |fault, seed|
      found_out(fault, native(image, 150, seed, **WALL), seen)
    end
    found_out("a name wrong in the table", native(image, 150, "_seed_named_wrong", **WALL), seen, start: NO_DEVICE)
  end

  def lights_all_at_once
    image = built("own_parts", ALL_AT_ONCE, toml: OWN_PARTS)
    presses = hands(PRESSED, 100_000 => 1, 200_000 => 0)
    seen = run("a panel, a light and a button", image, 60, hands: presses, **WALL)
    corners = panels(seen).map { |time, colors| [time / 100_000, colors.last] }
    lights = strips(seen).map { |time, colors| [time / 100_000, *colors] }
    expected = [[1, [200, 0, 0]], [2, [0, 0, 0]]]
    wrong("a panel, a light and a button", "#{corners} and #{lights}:\n#{seen}") unless [corners, lights] == [expected, expected]
    elsewhere = run("a pin that the board has not", built("no_pin", File.read("#{BLINK}.sml")), 5, project: "no_pin", **WALL)
    wrong("a pin that the board has not", elsewhere) unless elsewhere.match?(/#{NO_SUCH_PIN}/)
  end

  # Each picture on the LEDs is that of a whole round of their rows, by the pins: none is
  # missed, and there is no other. The snake is turned by A and then by B.
  def crawls
    image = example("snake_leds", {})
    presses = [*hands(PRESSED, 700_000 => 1, 760_000 => 0), *hands_at(1, PRESSED, 1_500_000 => 1, 1_560_000 => 0)]
    seen = run("examples/snake_leds", image, 1500, hands: presses, **FACE)
    shown = matrices(seen).map { |picture| picture.map { |light| light == 255 ? 1 : light } }
    expected = by_pins(seen)
    wrong("examples/snake_leds", "it shows\n#{shown}\nand its pins\n#{expected}") unless shown.size > 15 && [shown.size, shown.size + 1].include?(expected.size) && expected.first(shown.size) == shown
    { "LEDs one column to the right" => "_seed_led_right", "rows taken for columns" => "_seed_rows_for_columns",
      "the buttons exchanged" => "_seed_buttons_exchanged" }.each do |fault, seed|
      found_out(fault, native(image, 1500, seed, hands: presses, **FACE), seen)
    end
  end

  # The heart as it is kept, without the text before it.
  def leaves_a_heart
    project, program = %w[toml sml].map { File.read(File.join(EXAMPLES, "heart/heart.#{_1}")) }
    seen = run("examples/heart", built("heart", program.sub(/ignore \(Grid\.scroll .*\n  ; /, ""), toml: project), 200, **FACE)
    shown = matrices(seen).last.to_a.each_slice(COLUMN_PINS.size).map { |row| row.map { _1 == 255 ? "1" : "0" }.join }
    wrong("examples/heart", Pictures.against("heart", shown)) if Pictures.against("heart", shown)
  end

  def dims_an_led
    image = built("third", A_THIRD, toml: TWO_LEDS)
    seen = run("an LED lit for a third of its turn", image, 60, **FACE)
    whole, third, *others = matrices(seen).last.to_a.values_at(0, COLUMN_PINS.size, 1, COLUMN_PINS.size + 1)
    wrong("an LED lit for a third of its turn", seen) unless whole == 255 && third&.between?(130, 140) && others.sum.zero?
    found_out("a third of a turn taken for all of it", native(image, 60, "_seed_any_time", **FACE), seen)
  end

  # A clap switches the lamp within a run of the microphone and the program's own look at it.
  def hears_claps
    image = built("claps", CLAPS, toml: CLAPS_TOML)
    claps = { 1_000_000 => 1, 2_000_000 => 1, 3_000_000 => 0 }
    seen = run("a clap", image, 800, hands: hands_at(1, CLAP, claps), **FACE)
    told = seen.scan(/^(\d+) pin 2 (low|high)$/)
    right = told.map(&:last) == %w[low high low] && told.drop(1).zip(claps.keys).all? { |(time, _), clap| time.to_i.between?(clap, clap + 30_000) }
    wrong("a clap", "the lamp was #{told}") unless right
    found_out("a clap that lasts", native(image, 800, "_seed_clap_lasts", hands: hands_at(1, CLAP, claps), **FACE), seen)
  end

  # What was recorded is played in the time that it took, with no gap, and both times from the
  # first word on, so that it begins softly and is loud soon.
  def says_again
    image = built("says_again", SAYS_AGAIN, toml: SAYS_AGAIN_TOML)
    seen = run("a recording said again", image, 2000, **FACE)
    both = sounds(seen)
    wrong("a recording said again", "it plays #{both.map(&:size)} runs:\n#{seen}") unless greetings?(both)
    { "a voice that goes on behind a recording" => "_seed_voice_goes_on", "a run played twice" => "_seed_run_twice" }.each do |fault, seed|
      wrong("#{fault}, seeded", "not found out") if greetings?(sounds(native(image, 2000, seed, **FACE)))
    end
  end

  # The other board says two quick texts once more, and a text and the voice behind it, and nothing
  # a second time.
  def talks
    image = built("talks", TALKS, toml: TALKS_TOML)
    seen = run("another board", image, 4000, **FACE)
    wrong("another board", seen) unless answers?(seen)
    wrong("a parrot that keeps what it said, seeded", "not found out") if answers?(native(image, 4000, "_seed_keeps_what_it_said", **FACE))
  end

  # The sensor's two numbers on the screen, as they are at first and as a hand sets them
  # then; and with the screen's address changed to one at which the board has nothing, the
  # library's words.
  def prints
    project, program = %w[toml sml].map { File.read(File.join(EXAMPLES, "screen/screen.#{_1}")) }
    set = [*hands(DHT11_TEMPERATURE, 5_000_000 => -200), *hands(DHT11_HUMIDITY, 5_000_000 => 1000)]
    seen = run("examples/screen", built("screen", program, toml: project), 400, libraries: DHT11, hands: set)
    bench = "\ndevice 0 7 17 GP17 #{hex("climate")}\ndevice 1 6 4 I2C #{hex("oled")}\n"
    wrong("examples/screen", "its bench is\n#{seen}") unless seen.include?(bench)
    lines = seen.scan(/^(\d+) screen 1 (\h+)$/).map { |time, told| [Integer(time), ToldGlass.new(told).lines] }
    at_first = lines.select { |time, _| time < 5_000_000 }.last&.last
    wrong("examples/screen", "at first it shows #{at_first}") unless at_first == IN_THE_ROOM
    wrong("examples/screen", "at the end it shows #{lines.last}") unless lines.last&.last == IN_THE_COLD

    elsewhere = built("nowhere", program, toml: changed("screen", project, "0x3C" => "0x3E"))
    seen = run("a screen at another address", elsewhere, 200, libraries: DHT11)
    said = lines_said(seen).uniq
    wrong("a screen at another address", "it says #{said}:\n#{seen}") unless said == [UNANSWERED]
    wrong("a screen at another address", "it has a part:\n#{seen}") unless seen.include?("\ndevice 1 0 4 I2C ")
    wrong("a screen at another address", "it is drawn:\n#{seen}") if seen.match?(/^\d+ screen /)
  end

  # Degrees Fahrenheit of the slider's degrees Celsius, one of them below zero.
  def tells_the_climate
    image = example("climate", {})
    seen = run("examples/climate", image, 120, libraries: DHT11, hands: hands(DHT11_TEMPERATURE, 3_000_000 => -200))
    said = lines_said(seen)
    wrong("examples/climate", "it says #{said}:\n#{seen}") unless said.first(2) == ["70 F", "~4 F"]
    wrong("examples/climate", "its contact:\n#{seen}") unless seen.include?("device 0 7 17 GP17 ")
  end

  def reads_both_numbers
    image = built("both", BOTH_NUMBERS, toml: "libraries = [\"dht22\"]\n#{CLIMATE}")
    set = [*hands(DHT22_TEMPERATURE, 3_000_000 => -123), *hands(DHT22_HUMIDITY, 3_000_000 => 657)]
    seen = run("a DHT22", image, 120, libraries: DHT22, hands: set)
    said = lines_said(seen)
    wrong("a DHT22", "it says #{said}:\n#{seen}") unless said.first(2) == ["210 450", "~123 657"]
    found_out("a bit of the humidity exchanged", native(image, 120, "_seed_bit_exchanged", libraries: DHT22, hands: set), seen)
  end

  # The program is told at the end of the turn: of a sensor's answer once that is whole, and
  # of a wire that nothing is on once the kind's turn is over.
  def hears_the_end_of_a_turn
    image = built("pulses", WAITS_FOR_PULSES, toml: CLIMATE)
    { DHT22 => ["84", 2000 + 3000...2000 + 5000], 0 => ["1", 65_535...65_600] }.each do |libraries, (count, span)|
      seen = run("a program that waits for pulses", image, 20, libraries:)
      time = seen[/^(\d+) said #{hex(count)}$/, 1]
      wrong("a program that waits for pulses", "not #{count} within #{span}:\n#{seen}") unless span.cover?(time.to_i)
    end
  end

  # A program that waits for no time has something to do at a press, and no sooner.
  def wakes
    image = built("wakes", WAITS_FOR_A_PRESS, toml: BUTTON_AND_LAMP)
    seen = run("a program that waits for a press", image, 20, hands: hands(PRESSED, 70_000 => 1, 90_000 => 0))
    told = seen.scan(/^(\d+) pin 15 (low|high)$/)
    expected = [%w[0 low], %w[70000 high], %w[90000 low]]
    wrong("a program that waits for a press", "the lamp was #{told}:\n#{seen}") unless told == expected
  end

  def module_itself
    { "pico" => 704, "interstate75w" => 960, "microbit" => 512 }.each do |board, kib|
      said = output(@node, File.join(IN_NODE, "check_module.mjs"), File.join(@modules, "page_#{board}.wasm"), kib.to_s)
      wrong("the module of #{board}", said) unless said.empty?
    end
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
    seen = refusals(samples, "page_pico")
    wrong("the forbidden samples in the module", seen) unless count > 300 && seen == "#{count} samples\n"
    return if refusals(samples, "page_pico_seed_unjudged").match?(/: start 0 /)

    wrong("a module that loads without judging, seeded", "not found out")
  end

  private

  def refusals(samples, name)
    output(@node, File.join(IN_NODE, "page_forbidden.mjs"), samples,
           *[name, "page_pico_test_role"].map { File.join(@modules, "#{_1}.wasm") })
  end

  def wrong(what, message)
    @failures += 1
    puts "#{what}: #{message}"
  end

  def hex(text) = text.unpack1("H*")

  def lines_said(seen) = seen.scan(/^\d+ said (\h+)$/).map { |(line)| [line].pack("H*") }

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
    seen = run(what, image, runs, project:)
    wrong(what, "expected\n#{expected}and got\n#{seen}") unless seen == expected
  end

  def found_out(fault, seen, right, start: "start 0\n")
    wrong("#{fault}, seeded", "not found out:\n#{seen}") if seen == right || !seen.start_with?(start)
  end

  # What a page sees of the image, which is the same natively and in the module.
  def run(what, image, runs, **told)
    seen = native(image, runs, **told)
    return seen unless @node

    there = in_module(image, runs, **told)
    wrong(what, "natively\n#{seen}and in the module\n#{there}") unless there == seen
    seen
  end

  # project: the name of the program whose project file the board is told of; libraries:
  # the bits of those that the file names; hands: what a hand sets; grant: the fuel of a run.
  def native(image, runs, seed = "", board: "pico", grant: GRANT, **told)
    output(File.join(@runners, "page_runner_#{board}#{seed}"), image, grant.to_s, runs.to_s, *arguments(**told))
  end

  def in_module(image, runs, seed = "", board: "pico", grant: GRANT, **told)
    output(@node, File.join(IN_NODE, "page_runner.mjs"), File.join(@modules, "page_#{board}#{seed}.wasm"),
           image, grant.to_s, runs.to_s, *arguments(**told))
  end

  def arguments(project: nil, libraries: 0, hands: [])
    [project ? File.join(@work, "#{project}.project") : "-", libraries.to_s, *hands]
  end

  # A hand on a device of the program, for page_runner_BOARD: each value of what at its time.
  def hands_at(device, what, values) = values.map { |time, value| "#{time}:#{device}:#{what}:#{value}" }
  def hands(what, values) = hands_at(0, what, values)

  def file(name, bytes)
    path = File.join(@work, "#{name}.img")
    File.binwrite(path, bytes)
    path
  end

  # The sounds of the board's speaker, each as how loud its runs of 8 ms are; what comes
  # within 30 ms of the one before belongs to it. Runs that are told together count as one size.
  def sounds(seen)
    runs = seen.scan(/^(\d+) sound \d+ (\d+) (\d+) \h+$/).map { |row| row.map(&:to_i) }
    runs.slice_when { |one, other| other[0] - one[0] > 30_000 }.map do |sound|
      sound.flat_map { |_, count, loudness| [loudness] * (count / 128) }
    end
  end

  # Two sounds of 1200 ms each, give or take what the board fades and ends by, both of them soft
  # for the first 30 ms and loud when the first word is.
  def greetings?(sounds)
    sounds.size == 2 && sounds.all? do |runs|
      runs.size.between?(149, 156) && runs[1, 3].max < 700 && runs[15, 8].min > 1500
    end
  end

  # Each text is back once, a voice of 900 ms too, and the other board, which is one for both
  # devices, heard, spoke and fell silent; then it heard the last text and the voice, and said one
  # after the other.
  def answers?(seen)
    states = ->(device) { seen.scan(/^\d+ state #{device} (\d)$/).flatten }
    devices = %w[radio voice].map { |field| seen[/^device (\d+) 14 \d+ RADIO #{hex(field)}$/, 1] }
    lines_said(seen) == %w[hello again bye] && sounds(seen).map(&:size).then { |sizes| sizes.size == 1 && sizes[0].between?(111, 119) } &&
      devices.all? { states[_1] == %w[1 2 0 1 2 0 2 0] }
  end

  # What the program's strip showed: each time and the colors of its LEDs from then on.
  def strips(seen, part = "strip")
    seen.scan(/^(\d+) #{part} \d+ (\h+)$/).map { |time, colors| [Integer(time), [colors].pack("H*").bytes.each_slice(3).to_a] }
  end

  def panels(seen) = strips(seen, "panel")

  # The pictures of the board's LEDs, each as the red of every LED: they have no other color.
  def matrices(seen)
    strips(seen, "matrix").map do |_, colors|
      colors.map { |red, green, blue| green + blue == 0 ? red : abort("an LED of the board is green or blue") }
    end
  end

  # The pictures that whole rounds of the rows show, one after another, from the first that is
  # not dark: an LED is lit, 1, while the pin of its row is high and that of its column low.
  def by_pins(seen)
    levels = {}
    rows = seen.scan(/^(\d+) pin (\d+) (\w+)$/).chunk_while { |one, other| one[0] == other[0] }.filter_map do |changes|
      changes.each { |_, pin, level| levels[pin.to_i] = level }
      COLUMN_PINS.map { levels[_1] == "low" ? 1 : 0 } if ROW_PINS.any? { levels[_1] == "high" }
    end
    rounds = rows.each_slice(ROW_PINS.size).select { _1.size == ROW_PINS.size }.map(&:flatten)
    rounds.chunk_while { |one, other| one == other }.map(&:first).drop_while { _1.sum.zero? }
  end

  # The pictures of examples/flames, one after another, by its own rule: a heat for each LED
  # and for a row of embers below the last, and a row of numbers that looks like chance.
  def fires
    heats = Array.new(WALL_LEDS + WALL_WIDTH + 1, 0)
    number = 1
    Enumerator.produce do
      WALL_LEDS.upto(heats.size - 2) do |ember|
        heats[ember] = (heats[ember] + number / 410 - 80).clamp(0, 255)
        number = following(number)
      end
      WALL_LEDS.times do |led|
        below = heats[led + WALL_WIDTH - 1, 3]
        heats[led] = [(below[0] + 2 * below[1] + below[2] - number / 2048) / 4, 0].max
        number = following(number)
      end
      heats.first(WALL_LEDS).map { |heat| [(2 * heat - 20).clamp(0, 170), ((heat - 70) * 3 / 4).clamp(0, 110), 0] }
    end
  end

  def following(number) = (number * 25_173 + 13_849) % 65_536

  # The color of the rainbow at a place of the wheel of 256: red, green and blue in thirds
  # of it, each of which rises to 255 and falls, dimmed to 40 of 255.
  def dimmed_wheel(place)
    third, along = (place % 256).divmod(85)
    third, along = 0, 0 if third == 3
    Array.new(3) { |color| [255 - 3 * along, 3 * along, 0][(color - third) % 3] * 40 / 255 }
  end

  # The image of the example, whose project file has each contact under its name here.
  def example(name, contacts)
    project, program = %w[toml sml].map { File.read(File.join(EXAMPLES, name, "#{name}.#{_1}")) }
    built(name, program, toml: changed(name, project, contacts.to_h { |*names| names.map { "\"#{_1}\"" } }))
  end

  # The text of the example's file with each of the changes, all of which it has a place for.
  def changed(name, text, changes)
    changes.reduce(text) { |old, (from, to)| old.include?(from) ? old.sub(from) { to } : abort("#{name} has no #{from}") }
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
check.switches
check.dims
check.follows_the_knob
check.plays
check.lights_a_color
check.runs_a_rainbow
check.burns
check.lights_all_at_once
check.crawls
check.leaves_a_heart
check.dims_an_led
check.hears_claps
check.says_again
check.talks
check.prints
check.tells_the_climate
check.reads_both_numbers
check.hears_the_end_of_a_turn
check.wakes
if ARGV.size == 5
  check.module_itself
  check.forbids
end
exit(check.failures.zero? ? 0 : 1)
