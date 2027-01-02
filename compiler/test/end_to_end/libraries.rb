# frozen_string_literal: true

# libraries.rb SMLMC RUNNERS LIBRARIES EXAMPLES PROGRAMS WORK
#
# The libraries that ship and set outputs, servo, motor, robot and stepper of LIBRARIES, the one of a
# joystick, those of a part on an I2C bus, registers, mpu6050, lsm303agr, compass, keyboard, bme280,
# veml7700, lcd and ds3231, and those on a line of pulses, hcsr04, dht22 and dht11, built and run by
# the runners of RUNNERS (runtime/test/app_runner.c), which print each wave that an output is
# given, the end that it goes to, and what a part is sent, and sound, whose samples they print:
#
#   - the servo and the robot of EXAMPLES follow the knob and the sensor, and the servo is
#     still while nobody turns the knob;
#   - a joystick on two scripted inputs stands where its library's bounds say;
#   - each call of a servo, a motor and a robot sets the waves that its sentence
#     states, of a motor's two the one that goes low first;
#   - a stepper motor's coils have their current in the order of its steps, each for its time,
#     as many steps as the sum of its turns asks for, and none has any once a turn is over or
#     its process has ended;
#   - an output that refuses a wave ends the process at the library's line, and each
#     output goes to the end that its line of the project file states;
#   - every wave that these libraries can ask for is one that each port makes, by
#     the port's own arithmetic;
#   - the programs of PROGRAMS that read and write registers and two motion sensors,
#     which hold each answer to what it should be, return; and a reading of more bytes
#     than a part has room for ends the process at the library's line;
#   - the program of PROGRAMS that turns a board in the earth's magnetic field, and holds
#     each heading to how the board lies, returns;
#   - the programs of PROGRAMS that show pictures on a screen, which hold every dot of the glass
#     to the picture's own and every outcome to what the wires did, return; and a picture that
#     is shown is one window and the bytes of it, each once, and then one question, and a
#     start lights the screen last;
#   - frames, shows and prints on 25 LEDs and on a panel give each LED the color that the
#     program says, and a process that lights the 25 anew shows the next frame;
#   - the program of PROGRAMS that reads a keyboard, which holds each key and failure to
#     what the part did, returns, and all that the library sends is the one byte of the
#     command for characters, some fifty times a second at the most;
#   - the programs of PROGRAMS that measure the air and the light and that set and read a
#     clock return, and the weather, the lamp and the clock of EXAMPLES do what they say;
#   - the program of PROGRAMS that prints on a display of characters returns, and a print
#     leaves the display the times that its maker states;
#   - the program of PROGRAMS that waits for the next key returns, each call that had to wait
#     for the keyboard said one line, and one that never answers is asked again and
#     again, as is one that nobody types on, in the memory of one look;
#   - the program of PROGRAMS that measures distances returns, and each pulse of the
#     library stands behind the pause that the part asks for;
#   - the programs of PROGRAMS that read a sensor's answer on one wire, from replies of their
#     own and from the runners' DHT22 and DHT11, return;
#   - the programs of PROGRAMS that take plain readings return, each call that had to wait
#     said one line, and a sensor that never answers is asked again and again after that;
#   - the samples of each sound of the program of PROGRAMS that plays effects are those that the
#     pitches and lengths make one by one, in whole blocks, none of them late; a play returns
#     when its sound is over and a start at once, or when a long sound has found room; a
#     process that starts waits for the sound of the one before it; and the steps are few;
#   - the program of PROGRAMS that listens says how loud the runners' room is, and waits for
#     each clap in it once;
#   - what the program of PROGRAMS that records was lent is what the loudspeaker is sent, block by
#     block and in time, as long as it was asked for, by either codec, and what it lacks is said;
#     and a recorded block is said to play for as long as the specification has it.
#   - the one with a radio hears what the runners' other board says, each message once, and
#     nothing of what is no message or no text;
#   - the one that hears voices plays each as it was sent, with silence where a block was lost,
#     and no longer and no later than it asked for, whatever a stranger says; and a program to
#     which one speaks by chance finds the same of each voice that it hears.
#
# A seeded fault is a program, or a library copied into the project, with one change,
# which must be found out by the same words.
#
# Prints a line for each failure and exits 1 if there was any.

$LOAD_PATH.unshift(File.expand_path("../../../tools/strata/lib", __dir__))
require "fileutils"
require "open3"
require "strata"
require "timeout"
require_relative "acts"
require_relative "pictures"

# What a run did, by the lines that the runner printed and the build's listing.
# The runner numbers the devices by the names of their FIELDS, in order.
class LibraryActs
  attr_reader :lines

  def initialize(lines, listing, fields)
    @lines = lines
    @listing = listing
    @fields = fields
  end

  # The same acts as the programs of examples are read by.
  def on_the_desk = Acts.new(@lines)

  # The answers of an input, by the number of the operation that reads it.
  def readings(field, operation)
    found(/\A0 \d+ called #{@fields.index(field)} #{operation} = (\d+)\z/).map { |(answer)| answer.to_i }
  end

  # Each wave that an output took: its field, the period and the time that is high.
  def waves
    found(/\A0 \d+ called (\d+) 0 (\d+) (\d+) = 0\z/).map do |output, period, high|
      [@fields[output.to_i], period.to_i, high.to_i]
    end
  end

  # What the four outputs of a stepper motor were set to, each time anew: which coils have a
  # current, from 0, with the clock's last reading before it.
  def coils
    clock = 0
    @lines.each_with_object([]) do |line, patterns|
      clock = $1.to_i if line =~ /\Aclock (\d+)\z/
      next unless line =~ /\A0 \d+ called ([0-3]) 0 ([01]) =\z/

      patterns << [clock, []] if $1 == "0"
      patterns.last[1] << $1.to_i if $2 == "1"
    end
  end

  def refusals = found(/\A0 \d+ called (\d+) 0 \d+ \d+ = 1\z/).size

  # The calls that lend memory.
  def openings = found(/\A0 \d+ opened (\d+)/).size

  # How much further the clock is, in thousandths of a second, at each exchange of a
  # PULSE that a line of pulses takes than at the end of the one before, or, before the
  # first, than at the start.
  def rests_before(pulse)
    clock = 0
    ended = 0
    @lines.filter_map do |line|
      case line
      when /\Aclock (\d+)\z/ then (clock = $1.to_i) && nil
      when /\A0 \d+ (?:closed 0 0 whole|opened 0 0 = declined 2)\z/ then (ended = clock) && nil
      when /\A0 \d+ called 0 1 #{pulse} \d+ = 0\z/ then clock - ended
      end
    end
  end

  # The lines that the process says.
  def said = found(/\A0 \d+ said ((?:\h\h)*)\z/).map { |(hex)| [hex].pack("H*") }

  # The same, each with the clock's last reading before it.
  def timed_words
    clock = 0
    @lines.filter_map do |line|
      clock = $1.to_i if line =~ /\Aclock (\d+)\z/
      [clock, [$1].pack("H*")] if line =~ /\A0 \d+ said ((?:\h\h)*)\z/
    end
  end

  # The bytes of each exchange that went out to a part, as hexadecimal digits.
  def sent(part = 0) = found(/\A0 \d+ closed #{part} 1 sent (\S+)\z/).flatten

  # The same, each with the clock's last reading before it.
  def timed_sent(part = 0)
    clock = 0
    @lines.filter_map do |line|
      clock = $1.to_i if line =~ /\Aclock (\d+)\z/
      [clock, $1] if line =~ /\A0 \d+ closed #{part} 1 sent (\S+)\z/
    end
  end

  # The commands that a color screen was sent by an output that says which bytes are ones:
  # each with the bytes that belong to it, and the clock when it went out.
  def orders
    clock = 0
    is_command = false
    @lines.each_with_object([]) do |line, orders|
      case line
      when /\Aclock (\d+)\z/ then clock = $1.to_i
      when /\A0 \d+ called #{@fields.index("command")} 0 ([01]) =\z/ then is_command = $1 == "0"
      when /\A0 \d+ closed #{@fields.index("bus")} 1 sent (\S+)\z/
        is_command ? orders << [$1, +"", clock] : orders.last[1] << $1.delete("-")
      end
    end
  end

  # Whether a part of another process has exchanges among those of the dots of one picture.
  def turns_between?
    sent = @lines.filter_map do |line|
      case line
      when /\A0 \d+ closed #{@fields.index("bus")} 1 sent (\S+)\z/ then $1.size > 200 ? "dots" : "word"
      when /\A1 \d+ closed 0 1 sent 18\z/ then "turn"
      end
    end
    sent.join(" ").match?(/dots( turn)+ dots/)
  end

  # What the loudspeaker is told of each sound.
  def sounds(device = 0) = on_the_desk.sounds(device)

  # Each recording that a microphone is asked for, its length with the blocks that were taken.
  def recordings(device)
    asked = /\A0 0 called #{device} 2 (\d+) = 0\z/
    @lines.slice_before(asked).filter_map do |first, *behind|
      next unless first =~ asked

      [$1.to_i, behind.filter_map { [$1].pack("H*").bytes if _1 =~ /\A0 0 opened #{device} 3 = lent (\h+)\z/ }]
    end
  end

  # How often a microphone was told to rest.
  def rests(device) = @lines.count("0 0 called #{device} 0 0 = 0")

  # How the process ended, and the end policy that each output went to.
  def ending = found(/\A0 0 (returned|halted|faulted \w+)\z/).flatten
  def ends = found(/\A0 0 left (\d+) (\w+)\z/).to_h { |output, policy| [@fields[output.to_i], policy] }

  # The lines of a library's source that the image has code of.
  def lines_of(library) = @listing.scan(%r{; #{library}/#{library}\.sml:(\d+):}).flatten.map(&:to_i).uniq

  # Every place where a source of a library can end the process, as FILE:LINE.  A
  # run that faulted did so there where it is the only one.
  def stops = @listing.scan(/ FAULT .*; (\S+?:\d+):\d+/).flatten.uniq

  private

  def found(form) = @lines.filter_map { |line| line.match(form)&.captures }
end

class ShippedLibraries
  # A program that never ends is read as far as this, and one that draws on a screen
  # further, which it does not reach.
  LINES = 1000
  SHOWN_LINES = 100_000
  # One beside 25 LEDs, whose rows go on for good: behind where each program here is done.
  LED_LINES = 60_000
  SECONDS = 60

  # The periods of the waves, in nanoseconds.
  SERVO_PERIOD = 20_000_000
  MOTOR_PERIOD = 50_000

  attr_reader :failures

  def initialize(smlmc:, runners:, libraries:, examples:, programs:, work:)
    @smlmc = smlmc
    @runners = runners
    @libraries = libraries
    @examples = examples
    @programs = programs
    @work = work
    @failures = 0
  end

  def a_servo_goes_where_it_is_told
    source = File.join(@programs, "library_servo")
    follows = lambda do |acts|
      angles = acts.readings("knob", 1).map { |reading| reading * 180 / 65_535 }
      acts.waves == (angles + [0, 0, 90, 180, 180]).map { |degrees| pulse(degrees) } && angles.uniq.size > 2
    end
    holds("a servo's pulses", acts_of(source), &follows)
    { "a servo's width made a constant" => ["period, width degrees)", "period, width 90)"],
      "a servo's period halved" => ["val period = 20000000", "val period = 10000000"] }.each do |what, change|
      caught(what, acts_of(source, libraries: { "servo" => [change] }), &follows)
    end
  end

  # Where a knob stands, by the readings that it goes over there again and again.  Three are
  # spans that were measured on a Raspberry Pi Pico W with nobody at the part: a knob's near
  # its end, a joystick's in the middle, and the widest of all, that of a pad on its pull-up.
  # The others are a place a little further on than the middle, and both ends.
  STANDS = [[64_431, 65_535, 64_900, 65_535], [32_151, 33_016, 32_600], [34_500, 33_900, 35_000],
            [61_518, 63_695, 62_600], [0, 1_100, 300], [65_535]].freeze
  LOOKS = 60

  # Within half of the looks at the knob in each place the servo has got there, and for the
  # other half it is still, no more than 3 degrees from any angle that is read.
  def a_servo_follows_its_knob
    source = File.join(@examples, "knob/knob")
    hands = "0:#{STANDS.flat_map { |stand| stand.cycle.first(LOOKS) }.join(",")}"
    follows = lambda do |acts|
      # The program's first look at the knob sets no wave.
      looks = [nil, *acts.waves].each_slice(LOOKS).first(STANDS.size)
      looks.size == STANDS.size && looks.zip(STANDS).all? do |waves, stand|
        angles = stand.map { |reading| reading * 180 / 65_535 }
        near = (angles.max - 3..angles.min + 3).map { |degrees| pulse(degrees) }
        rest = waves.drop(LOOKS / 2).uniq
        rest.size == 1 && near.include?(rest.first)
      end
    end
    holds("the servo of knob", acts_of(source, hands:, lines: SHOWN_LINES / 20), &follows)
    step = "Int.quot (angle (Analog.read knob) - last, 4)"
    { "a servo that is turned to each reading" => [step, "(angle (Analog.read knob) - last)"],
      "a servo that goes half of the way" => [step, step.sub("4", "2")],
      "a step that is rounded down" => [step, "(angle (Analog.read knob) - last) div 4"],
      "a servo that stays" => [step, "0"] }.each do |what, change|
      caught(what, acts_of(source, program: [change], hands:, lines: SHOWN_LINES / 20), &follows)
    end
  end

  # What the library says of a stick, by the reading of one of its contacts: the middle with
  # all that counts as it, both sides of each bound, and the ends.
  PUSHES = { 32_768 => 0, 0 => -100, 1_880 => -100, 1_881 => -99, 20_000 => -19, 24_155 => -1, 24_156 => 0,
             24_268 => 0, 41_268 => 0, 41_380 => 0, 41_381 => 1, 45_536 => 19, 63_655 => 99, 63_656 => 100,
             65_535 => 100 }.freeze

  # The two contacts go over the same readings, one forward and the other back, so that no look
  # but the one in the middle finds the same on both.
  def a_joystick_is_read
    source = File.join(@programs, "library_joystick")
    hands = [PUSHES.keys, PUSHES.keys.reverse].each_with_index.map { |readings, place| "#{place}:#{readings.join(",")}" }.join("/")
    says = lambda do |acts|
      ways = PUSHES.values.zip(PUSHES.values.reverse).map { |pushes| pushes.join(" ").tr("-", "~") }
      acts.said == ways && acts.ending == ["returned"]
    end
    holds("a joystick's ways", acts_of(source, hands:), &says)
    { "the two axes exchanged" => ["fun read (x, y) =", "fun read (y, x) ="],
      "a stick without a middle" => ["val rest = 8500", "val rest = 0"],
      "a way that stops short of its end" => ["val step = 225 ", "val step = 325 "],
      "both ways made one" => ["if away < 0 then ~part else part", "part"] }.each do |what, change|
      caught(what, acts_of(source, hands:, libraries: { "joystick" => [change] }), &says)
    end
  end

  def a_robot_follows_its_eye
    source = File.join(@examples, "robot/robot")
    follows = lambda do |acts|
      looks = acts.readings("eye", 0)
      wanted = looks.flat_map { |high| side("left", 100 * high) + side("right", 100 * high) }
      begins_with(acts.waves, wanted, all_but: 4) && looks.uniq.size == 2
    end
    holds("the robot's eye", acts_of(source), &follows)
    turned = [["if Pin.read eye", "if not (Pin.read eye)"]]
    caught("the eye's level turned", acts_of(source, program: turned), &follows)
  end

  def a_motor_is_set
    source = File.join(@programs, "library_motor")
    wanted = [50, -50, 25, 0, -1, 100, -100, 0].flat_map { |percent| motor("forward", "back", percent) }
    set = ->(acts) { acts.waves == wanted && acts.ending == ["returned"] }
    holds("a motor's waves", acts_of(source), &set)
    { "the two calls in the other order" =>
        ["(wave (forward, 0); wave (back, ~held))", "(wave (back, ~held); wave (forward, 0))"],
      "a motor's period doubled" => ["(output, period, ", "(output, 2 * period, "] }.each do |what, change|
      caught(what, acts_of(source, libraries: { "motor" => [change] }), &set)
    end
  end

  def a_robot_goes_each_way
    source = File.join(@programs, "library_robot")
    ways = [[100, 100], [-100, 100], [-100, -100], [100, -100], [100, 60], [0, 0]]
    wanted = ways.flat_map { |left, right| side("left", left) + side("right", right) }
    set = ->(acts) { acts.waves == wanted && acts.ending == ["returned"] }
    holds("a robot's waves", acts_of(source), &set)
    turned = [["fun left robot = drive (robot, ~100, 100)", "fun left robot = drive (robot, 100, ~100)"]]
    caught("left made right", acts_of(source, libraries: { "robot" => turned }), &set)
  end

  # Each fault gives another order of steps, another number of them, or another time.
  def a_stepper_goes_step_by_step
    source = File.join(@programs, "library_stepper")
    wanted = coils_of([90, -90, 1, -2, 1, -1, 2, 0, -7, 7] + [6] * 60)
    turned = lambda do |acts|
      acts.coils.map(&:last) == wanted && paced?(acts.coils) && acts.ending == ["returned"] && all_low?(acts)
    end
    holds("a stepper motor's coils", acts_of(source, lines: SHOWN_LINES), &turned)
    { "a step left out" => ["3 => set (wires, false, true,  true,  false)", "3 => ()"],
      "two coils exchanged" => ["Pin.set (in2, b); Pin.set (in3, c)", "Pin.set (in3, b); Pin.set (in2, c)"],
      "what a turn leaves over dropped" => ["over := sum mod inOneHalfStep", "over := inOneHalfStep div 2"],
      "the gears that shops print" => ["32 * 22 * 26 * 31", "64 * 9 * 11 * 9 * 10"],
      "a turn cut off, not rounded" => ["ref (inOneHalfStep div 2)", "ref 0"],
      "the coils of the last step left on" => ["= set (wires, false, false, false, false)", "= ()"],
      "a step that is too short" => ["fromMilliseconds 2", "fromMilliseconds 1"] }.each do |what, change|
      caught("#{what}, of a stepper motor", acts_of(source, libraries: { "stepper" => [change] }, lines: SHOWN_LINES), &turned)
    end
  end

  # The process stops at the third step, or the returns of another one end the program.
  def a_stepper_has_no_current_behind_its_end
    fault = ["Process.sleep pace;", "if !step = 3 then General.unreachable () else Process.sleep pace;"]
    { "library_stepper" => ["faulted unreachable", { "stepper" => [fault] }],
      "library_stepper_stopped" => ["halted", {}] }.each do |name, (ending, libraries)|
      source = File.join(@programs, name)
      let_go = ->(acts) { acts.ending == [ending] && acts.coils.last.last.any? && all_low?(acts) }
      holds("a stepper motor that is #{ending}", acts_of(source, libraries:), &let_go)
      held = [['in2 = { at = "D4", end = "low" }', 'in2 = { at = "D4", end = "hold" }']]
      caught("another end of a coil that is #{ending}", acts_of(source, project: held, libraries:), &let_go)
    end
  end

  # In a copy whose waves are too short to be made.
  def a_refusal_ends_the_process
    { "servo" => ["val period = 20000000", "val period = 999"],
      "motor" => ["val period = 50000 ", "val period = 900 "] }.each do |name, too_short|
      source = File.join(@programs, "library_#{name}")
      stops_at_its_end = lambda do |acts|
        stopped_by_a_refusal(acts, "#{name}/#{name}.sml:#{line_of(name, "General.unreachable ()")}") &&
          acts.ends.size == outputs_of(source) && acts.ends.values.uniq == ["low"]
      end
      refused = { name => [too_short] }
      holds("a wave of #{name} is refused", acts_of(source, libraries: refused), &stops_at_its_end)
      dropped = { name => [too_short, ["General.unreachable ()", "()"]] }
      caught("a refusal of #{name} dropped", acts_of(source, libraries: dropped), &stops_at_its_end)
      held = [['end = "low"', 'end = "hold"']]
      caught("another end of #{name}'s outputs", acts_of(source, project: held, libraries: refused), &stops_at_its_end)
    end
  end

  def every_port_makes_the_waves
    source = File.join(@programs, "library_waves")
    wanted = (0..180).map { |degrees| pulse(degrees) } +
             (-100..100).flat_map { |percent| motor("forward", "back", percent) }
    made = ->(acts) { acts.waves == wanted && acts.ending == ["returned"] }
    runners = Dir.glob(File.join(@runners, "app_runner_waves_*")).select { File.file?(_1) && File.executable?(_1) }
    wrong("the ports' waves", "no runner of a port") if runners.empty?
    runners.each do |runner|
      port = File.basename(runner).delete_prefix("app_runner_waves_")
      holds("the waves on #{port}", acts_of(source, runner:), &made)
      # A pulse of the servo's that is less than one count of a period so long.
      short = { "servo" => [["val least = 500000", "val least = 3"]] }
      caught("a wave that #{port} does not make", acts_of(source, runner:, libraries: short), &made)
    end
  end

  # Each fault leaves an answer that the program finds wrong, or a wait without end.
  def registers_are_read_and_written
    source = File.join(@programs, "library_registers")
    returns = ->(acts) { acts.ending == ["returned"] }
    holds("the registers of a part", acts_of(source), &returns)
    { "a count on the wait" => ["Err I2c.Answer.Empty => (pause (); finish (part, take))", "Err I2c.Answer.Empty => Err Bus"],
      "an outcome that stays" => ["ignore (I2c.answer (part, fn _ => ()))", "()"],
      "a busy bus given up" => ["; begin (part, count, send) )", "; Err Bus )"],
      "a part that is not there taken for a bus that failed" => ["NoAnswer => Err NoAnswer", "NoAnswer => Err Bus"],
      "a reply that is not understood taken for no answer" => ["Err Unexpected", "Err NoAnswer"] }.each do |what, change|
      caught(what, acts_of(source, libraries: { "registers" => [change] }), &returns)
    end
    first_gone = [["; received (inbox, 1)", "; ignore (Process.receive inbox); received (inbox, 1)"]]
    caught("the first message gone", acts_of(source, program: first_gone), &returns)
  end

  def a_motion_sensor_is_read
    source = File.join(@programs, "library_mpu6050")
    returns = ->(acts) { acts.ending == ["returned"] }
    holds("a motion sensor", acts_of(source), &returns)
    { "the bytes of an axis exchanged" => ["x:i16be", "x:i16le"],
      "a sensor left asleep" => ["val* () = Registers.write (part, power, awake)", "val () = ()"],
      "the range that an earlier program chose" => ["val* () = Registers.write (part, power, reset)", "val () = ()"],
      "any part taken for the sensor" => ["| _ => false", "| _ => true"],
      "a relative refused" => ["0wx74 => true", "0wx74 => false"],
      "a reading cut off, not rounded" => ["then ~half else half", "then 0 else 0"],
      "a half rounded up at both signs" => ["then ~half else half", "then half else half"],
      "no pause behind the reset" => ["power, reset)\n      val () = settle ()", "power, reset)"],
      "no pause behind the waking" => ["power, awake)\n      val () = settle ()", "power, awake)"],
      "the zeros of a sleeping sensor taken for a reading" => ["if byte = awake then SOME () else NONE", "SOME ()"],
      "no zeros taken for a reading" => ["if byte = awake then SOME () else NONE", "NONE"],
      "the scale of another range" => ["countsInOneG = 16384", "countsInOneG = 8192"] }.each do |what, change|
      caught(what, acts_of(source, libraries: { "mpu6050" => [change] }), &returns)
    end
  end

  # Each reading starts the sensor, and a call that has to wait says what to look at, once.
  def a_motion_is_read_plainly
    source = File.join(@programs, "library_mpu6050_plain")
    lines = ["no motion sensor answers: look at its four wires, then at its address",
             "the motion sensor's wires fail: one is loose or touches another",
             "the part that answers is no known motion sensor: look at the name on its chip, and at its VCC wire"]
    returns = ->(acts) { acts.ending == ["returned"] && acts.said == lines }
    holds("a plain reading of motion", acts_of(source), &returns)
    { "a reading without a start" => { "mpu6050" => [["val* started = start sensor in", "val started = Started sensor in"]] },
      "a line at each try" => { "registers" => [["; ask true )", "; ask said )"]] },
      "no pause between two tries" => { "registers" => [["Process.sleep (Time.fromSeconds 1)", "()"]] },
      "a pause of two seconds" =>
        { "registers" => [["Process.sleep (Time.fromSeconds 1)", "Process.sleep (Time.fromSeconds 2)"]] } }.each do |what, libraries|
      caught("#{what}, of a plain motion", acts_of(source, libraries:), &returns)
    end
    gone = [["1:u8, 1:u8, 0:u8, 0:u8, 0:u8, 1:u8, 0:u8", "1:u8"]]
    holds("a motion sensor that never answers", acts_of(source, program: gone)) do |acts|
      acts.ending.empty? && acts.said == lines.first(1) && acts.openings > 30
    end
  end

  def the_motion_of_a_microbit_is_read
    source = File.join(@programs, "library_lsm303agr")
    returns = ->(acts) { acts.ending == ["returned"] }
    holds("a micro:bit's motion sensor", acts_of(source), &returns)
    { "two axes exchanged" => ["x:i16le, y:i16le", "y:i16le, x:i16le"],
      "an axis turned round" => ["y = axis y", "y = ~ (axis y)"],
      "the bytes of an axis exchanged" => ["x:i16le", "x:i16be"],
      "the scale of another range" => ["countsInOneG = 16384", "countsInOneG = 8192"],
      "a coarser number than there is" => ["0wx77000088", "0wx77000080"],
      "a filter that takes the earth's pull" => ["0wx77000088", "0wx77080088"],
      "a queue that an earlier program chose" => ["measuring:u32be, 0:u8>>", "measuring:u32be>>"],
      "settings that nobody looks at" => ["^measuring:u32be", "_:u32be"],
      "any part taken for the sensor" => ["<<0x33:u8>>", "<<_:u8>>"],
      "a reading cut off, not rounded" => ["then ~half else half", "then 0 else 0"],
      "a half rounded up at both signs" => ["then ~half else half", "then half else half"],
      "an old number kept" => ["pulls, 6, fn", "pulls, 1, fn"],
      "a slower pace at rest left on" => ["val* () = Registers.write (part, restsBelow, 0w0)", "val () = ()"],
      "no pause behind the settings" => ["val () = settle ()", "val () = ()"] }.each do |what, change|
      caught("#{what}, of a micro:bit", acts_of(source, libraries: { "lsm303agr" => [change] }), &returns)
    end
    lines = ["no LSM303AGR answers: look at its address; a micro:bit may have another motion sensor",
             "the wires of the LSM303AGR fail: one is loose or touches another",
             "the part that answers is no LSM303AGR, or loses its power: look at its name and its wires"]
    holds("a plain reading of a micro:bit's motion", acts_of("#{source}_plain")) do |acts|
      acts.ending == ["returned"] && acts.said == lines
    end
  end

  # Each fault gives a heading that is wrong, or none or one where the other belongs, or other lines.
  def a_compass_points_north
    source = File.join(@programs, "library_compass")
    gone = "no LSM303AGR answers: look at its address; a micro:bit may have another motion sensor"
    torn = "the wires of the LSM303AGR fail: one is loose or touches another"
    other = "the part that answers is no LSM303AGR, or loses its power: look at its name and its wires"
    points = ->(acts) { acts.ending == ["returned"] && acts.said == [gone, torn, other, gone, torn, other, gone, other] }
    holds("a compass", acts_of(source, lines: SHOWN_LINES), &points)
    { "the board's own field left in" => ["val earths = minus (field, own)", "val earths = field"],
      "a needle that is mirrored" => ["z * pullX - x * pullZ", "x * pullZ - z * pullX"],
      "a needle that points south" => ["- Int.toLarge y * strength", "+ Int.toLarge y * strength"],
      "an axis of the field that counts the other way" => ["I16.toInt x,", "~ (I16.toInt x),"],
      "a board that is taken for a flat one" => ["val* {x, y, z} = Lsm303agr.read sensor", "val* _ = Lsm303agr.read sensor\n      val (x, y, z) = (0, 0, ~1000)"],
      "the bytes of an axis exchanged" => ["y:i16le", "y:i16be"],
      "no turn asked for" => ["small = enough andalso isWide x andalso isWide y andalso isWide z", "true"],
      "a turn on the table that is enough" => ["small = enough andalso isWide x andalso isWide y andalso isWide z", "small = enough"],
      "a guess that stays" => ["own = plus (own, move)", "own = own"],
      "a magnet that leaves the guess trusted" => ["if isSmall then (least, most) else (field, field)", "(least, most)"],
      "a board that is shaken" => ["not isAtRest orelse", ""],
      "a top edge that points anywhere" => ["val weakest : i64 = 40", "val weakest : i64 = 0"],
      "a sensor that is not started again" => ["; started := NONE", "; ()"],
      "a line at each failure" => ["isSaid := true", "isSaid := false"],
      "a failure after another that nobody is told" => ["isSaid := false;", ""],
      "settings that nobody looks at" => ["^measuring:u24be", "_:u24be"],
      "a field that is measured once" => ["0wx8C0310", "0wx8D0310"],
      "any part taken for the sensor of the field" => ["<<0x40:u8>>", "<<_:u8>>"] }.each do |what, change|
      caught("#{what}, of a compass", acts_of(source, libraries: { "compass" => [change] }, lines: SHOWN_LINES), &points)
    end
  end

  # Each fault leaves a dot, an answer or a count of bytes that is found wrong.
  def pictures_are_shown
    source = File.join(@programs, "library_screen")
    shown = ->(acts) { acts.ending == ["returned"] && one_pass?(acts) }
    holds("pictures", acts_of(source, lines: SHOWN_LINES), &shown)
    { "a second part one column early" => ["seam = seam, left = left", "seam = seam - 1, left = left"],
      "a row of eight that each exchange begins anew" => ["val x = sent mod columns", "val x = 0"],
      "a text lit by another rule than a box" => ["= U32.andb (color, 0wx808080) <> 0w0", "= color = white"],
      "the lower of two parts in one byte dropped" => ["U8.orb (byteAt (upper, x, y), byteAt (lower, x, y - seam))", "byteAt (upper, x, y)"],
      "the lower dots of a text between rows dropped" => ["U8.shiftLeft (byte (y div 8 + 1), 0w8 - shift)", "0w0"],
      "a box that fills the byte that it ends in" => ["if y > height - 8 then", "if y > height then"],
      "a box that fills the byte that it begins in" => ["if y < 0 then U8.shiftLeft", "if y > 8 then U8.shiftLeft"],
      "a paper that is lit left dark" => ["if isLit paper then U8.xorb", "if false then U8.xorb"],
      "a paper that is lit beyond its picture" => ["U8.xorb (all, inked)", "U8.xorb (0wxFF, inked)"],
      "a text put as it lies in two lit colors" => ["if isLit ink andalso not (isLit paper) then put", "if isLit ink then put"],
      "a text that says white of its ink" => ["= white then ink else paper", "= white then white else paper"],
      "a text in two colors that takes no others" => ["val ink = taken oldInk and paper = taken oldPaper", "val ink = oldInk and paper = oldPaper"],
      "a box that keeps white in two colors" => ["height = height, color = taken color", "height = height, color = color"],
      "a rectangle that is cleared first" =>
        ["                val* () =\n                  drawPart (device, picture,", "                val* () = drawPart (device, box (oledWidth, oledHeight, black), NONE, 0, 0, columns, rows div 8, Int.max (0, x), Int.max (0, y) div 8)\n                val* () =\n                  drawPart (device, picture,"],
      "a picture that is moved to a row" => ["if y mod 8 <> 0 orelse", "if"],
      "a height that is not looked at" => [" orelse heightOf picture mod 8 <> 0", ""],
      "rows of eight asked for on the glass alone" => ["then Err RowsOfEight\n    else", "then (if x >= 128 then Ok () else Err RowsOfEight)\n    else"],
      "the last neighbors joined first" => ["| pairs ([], done) = List.rev done", "| pairs ([], done) = done"],
      "a dot lit by its green alone" => ["0wx808080", "0wx008000"],
      "the last character of a run lacked" => ["andalso code <= last end", "andalso code < last end"],
      "a field that adds nothing" => ["else pair (box (missing, heightOf picture, black), picture)", "else picture"],
      "an empty text of no height" => ["if allFollow 0 then cells (first, bytes)", "if length = 0 then beside [] else if allFollow 0 then cells (first, bytes)"],
      "a text read byte by byte" => ["if goesOn (bytes, i) then startOf", "if false then startOf"],
      "a character that is lacked left blank" => ["fun among (0, _) = box", "fun among (0, _) = 0"],
      "a width added to a place" => ["if place >= glass orelse place <= ~length", "if place + length <= 0 orelse place >= glass"],
      "columns that are drawn beside the glass" => ["Int.min (glass - place, length)", "length"],
      "the first columns shown of a picture that begins before the glass" => ["then (~place, Int.min", "then (0, Int.min"],
      "the shorter neighbor not continued" => ["pair (asHigh (left, height),", "pair (left,"],
      "a cut that keeps the wrong side" => ["part (width, ~missing, picture)", "part (width, 0, picture)"],
      "the next character begun where this one was" => ["cells (place + 1, 0, count - now)", "cells (place + 1, within, count - now)"],
      "a run that goes on past a seam" => ["else if x + count <= seam then", "else if x < seam then"] }.each do |what, change|
      caught("#{what}, on a glass", acts_of(source, libraries: { "screen" => [change] }, lines: SHOWN_LINES), &shown)
    end
  end

  # Rows that are no rectangle of 0 and 1 are a fault, which stops the build of a program
  # that has them at its top.
  def a_picture_is_a_rectangle
    source = File.join(@programs, "library_screen")
    top = "val black = Color.rgb (0, 0, 0)\n"
    { "rows of two lengths" => '["01", "0"]', "another character" => '["0a"]' }.each do |what, rows|
      said = said_of_a_build(source, program: [[top, "#{top}val wrong = Screen.picture #{rows}\n"]])
      wrong(what, said) unless said.include?("fault Unreachable at screen/screen.sml:#{line_of("screen", "if List.all fits rows")}:")
    end
  end

  # Each fault leaves a dot that is found wrong, or bytes that no picture has.
  def lines_are_drawn
    source = File.join(@programs, "library_lines")
    drawn = ->(acts) { acts.ending == ["returned"] }
    holds("lines", acts_of(source, lines: SHOWN_LINES), &drawn)
    { "a line without its last point" => ["Int.min (most - 1, to) + 1 - first", "Int.min (most - 1, to - 1) + 1 - first"],
      "a line back without its last point" => ["first + 1 - Int.max (0, to)", "first - Int.max (0, to)"],
      "a path without its first point" => ["((x, y), light (x, y, lit)) rest", "((x, y), lit) rest"],
      "a point outside that lights the next row of eight" => ["orelse x >= width orelse y >= height then (passed", "orelse y >= height then (passed"],
      "a point outside that lights the row of eight above" => ["if x < 0 orelse y < 0 orelse x >= width orelse y >= height then (passed", "if y < 0 orelse x >= width orelse y >= height then (passed"],
      "a line back that leans the other way" => ["val rise = if to < from then ~rise else rise", "val rise = rise"],
      "the dot before the line in the place of the nearest" => ["* rise + long div 2) div long", "* rise) div long"],
      "a steep line that has gaps" => ["if Int.abs right >= Int.abs down then along", "if right <> 0 then along"],
      "a dot that puts out those of its byte" => ["(spot, U8.orb (byte, bit)) :: rest", "(spot, bit) :: rest"],
      "black that is a byte too long" => ["dark (stop - spot - 1, Bytes.fromList run :: parts)", "dark (stop - spot, Bytes.fromList run :: parts)"] }.each do |what, change|
      caught("#{what}, of lines", acts_of(source, libraries: { "screen" => [change] }, lines: SHOWN_LINES), acted: / faulted (unreachable|bounds)\z/, &drawn)
    end
    # Bytes out of their order, which the ship at the program's top has too.
    { "a byte that is sought ahead alone" => ["else lighted (place, bit, rest, lit :: coming)", "else ((place, bit) :: passed, coming)"],
      "a byte that is sought back alone" => ["else lighted (place, bit, lit :: passed, rest)", "else ((place, bit) :: passed, coming)"] }.each do |what, change|
      said = said_of_a_build(source, libraries: { "screen" => [change] })
      wrong("#{what}, of lines", said.empty? ? "it is built" : said) unless said.include?("fault Bounds at screen/screen.sml")
    end
  end

  SHIP = "Screen.lines (9, 16, [[(4, 0), (7, 8), (4, 6), (1, 8), (4, 0)]])"
  TYPED_SHIP = "Screen.picture [#{%w[000010000 000010000 000101000 000101000 000100100 001000100 001010100 011101110 010000010].fill("0" * 9, 9, 7).map(&:inspect).join(", ")}]"

  # A ship that is a top-level value is its bytes in the image, as one that is typed is, and
  # nothing of what makes lines.
  def lines_are_made_by_the_build
    source = File.join(__dir__, "screens/ship")
    wrong("a ship at the top", "its image is not that of a typed one") if image_of(source) != image_of(source, program: [[SHIP, TYPED_SHIP]])
    said = said_of_a_build(source, libraries: { "screen" => [["    in\n      dotted (width, height, filled (", "    in\n      ignore (Array.array (1, 0));\n      dotted (width, height, filled ("]] })
    wrong("a maker with an array", said.empty? ? "it is built" : said) unless said.include?("creating an array")
  end

  # The most bytes that a program with a picture of lines, made when it runs, is larger than
  # with a box.
  BYTES_FOR_LINES = 1_600

  # What makes lines is in the image of a program that asks for it alone, whatever else of the
  # library the program names.
  def a_program_without_lines_pays_nothing
    text = File.read(library("screen"))
    maker = text[/^  \(\* The dots of lines\.\n.*?(?=^  \(\* Drawing for a chip that takes a dot in two bytes)/m]
    named = text[/^  val lines : .*\n/]
    without = [maker, named].map { [_1, "\n" * _1.count("\n")] }
    asked = [["picture, NONE)\n\n  (* Makes a rectangle", "if x = 4711 then lines (1, 1, []) else picture, NONE)\n\n  (* Makes a rectangle"]]
    { "screens/ball" => __dir__, "screens/hello_color" => __dir__, "screen/screen" => @examples, "library_screens" => @programs }.each do |name, place|
      source = File.join(place, name)
      wrong(name, "its image has something of lines") if image_of(source, libraries: { "screen" => [] }) != image_of(source, libraries: { "screen" => without })
    end
    source = File.join(@programs, "library_screens")
    wrong("a show that asks for lines", "it is not found out") if image_of(source, libraries: { "screen" => asked }) == image_of(source, libraries: { "screen" => without })

    source = File.join(__dir__, "screens/ship")
    made = ->(ship, **changes) { image_of(source, program: [["val ship = #{SHIP}", "fun ship () = #{ship}"], ["0, ship)", "0, ship ())"]], **changes).bytesize }
    box = made.("Screen.box (9, 16, 0wxFFFFFF)")
    size = made.(SHIP) - box
    wrong("a picture of lines", "it takes #{size} bytes, where #{BYTES_FOR_LINES} are the most") unless size.between?(BYTES_FOR_LINES * 9 / 10, BYTES_FOR_LINES)
    fonts = [["      dotted (width, height, filled (width * rowsOfEight height, List.revAppend (coming, passed), [], []))",
              "      beside [dotted (width, height, filled (width * rowsOfEight height, List.revAppend (coming, passed), [], [])), text (small, \"\")]"]]
    wrong("lines that carry a font", "it is not found out") if made.(SHIP, libraries: { "screen" => fonts }) - box <= BYTES_FOR_LINES
  end

  # So many exchanges, and so many bytes behind the first of each that say what they are:
  # a window, the dots, and one question, which has none.
  PICTURES = {
    "Screen.box (128, 64, white)" => [36, 1024],
    'Screen.left (128, Screen.text (Screen.large, "22.6 \u00B0C"))' => [19, 512],
    'Screen.right (64, Screen.text (Screen.medium, "22.6 \u00B0C"))' => [7, 128],
    "Screen.above [Screen.right (128, Screen.beside (List.tabulate (64, fn i => Screen.box (2, 40, white)))), Screen.box (128, 8, black)]" => [27, 768],
  }.freeze

  def a_picture_is_its_exchanges
    source = File.join(@programs, "library_screen")
    PICTURES.each do |picture, (exchanges, bytes)|
      program = [["meanings ()\n", "ignore (Screen.show (screen, 0, 0, #{picture})); ignore (Process.receive inbox)\n"], ["part : I2c.device}, _)", "part : I2c.device}, inbox : unit Process.mailbox)"]]
      sent = acts_of(source, program:).sent.drop_while { _1 != "00" }.drop(1)
      dots = sent.grep(/\A40/).sum { _1.size / 2 - 1 }
      wrong(picture, "#{sent.size} exchanges with #{dots} bytes") unless [sent.size, dots] == [exchanges, bytes]
    end
  end

  def a_screen_comes_back
    source = File.join(@programs, "library_screen_wires")
    back = ->(acts) { acts.ending == ["returned"] && lit_last?(acts) }
    holds("a screen's wires", acts_of(source, lines: SHOWN_LINES), &back)
    { "a screen that is lit during its start" => ["0xAE:u8", "0xE3:u8"],
      "the rows that an earlier program cut" => ["0xA8:u8, 0x3F:u8", "0xE3:u8, 0xE3:u8"],
      "the picture moved by an earlier program" => ["0xD3:u8, 0x00:u8", "0xE3:u8, 0xE3:u8"],
      "another first row" => ["      0x40:u8,\n", "      0xE3:u8,\n"],
      "a screen lit without its settings" => ["<<howShown:bytes, 0xAF:u8>>", "<<0xAF:u8>>"],
      "no voltage for the LEDs" => ["0x8D:u8, 0x14:u8", "0x8D:u8, 0x10:u8"],
      "bytes that go down" => ["0x20:u8, 0x00:u8", "0x20:u8, 0x01:u8"],
      "left and right exchanged" => ["0xA1:u8", "0xA0:u8"],
      "upside down" => ["0xC8:u8", "0xC0:u8"],
      "the rows of another panel" => ["0xDA:u8, 0x12:u8", "0xDA:u8, 0x02:u8"],
      "no brightness" => ["0x81:u8, 0xCF:u8", "0x81:u8, 0x00:u8"],
      "a value that the chip does not have" => ["0xDB:u8, 0x20:u8", "0xDB:u8, 0x40:u8"],
      "every dot lit" => ["0xA4:u8", "0xE3:u8"],
      "dark dots lit" => ["0xA6:u8", "0xE3:u8"],
      "a picture that scrolls on" => ["0x2E:u8", "0xE3:u8"],
      "a byte less for a command that was cut" => ["      0xE3:u8, 0xE3:u8,", "      0xE3:u8,"],
      "settings that failed passed over" => ["val* () = command (device, settings)", "val _ = command (device, settings)"],
      "the noise of the memory" => ["val* () = drawPart (device, box (oledWidth, oledHeight, black), NONE, 0, 0, oledWidth, oledHeight div 8, 0, 0)", "val () = ()"],
      "a start that asks nothing back" => ["lit)\n    in\n      isLitUp device", "lit)\n    in\n      Ok ()"],
      "a show that asks nothing back" => ["              in\n                isLitUp device", "              in\n                Ok ()"],
      "a dark screen taken for a lit one" => ["0wx40) = 0w0", "0wx40) <> 0w0"],
      "dots that failed passed over" => ["val* () =\n              region r limit 128", "val _ =\n              region r limit 128"],
      "a part that is not there taken for a bus that failed" => ["NoAnswer => Err NoAnswer", "NoAnswer => Err Bus"],
      "an outcome that stays" => ["ignore (I2c.answer (device, fn _ => ()))", "()"],
      "no end yet taken for a failure" => ["Err I2c.Answer.Empty => (pause (); finish (device, take))", "Err I2c.Answer.Empty => Err Bus"],
      "more bytes than there is room for" => ["val roomBytes = 31", "val roomBytes = 32"] }.each do |what, change|
      caught("#{what}, on a screen's wires", acts_of(source, libraries: { "screen" => [change] }, lines: SHOWN_LINES), &back)
    end
  end

  # The pictures that library_color_screen shows on a glass, those of its starts among them.
  WINDOWS = 53

  # Each fault leaves a dot, an answer, a count of bytes or a wait that is found wrong.
  def colors_are_shown
    source = File.join(@programs, "library_color_screen")
    shown = ->(acts) { acts.ending == ["returned"] && one_window_each?(acts) && rested?(acts) }
    holds("pictures in color", acts_of(source, lines: SHOWN_LINES), &shown)
    { "a second part one column early" => ["(seam - x) * (bottom - top)", "(seam - x - 1) * (bottom - top)"],
      "a part whose dots are counted past an int" => ["else if seam - x >= count then putDots", "else if false then putDots"],
      "a second part one row late" => ["val stop = if y < seam then seam", "val stop = if y < seam then seam + 1"],
      "each column of a stack begun where the first was" => ["across (x + 1, top, count - now)", "across (x + 1, y, count - now)"],
      "the lower dots of a byte taken for the upper" => ["if y mod 8 < 4 then upper place else lower place", "upper place"],
      "a piece of a text that goes on past four dots" => ["Int.min (4 - within, count)", "Int.min (4, count)"],
      "a text whose top row is dropped" => ["else pieces (column, y, now)", "else pieces (column, y + 1, now)"],
      "a second byte that is the first again" => ["val next = place + wide", "val next = place"],
      "a text drawn in black and white whatever its colors" => ["putDots (room, cells, fours,", "putDots (room, cells, whiteOnBlack,"],
      "two dots of four exchanged" => ["two (bits mod 4) :: two (bits div 4)", "two (bits div 4) :: two (bits mod 4)"],
      "the lowest bit of green dropped" => ["0wx07E0", "0wx07C0"],
      "red where blue is" => ["bits (0w8, 0wxF800)", "bits (0w16, 0wx001F)"],
      "a long run of a color cut short" => ["fill (count - 64)", "fill (count - 65)"],
      "a rectangle that is cleared first" =>
        ["                  , drawDots (devices, picture,", "                  , let val* () = drawDots (devices, box (columns, rows, black), NONE, 0, 0, columns, rows, firstAlong + Int.max (0, x), firstDown + Int.max (0, y)) in drawDots (devices, picture,",
         "firstDown + Int.max (0, y)) )\n        end", "firstDown + Int.max (0, y)) end )\n        end"],
      "the next exchange begun one dot on" => ["val passed = y - top + count", "val passed = y - top + count + 1"],
      "a glass turned the other way" => ["1 => (0wx40, true, true, false)", "1 => (0wx80, true, false, true)"],
      "a glass that begins at the chip's own end" => ["chipWidth - left - width else left", "left else left"],
      "a turned glass whose sides are not exchanged" => ["then (height, width, row, column)", "then (width, height, row, column)"],
      "red and blue as at power on" => ["if blueFirst then", "if false then"],
      "an inverted glass left as it is" => ["if inverted then 0wx21 else 0wx20", "0wx20"],
      "a memory shown before it is black" => ["val* () = draw (screen, 0, 0, box (width, height, black), NONE)", "val* () = tell (devices, 0wx29)\n          val* () = draw (screen, 0, 0, box (width, height, black), NONE)"],
      "no wait before the reset" => ["val () = wait 120\n          val* () = tell (devices, 0wx01)", "val* () = tell (devices, 0wx01)"],
      "a wait of no length behind the reset" => ["val* () = tell (devices, 0wx01)\n          val () = wait 120", "val* () = tell (devices, 0wx01)"],
      "no wait behind the end of sleep" => ["val () = wait 5\n", "\n"] }.each do |what, change|
      caught("#{what}, on a color glass", acts_of(source, libraries: { "screen" => change.each_slice(2) }, lines: SHOWN_LINES), &shown)
    end
  end

  # Of a glass with another turn, or outside the chip's memory, there is no panel.
  def a_glass_lies_in_its_chip
    source = File.join(@programs, "library_color_screen")
    { "turn = 0" => "turn = 4", "left = 5" => "left = 218", "top = 9" => "top = ~1", "width = 23" => "width = 0" }.each do |right, change|
      acts = acts_of(source, program: [["val upright = {width = 23, height = 26, left = 5, top = 9, turn = 0", "val upright = {width = 23, height = 26, left = 5, top = 9, turn = 0".sub(right, change)]])
      wrong(change, "#{acts.ending}, with #{acts.sent.size} exchanges") unless acts.ending == ["faulted unreachable"] && acts.sent.empty?
    end
  end

  # So many exchanges, and so many bytes of dots.
  COLORS = {
    "Screen.text (Screen.medium, \"12345678\")" => [13, 2_048],
    "Screen.text (Screen.large, \"12345678\")" => [37, 8_192],
    "Screen.box (320, 240, black)" => [605, 153_600],
  }.freeze

  def a_color_picture_is_its_exchanges
    source = File.join(@programs, "library_color_screen")
    COLORS.each do |picture, (exchanges, bytes)|
      program = [["  let\n    (* A small glass", "  let val () = ignore (Screen.show (started ({width = 240, height = 320, left = 0, top = 0, turn = 1, inverted = false, blueFirst = false}, devices), 0, 0, #{picture})) val () = ignore (Process.receive inbox)\n    (* A small glass"],
                 ["command : Pin.output}, _) =", "command : Pin.output}, inbox : unit Process.mailbox) ="]]
      acts = acts_of(source, program:, lines: SHOWN_LINES)
      at_the_end = acts.sent.last(exchanges)
      sent = acts.orders.last[1].size / 2
      wrong(picture, "#{at_the_end.first(3)}, #{sent} bytes") unless at_the_end.first == "2a" && at_the_end.count("2a") == 1 && sent == bytes
    end
  end

  # A program has the code of the chip that it names and none of the other's, and that of a
  # print where it prints.
  def a_program_has_its_own_chip
    drawing, coloring, chip, printing = ["fun byteAt (", "fun putBox (", "fun ended bus =", "fun page (width"].map { line_of("screen", _1) }
    { "library_screen" => [[drawing], [coloring, chip, printing]], "library_color_screen" => [[coloring, chip], [drawing, printing]],
      "library_screen_waits" => [[printing], [coloring, chip]] }.each do |name, (own, others)|
      lines = acts_of(File.join(@programs, name), lines: 0).lines_of("screen")
      wrong(name, "own #{own - lines}, others' #{others & lines}") unless own.all? { |first| lines.any? { (first..first + 3).cover?(_1) } } && others.none? { |first| lines.any? { (first..first + 3).cover?(_1) } }
    end
  end

  # What lays things over one another is in the image of a program that asks for it alone, and
  # of a small screen it then has nothing that is for a color chip.
  def a_program_lays_for_its_own_chip
    laying, *coloring = ["fun covering (", "fun putBox (", "fun ended bus =", "fun bitsOf color ="].map { line_of("screen", _1) }
    source = File.join(__dir__, "screens/known_screen")
    { "nothing over another" => [], "one thing over another" => [["knows (Screen.create part, false)", "Screen.frame (screen, [(0, 0, white), (2, 2, white)])"]] }.each do |what, program|
      lines = acts_of(source, program:, libraries: { "screen" => ASKED }, lines: 0).lines_of("screen")
      has = ->(first) { lines.any? { (first..first + 3).cover?(_1) } }
      wrong(what, "it has #{has.(laying) ? "" : "not "}what lays, and lines #{coloring.select(&has)} of a color chip") unless has.(laying) == program.any? && coloring.none?(&has)
    end
  end

  # The texts of the program, each on a glass that had another or had lost its power, and
  # one line for each print that had to wait: 6 that failed on a lit screen, 7 on a dark
  # one, and there 4 and 1 that lost its power once it was lit.
  LATE_PRINTS = 6 + 7 + 4 + 1
  NO_SCREEN = "no screen answers: look at its four wires, then at its address"

  def a_text_is_printed
    source = File.join(@programs, "library_screen_print")
    printed = ->(acts) { acts.ending == ["returned"] && acts.said.size == LATE_PRINTS }
    holds("a printed text", acts_of(source, lines: SHOWN_LINES), &printed)
    { "a text's rectangle alone" => ["left (width, above (lines (0, height div down)))", "above (lines (0, height div down))"],
      "no black under the text" => ["asHigh (left (width, above (lines (0, height div down))), height)", "above (lines (0, 1))"],
      "a full line and its newline two breaks" => ["(if isNewline stop then stop + 1 else stop,", "(if isNewline stop andalso stop - start < 16 then stop + 1 else stop,"],
      "a newline shown" => ["orelse isNewline i then i", "then i"],
      "a line cut inside a character" => ["else if goesOn (bytes, i) then stopOf (i + 1, room)", "else if false then i"],
      "a screen lit at the end of a print" => ["              in\n                isLitUp device", "                val* () = command (device, lit)\n              in\n                isLitUp device"],
      "a dark screen not started" => ["if starts then start", "if starts andalso isSaid then start"],
      "a window that a cut command takes for its values, and one row of eight" => ["0x20:u8, 0x00:u8, 0x21:u8", "0x21:u8"],
      "a dark screen lit without its settings" => ["<<howShown:bytes, 0xAF:u8>>", "<<0xAF:u8>>"] }.each do |what, change|
      caught("#{what}, of a print", acts_of(source, libraries: { "screen" => [change] }, lines: SHOWN_LINES), &printed)
    end
  end

  # Onto a lit screen a print is a page of 36 exchanges, and onto a dark one that page, a
  # start of 38 and the page again.  Where nothing answers it says so once, and tries once
  # a second, from the second time on with a start.
  def a_print_waits_for_its_screen
    source = File.join(@programs, "library_screen_waits")
    waits = lambda do |acts|
      sent = acts.timed_sent
      told = sent.index { |_, bytes| bytes.start_with?("f0") }
      tries = sent.drop(told + 1).map(&:first).first(4)
      starts = sent.each_index.select { |i| sent[i][1].match?(/\A00(?:e3){6}ae/) }
      acts.ending == ["returned"] && [starts, told, sent.size] == [[36, 148, 149, 150], 110 + 36, 110 + 36 + 1 + 3 + 38 + 36] &&
        tries.each_cons(2).map { |one, next_one| next_one - one }.all? { _1.between?(1000, 1010) } &&
        acts.said == [NO_SCREEN]
    end
    holds("a print that waits", acts_of(source), &waits)
    { "a lit screen started" => ["show (screen, 0, 0, whole), false)", "show (screen, 0, 0, whole), true)"],
      "a line at each try" => ["if isSaid then ()", "if false then ()"],
      "a return behind the first failure" => ["; until (true, true) )", ")"],
      "tries without a pause" => ["; Process.sleep (Time.fromSeconds 1)", ""] }.each do |what, change|
      caught("#{what}, in a print that waits", acts_of(source, libraries: { "screen" => [change] }), &waits)
    end

    waits_on = ->(acts) { acts.ending.empty? && acts.timed_sent.last.first > 60_000 && acts.said == [NO_SCREEN] }
    never = [["1:u8, 1:u8, 1:u8, 0:u8", "1:u8"]]
    holds("a screen that never answers", acts_of(source, program: never, lines: 2 * LINES), &waits_on)
    caught("a line at each try, of a screen that never answers",
           acts_of(source, program: never, libraries: { "screen" => [["if isSaid then ()", "if false then ()"]] }, lines: 2 * LINES), &waits_on)
  end

  # Two screens of one color and a color screen in one program.  The color one is reset by
  # the start of the program, by a print before that, and after the failure of its bus.
  def screens_stand_apart
    source = File.join(@programs, "library_screens")
    apart = ->(acts) { acts.ending == ["returned"] && acts.said.size == 1 && acts.orders.count { |word, _| word == "01" } == 3 }
    holds("three screens", acts_of(source, lines: SHOWN_LINES), &apart)
    { "a page of another glass's size" => ["val whole = page (width, height, words)", "val whole = page (128, 64, words)"],
      "a color screen that is not started taken for lit" => ["mark = ref Unknown", "mark = ref Lit"],
      "a page that ends with its lines" => ["asHigh (left (width, above (lines (0, height div down))), height)", "above (lines (0, height div down))"] }.each do |what, change|
      caught("#{what}, of three screens", acts_of(source, libraries: { "screen" => [change] }, lines: SHOWN_LINES), &apart)
    end
  end

  # What only a test asks of the library, which its own copy says: whether a screen is known to
  # be started, and a rectangle of things over one another, which a frame alone chooses.
  ASKED = [["  val width : screen -> int\n",
            "  val width : screen -> int  val isStarted : screen -> bool  " \
            "val lay : screen * int * int * int * int * int * thing list -> (unit, error) result\n"],
           ["  fun width (Screen {width, ...}) = width\n",
            "  fun width (Screen {width, ...}) = width  fun isStarted (Screen {mark, ...}) = case !mark of Unknown => false | _ => true\n"]].freeze

  # The resets of the color screen: one for each start of the program that reaches it, one for
  # the first print and one for each print behind a failure, and none for the others.
  RESETS = 14

  # What the library knows of a screen after each call: whether it was started.  Of each
  # program's prints one meets a bus that fails, and says so.
  def a_screen_is_known
    known = ->(acts) { acts.ending == ["returned"] && acts.said.size == 1 }
    source = File.join(__dir__, "screens/known_screen")
    holds("what is known of a small screen", acts_of(source, libraries: { "screen" => ASKED }, lines: SHOWN_LINES), &known)
    of_both = {
      "a screen that is not started taken for lit" => ["mark = ref Unknown", "mark = ref Lit"],
      "a start that is not kept" => ["    ( mark := Lit\n    ; case begin", "    ( ()\n    ; case begin"],
      "a start that failed taken for a good one" => ["(mark := Unknown; Err error)", "Err error"],
      "a failure that leaves a screen lit" => ["| Err _ => mark := Unknown", "| Err _ => ()"],
    }
    { "a picture that arrived taken for a start" => ["(case known of Unknown => () | _ => mark := Lit)", "mark := Lit"],
      "a picture refused for its place taken for a failure" => ["then Err RowsOfEight\n    else", "then settled (screen, Unknown, Err RowsOfEight)\n    else"] }.merge(of_both).each do |what, change|
      caught("#{what}, of a small screen", acts_of(source, libraries: { "screen" => [*ASKED, change] }, lines: SHOWN_LINES), &known)
    end

    source = File.join(@programs, "library_color_screen_mark")
    resets = ->(acts) { acts.orders.count { |word, _| word == "01" } }
    known = ->(acts) { acts.ending == ["returned"] && acts.said.size == 1 && resets.(acts) == RESETS }
    holds("what is known of a color screen", acts_of(source, lines: SHOWN_LINES), &known)
    { "a start at each print" => ["show (screen, 0, 0, whole), false)", "show (screen, 0, 0, whole), true)"] }.merge(of_both).each do |what, change|
      caught("#{what}, of a color screen", acts_of(source, libraries: { "screen" => [change] }, lines: SHOWN_LINES), &known)
    end
  end

  # What a program's line GLASS stands for: the screen of a chip, with the things by chance.
  def glass_of(chip)
    things, glass = ["laid_things", "#{chip}_glass"].map { File.read(File.join(__dir__, "screens/#{_1}.sml")) }
    ["   GLASS *)\n", " *)\n#{changed(glass, [["   THINGS *)\n", " *)\n#{things}"]])}"]
  end

  # The windows of the color program: a start's, two for each round, one for each list of
  # things that is written out, and at the end one that fails, a start's and one more.
  LAID_WINDOWS = 1 + 2 * 84 + 11 + 3

  # Each fault leaves a dot that is found wrong, or more than one window for a rectangle.  A
  # fault of what one chip alone takes is sought on that one.
  def things_lie_over_one_another
    chips = { "small" => ["laid_screen", ->(acts) { one_pass?(acts) }],
              "color" => ["laid_color_screen", ->(acts) { acts.orders.count { |word, _| word == "2c" } == LAID_WINDOWS }] }
    of_both = {
      "a black dot that covers" => ["if color = black then colorOf (below, i) else color", "color"],
      "an order that is turned round" => ["([], count) layers", "([], count) (List.rev layers)"],
      "a black box that hides what is under it" => ["if color = black then found", "if color = black then [layer]"],
      "a thing that is still there behind its end" => ["Int.min (count, first - place + length)", "count"],
      "a thing that is not seen before its run is over" => ["then (found, Int.min (count, first - place))", "then (found, count)"],
      "a text of any colors taken for a plain one" => ["isTaken ink andalso isTaken paper", "true"],
      "eight dots of one color where another begins" => ["if found = color then next", "if true then next"],
      "a place taken from the farthest one" => ["if place < 0 then later < place + length else later - place < length", "later - place < length"],
      "a rectangle that begins at the glass's corner" => ["covering (layers, isDown, left + x, top + y,", "covering (layers, isDown, x, y,"],
      "one of two plain dots dropped" => ["U8.orb (byte, if isDown", "U8.orb (0w0, if isDown"],
    }
    of_one = {
      "small" => {
        "a box that is higher than it is" => ["(y >= 0 andalso y <= heightOf picture - 8)", "true"],
        "a box in a part of a row that hides all of it" => ["if isDown orelse (down >= 0 andalso down <= height - 8) then [layer]", "if true then [layer]"],
        "a dark color taken for a bright one" => ["color = black orelse isLit color", "true"],
        "a row behind the greatest int" => ["if y > height - 8 then", "if y + 8 > height then"],
        "a dot behind the greatest int" => ["if y >= heightOf picture - i then black else", ""],
        "a first frame of its things alone behind a start" => ["layEach (screen, rowsAtATime screen, stripsOf screen, things)", "update (screen, [], things)"],
        "the second row of eight begun where the first ended" => ["(x mod width, y + x div width * 8)", "(x mod width, y)"],
      },
      "color" => {
        "a second column that is the first again" => ["(x + 1, 0)", "(x, 0)"],
        "the next eight dots that are the first again" => ["y + 8 * i", "y"],
        "a place added to a width" => ["first <= place - length", "first + length <= place"],
        "a color taken for a plain one" => ["color = black orelse color = white", "true"],
        "a row behind the greatest int" => ["if y > height - 8 then", "if y + 8 > height then"],
      },
    }
    chips.each do |chip, (name, one_window)|
      source = File.join(__dir__, "screens", name)
      laid = ->(acts) { acts.ending == ["returned"] && one_window.(acts) }
      holds("things on a #{chip} screen", acts_of(source, program: [glass_of(chip)], libraries: { "screen" => ASKED }, lines: SHOWN_LINES), &laid)
      of_both.merge(of_one.fetch(chip)).each do |what, change|
        caught("#{what}, on a #{chip} screen",
               acts_of(source, program: [glass_of(chip)], libraries: { "screen" => [*ASKED, change] }, lines: SHOWN_LINES), &laid)
      end
    end
  end

  # Each fault leaves a dot that is found wrong, or a frame that never ends.
  def frames_show_their_things
    # Each failure of the bus is said once, and nothing else is, no line that was cut either.
    frames = ->(failures) { ->(acts) { acts.ending == ["returned"] && acts.lines.count { _1.match?(/\A0 \d+ said /) } == failures } }
    of_chips = { "small" => "frames", "color" => "frames_color" }
    of_one = {
      "small" => {
        "a rectangle that is not widened to rows of eight" => ["top = top div rows * rows", "top = top"],
        "a screen that lost its power not started" => ["until (true, isSaid)", "until (false, isSaid)"],
        "a start that leaves the glass known" => ["    ( mark := Lit\n    ; case begin", "    ( (case !mark of Unknown => mark := Lit | _ => ())\n    ; case begin"],
      },
      "color" => {
        "a narrower strip at the right that is left out" => ["(width + stripWidth - 1) div stripWidth", "width div stripWidth"],
      },
    }
    of_frames = {
      "a thing behind one that went taken for the same" => ["changed (olds, things, one :: found)", "changed (olds, things, found)"],
      "a thing that came taken for the same" => ["changed (kept, news, another :: found)", "changed (kept, news, found)"],
      "the place alone where a thing is now" => ["one :: another :: found", "another :: found"],
      "a stack that grows with what changed" => ["else changed (olds, news, one :: another :: found)", "else one :: another :: changed (olds, news, found)"],
      "a last thing that went forgotten" => ["changed (kept, [], found) = List.revAppend (kept, found)", "changed (kept, [], found) = found"],
      "pictures of one size taken for the same" => ["andalso cells 0", ""],
      "a color that is not compared" => ["andalso #color a = #color b", ""],
      "an ink that is not compared" => ["(Inked a, Inked b) => #ink a = #ink b andalso", "(Inked a, Inked b) =>"],
      "a cut that is not compared" => ["(Part a, Part b) => #from a = #from b andalso", "(Part a, Part b) =>"],
      "a right part that is not compared" => [" andalso alike (#right a, #right b)", ""],
      "a lower part that is not compared" => [" andalso alike (#lower a, #lower b)", ""],
      "a cell's height that is not compared" => ["(Cells a, Cells b) =>", "(Cells a, Cells b) => let val b = {width = #width b, height = #height a, dots = #dots b, wide = #wide b, cellBytes = #cellBytes b, first = #first b, codes = #codes b} in", "andalso cells 0\n        end", "andalso cells 0\n        end end"],
      "a font's first character that is not compared" => ["andalso first = #first b andalso", "andalso"],
      "a cut's width that is not compared" => ["#from a = #from b andalso #width a = #width b andalso", "#from a = #from b andalso"],
      "letters that are not compared" => ["andalso Bytes.equal (codes, #codes b) andalso", "andalso"],
    }
    of_mixed = {
      "a first frame of one strip again and again" => ["val left = i * stripWidth", "val left = 0"],
      "a show that failed and leaves the glass known" => ["| Err _ => mark := Unknown", "| Err _ => ()"],
      "a show that leaves the glass known" => ["(case known of Unknown => () | _ => mark := Lit)", "()"],
      "a first frame of its things alone" => ["layEach (screen, rowsAtATime screen, stripsOf screen, things)", "update (screen, [], things)"],
    }
    of_chips.each do |chip, sizes|
      acts = ->(name, **changes) { acts_of(File.join(__dir__, "screens/#{name}"), sizes: File.join(__dir__, "screens/#{sizes}"), program: [glass_of(chip)], lines: SHOWN_LINES, **changes) }
      { "frames" => [of_frames, 0], "mixed_frames" => [of_mixed.merge(of_one[chip]), 8] }.each do |name, (faults, failures)|
        name_of_run = "#{name} on the #{chip} screen"
        holds(name_of_run, acts.(name), &frames.(failures))
        faults.each { |what, change| caught("#{what}, in #{name_of_run}", acts.(name, libraries: { "screen" => change.each_slice(2) }), &frames.(failures)) }
      end
    end
  end

  # Thirty frames behind one another take a second and at most a tenth more, a frame behind a
  # late one waits its whole time, and one behind a print or a clear not at all.
  def frames_keep_their_time
    source = File.join(__dir__, "screens/frame_times")
    in_time = lambda do |acts|
      times = acts.timed_words
      after = ->(word) { times.each_cons(2).find { |_, (_, said)| said == word }.then { |(before, _), (at, _)| at - before } }
      frames = times.select { |_, said| said == "frame" }.map(&:first)
      acts.ending == ["returned"] && frames.size == 30 && (frames.last - times.first.first).between?(1000, 1100) &&
        ["behind a late one", "behind one, the same"].all? { after.(_1).between?(33, 40) } &&
        ["behind a print", "behind a clear"].all? { after.(_1) < 10 }
    end
    holds("the times of frames", acts_of(source, lines: SHOWN_LINES), &in_time)
    due = "      val due = Time.deadline (Time.fromMicroseconds 33334)\n"
    starts = "      val () = persist (screen, attempt, case !mark of Unknown => true | _ => false)\n"
    { "a return counted from the call before" => ["#{starts}#{due}", "#{due}#{starts}"],
      "a frame that waits behind a print" => ["| _ => layEach (screen, rowsAtATime", "| _ => if true then Ok (waitUntil (Time.deadline (Time.fromMicroseconds 33334), 16)) else layEach (screen, rowsAtATime"],
      "a frame that does not wait" => ["Ok (waitUntil (due, 16))", "Ok ()"] }.each do |what, change|
      caught("#{what}, of the times of frames", acts_of(source, libraries: { "screen" => [change] }, lines: SHOWN_LINES), &in_time)
    end
  end

  # A game whose ball falls beside its bat, again and again: each frame sends little, and
  # the ball begins at places by chance.
  def a_ball_is_played
    acts = acts_of(File.join(__dir__, "screens/ball"), lines: 40_000)
    windows = acts.sent(1).grep(/\A00200021/).map { |sent| sent.scan(/\A00200021(..)(..)22(..)(..)\z/).first.map(&:hex) }
    starts = windows.select { |_, _, top, _| top.zero? }.map(&:first).uniq
    small = windows.drop(5).map { |left, right, top, bottom| (right - left + 1) * (bottom - top + 1) }
    wrong("the ball and its bat", "#{acts.ending}, #{windows.size} windows, #{starts.size} places, #{small.max} bytes") unless acts.ending.empty? && acts.said.empty? && windows.first(5) == [[0, 127, 0, 7], *[0, 32, 64, 96].map { [_1, _1 + 31, 0, 7] }] && windows.size > 300 && starts.size > 3 && small.max < 100
  end

  # The first game on a panel of color LEDs, which differs in its sizes, in a color and in the
  # line that makes the screen.
  ON_A_PANEL = [["{oled : I2c.device,", "{panel : ColorLed.strip,"], ["Screen.create oled", "Screen.panel (panel, 64)"],
                ["Screen.box (24, 3, white)", "Screen.box (12, 2, Color.rgb (255, 60, 0))"], ["(place + 3, 104)", "(place + 3, 52)"],
                ["(place, 60, flat)", "(place, 30, flat)"], ["x >= 124", "x >= 60"], ["y < 64", "y < 32"], ["Random.below 63", "Random.below 31"],
                ["right, 52, (60, 0)", "right, 20, (28, 0)"]].freeze
  PANEL_LINE = [['oled = { at = "I2C", address = 0x3C, speed = 400000 }', 'panel = { at = "HUB75", pixels = 2048 }']].freeze

  # Its twentieth picture, as it is kept.  Each frame is one picture, and all but the first are
  # made of few pixels.
  def a_ball_is_played_on_a_panel
    said = lambda do |**changes|
      acts = acts_of(File.join(__dir__, "screens/ball"), program: ON_A_PANEL, project: PANEL_LINE, lines: 12_000, pace: 1, **changes).on_the_desk
      sets = acts.calls(1, 1).size
      shows = acts.calls(1, 2).size
      next "#{shows} pictures of #{sets} pixels" if shows < 25 || sets > 2048 + 120 * shows

      Pictures.against("ball_on_a_panel", acts.panel_pictures(1, width: 64, height: 32)[19])
    rescue Acts::Disorder => disorder
      disorder.message
    end
    said.call&.then { |wrong| wrong("the ball on a panel", wrong) }
    { "a row turned round" => ["y * width + x", "y * width + (width - 1 - x)"],
      "a picture for each rectangle" => ["in layEach (screen, rows, areas, things) end", "val* () = finish (screen, true) in layEach (screen, rows, areas, things) end"],
      "every pixel at each frame" => ["Shows follow => follow things", "Shows follow => (mark := Lit; attempt screen)"],
    }.each do |what, change|
      wrong("the ball on a panel", "#{what} is not found out") unless said.call(libraries: { "screen" => [change] })
    end
  end

  # The pictures that the process of the 25 LEDs is sent, each a number whose highest bit of 25 is
  # the left top LED.
  # A picture is the first of the two messages that the process knows.
  def sent_to_the_scan(acts)
    acts.lines.filter_map { |line| line[/\A0 0 send service \d+ 00(\h{8})\z/, 1] }.map { |hex| format("%025b", [hex].pack("H*").unpack1("L<")) }
  end

  # One for each of the ninety calls but the ten shows beside the LEDs.
  SENT = 80

  # The panel and the 25 LEDs of the program of frames by chance, each with the pictures that
  # it says and those that it was given, one after another.
  def leds_said_and_shown(acts)
    changes = ->(glasses) { glasses.chunk_while { |one, other| one == other }.map(&:first) }
    said = ->(name, lines) { acts.said.filter_map { |words| words[/\A#{name} (\d+)\z/, 1] }.each_slice(lines).map(&:join) }
    colors = [0, 0xFFFFFF, 0x5A1464, 0xC81E5A, 3]
    panel = acts.on_the_desk.panel_pictures(0, width: 16, height: 8).map { |rows| rows.flatten.map { |color| colors.index(color) || "?" }.join }
    grid = acts.on_the_desk.led_pictures(process: 1, columns: 0, rows: 5).map { |rows, _| rows.join }
    { "the panel" => [said.("panel", 2), panel], "the 25 LEDs" => [["0" * 25, *said.("grid", 1)], grid],
      "what the process of the 25 is sent" => [said.("grid", 1), sent_to_the_scan(acts)] }
      .transform_values { |pictures| pictures.map(&changes) }
  end

  # Frames of things by chance, shows, clears, starts and prints, on the panel and on the 25 LEDs.
  # The process that lights the rows never ends, so the run is read as far as the program goes.
  def leds_are_screens
    source = File.join(__dir__, "screens/leds")
    things = ["   THINGS *)\n", " *)\n#{File.read(File.join(__dir__, "screens/laid_things.sml"))}"]
    right = lambda do |acts|
      acts.ending == ["returned"] && sent_to_the_scan(acts).size == SENT && leds_said_and_shown(acts).values.all? { |said, shown| said.size > 20 && said == shown }
    rescue Acts::Disorder
      false
    end
    runs = ->(**changes) { acts_of(source, program: [things], lines: LED_LINES, **changes) }
    holds("frames on LEDs", runs.call, &right)
    { "a row of the 25 LEDs turned round" => ["shiftLeft (0w1, U32.fromInt (y * side + x))", "shiftLeft (0w1, U32.fromInt (y * side + 4 - x))"],
      "a dark color that is lit" => ["if isLit color then U32.orb (!bits, bit)", "if color <> black then U32.orb (!bits, bit)"],
      "a frame that is not handed over" => ["then settled (screen, Lit, handOver ()) else", "then Ok () else"],
      "a picture from its corner though the LEDs begin within it" => ["skipped + right, skippedRows + from", "right, from"],
      "a rectangle at the corner of the LEDs" => ["run (picture, right, from, left + x, top + y, count)", "run (picture, right, from, x, y, count)"],
      "things from the corner of the LEDs" => ["covering (layers, isDown, left + x, top + y,", "covering (layers, isDown, x, y,"],
      "a show beside the LEDs that hands them over" => ["if columns = 0 orelse rows = 0 then Ok ()\n          else\n            ( light", "if false then Ok ()\n          else\n            ( light"],
      "a start that leaves them lit" => ["fun begin screen = draw (screen, 0, 0, box (width, height, black), NONE)", "fun begin (_ : screen) = Ok ()"],
      "a picture that is made anew of none of its changes" => ["if #1 (!handed) = !bits then ()", "if true then ()"],
      "one dot for a whole run" => ["run (picture, right, from + 1, x, y + 1, count - 1)", "run (picture, right, from, x, y + 1, count - 1)"],
    }.each { |what, change| caught("#{what}, of frames on LEDs", runs.call(libraries: { "screen" => [change] }), &right) }
  end

  # A process of Grid.scan that ends a tenth of a second behind each of its starts.
  ENDS = ["if y = side then (answer asked; turn (next, next, [], 0))", "if y = side then (if Time.reached ends then () else turn (next, next, [], 0))",
          "      fun setRow (0, high)", "      val ends = Time.deadline (Time.fromMilliseconds 100)\n      fun setRow (0, high)"].freeze
  CORNER = %w[11100 10000 10000 00000 00011].freeze

  # What each start of the process that lights the rows shows, one behind another.
  def shown_by_each_start(acts)
    clock = "clock 0"
    acts.lines.slice_before(/\A1 \d+ started\z/).map do |lines|
      from = clock
      clock = lines.reverse.find { |line| line.start_with?("clock ") } || clock
      Acts.new([from, *lines]).led_pictures(process: 1, columns: 0, rows: 5)
    end
  end

  # Each time that the process is started again its LEDs are dark until the next frame, though
  # nothing of the picture changed, and then show it.  A frame that finds nobody, as in the
  # moment before a start, says so in one line of the log, and is there a second later.  Where
  # the process is not started again, a show says so and a frame tries each second.
  def a_scan_starts_again
    source = File.join(__dir__, "screens/scanned")
    comes_back = lambda do |acts|
      shown_by_each_start(acts).first(4).all? do |shown|
        shown.last&.first == CORNER && shown.sum { |rows, time| rows == CORNER ? 0 : time } <= 50
      end
    end
    runs = ->(screen: [], **changes) { acts_of(source, libraries: { "grid" => ENDS.each_slice(2), "screen" => screen }, lines: LED_LINES, **changes) }
    holds("a scan that starts again", runs.call, &comes_back)
    caught("a frame that is not handed over since nothing changed", runs.call(screen: [["leds (side, side, true,", "leds (side, side, false,"]]), &comes_back)

    once = [["on_exit = \"restart\"\nrestart_limit = 16\nrestart_window_ms = 60000\n", ""]]
    ended = "the screen is not lit: it lost its power, another part has this address, or Grid.scan ended"
    says = ->(acts) { acts.said == [ended] }
    late = lambda do |acts|
      acts.said.first == ended && shown_by_each_start(acts).drop(4).any? { |shown| shown.any? { |rows, _| rows == CORNER } }
    end
    holds("a frame that finds nobody for a moment", runs.call, &late)
    holds("a show on LEDs that nobody lights", runs.call(project: once, program: [["frames (screen, 30)", "Process.sleep (Time.fromMilliseconds 200)"]]), &says)
    waits = ->(acts) { says.(acts) && acts.ending.empty? && acts.lines.count("0 0 slept").between?(20, LED_LINES) }
    holds("a frame on LEDs that nobody lights", runs.call(project: once), &waits)
  end

  # A strip refuses what comes while a picture is on its wire, and gets every picture whole.
  def a_busy_strip_is_waited_for
    source = File.join(__dir__, "screens/strip")
    red, blue = 0xFF0000, 0xFF
    whole = [[0, 0, 0, 0], [red, 0, 0, 0], [red, blue, 0, blue], [red, blue, red, blue]]
    gets = ->(acts) { acts.ending == ["returned"] && acts.on_the_desk.frames(0, [0] * 4) == whole }
    holds("pictures on a strip that is busy", acts_of(source), &gets)
    caught("a dot lost at a busy strip", acts_of(source, libraries: { "screen" => [["(waitForLeds (); put (x, y, color))", "()"]] }), &gets)
  end

  # A thing that moves beside a panel changes nothing there, so nothing is handed over.
  def a_thing_beside_a_panel_sends_nothing
    source = File.join(__dir__, "screens/strip")
    beside = [["done (Screen.show (screen, 1, 0, Screen.box (1, 2, blue)))", "Screen.frame (screen, [(0, 0, Screen.box (1, 1, red)), (50, 0, Screen.box (1, 1, red))])"],
              ["done (Screen.show (screen, 0, 1, Screen.box (1, 1, red)))", "Screen.frame (screen, [(0, 0, Screen.box (1, 1, red)), (51, 0, Screen.box (1, 1, red))])"]]
    still = ->(acts) { acts.ending == ["returned"] && acts.on_the_desk.frames(0, [0] * 4).size == 2 }
    holds("a thing that moves beside a panel", acts_of(source, program: beside), &still)
    caught("a picture handed over for it", acts_of(source, program: beside, libraries: { "screen" => [["[] => finish (screen, false)", "[] => finish (screen, true)"]] }), &still)
  end

  # A panel has whole rows.
  def a_panel_has_whole_rows
    source = File.join(__dir__, "screens/ball")
    [0, -64, 48].each do |width|
      game = [*ON_A_PANEL, ["Screen.panel (panel, 64)", "Screen.panel (panel, #{width.to_s.sub("-", "~")})"]]
      acts = acts_of(source, program: game, project: PANEL_LINE)
      wrong("a panel #{width} wide", acts.ending.inspect) unless acts.ending == ["faulted unreachable"]
    end
  end

  # A list of things that lies in a region does not outlive it, and a frame keeps its list.
  def things_are_kept
    source = File.join(__dir__, "screens/frame_times")
    said = said_of_a_build(source, program: [["  ; turns 0\n", "  ; region r limit 64 in Screen.frame (screen, [(0, 0, Screen.box (1, 1, white))] at r) end\n  ; turns 0\n"]])
    wrong("a list in a region", said.empty? ? "it is built" : said) unless said.match?(/region/) && said.include?("frame")
  end

  # Programs that show no frame, with the bytes of their images where the library keeps nothing
  # of what is known of a screen and has no way in for things over one another, and the
  # chips of their screens.  A change of the compiler can move the first number.
  FRAMELESS = { "screens/hello" => [9_092, 1], "screens/hello_color" => [10_524, 1], "screens/color_count" => [15_560, 1],
                "examples/screen/screen" => [11_432, 1], "examples/fan/fan" => [9_644, 1],
                "programs/tdeck/picture" => [22_388, 1], "programs/library_screens" => [19_080, 2] }.freeze
  BYTES_FOR_FRAMES = 240

  def a_program_without_frames_pays_little
    FRAMELESS.each do |name, (without, chips)|
      place, rest = name.split("/", 2)
      source = File.join({ "screens" => File.join(__dir__, "screens"), "examples" => @examples, "programs" => @programs }[place], rest)
      size = size_of(source)
      most = without + BYTES_FOR_FRAMES * chips
      wrong(name, "#{size} bytes, where #{most} are the most") if size > most
    end
  end

  def a_color_screen_comes_back
    source = File.join(@programs, "library_color_screen_wires")
    back = ->(acts) { acts.ending == ["returned"] && rested?(acts) && acts.turns_between? }
    holds("a color screen's wires", acts_of(source, lines: SHOWN_LINES), &back)
    { "a screen that is not reset" => ["val* () = tell (devices, 0wx01)\n", "\n"],
      "the format that an earlier program left" => ["val* () = tellWith (devices, 0wx3A, Bytes.buildHeap <<0x55:u8>>)\n", "\n"],
      "the line set before the exchange's callback" =>
        ["          Spi.exchange (bus, 0, (fn room => (Pin.set (command, not isCommand); send room)) at r)", "          (Pin.set (command, not isCommand); Spi.exchange (bus, 0, send))"],
      "a failure of the bus that is ignored" => ["Err Spi.Answer.Unavailable => Err Bus", "Err Spi.Answer.Unavailable => Ok ()"],
      "an outcome not waited for" => ["Err Spi.Answer.Empty => (pause (); ended bus)", "Err Spi.Answer.Empty => Ok ()"],
      "a line that is not set" => ["(Pin.set (command, not isCommand); send room)", "send room"] }.each do |what, change|
      caught("#{what}, on a color screen's wires", acts_of(source, libraries: { "screen" => [change] }, lines: SHOWN_LINES), &back)
    end
  end

  # Most faults leave an answer that the program finds wrong, or a wait without end.  The
  # program itself writes to registers 0 and 0xF0 alone and starts a keyboard that never
  # answers twice, for two seconds each; a look sends nothing.
  def a_keyboard_is_read
    source = File.join(@programs, "library_keyboard")
    read = lambda do |acts|
      commands = acts.sent.reject { |hex| hex == "-" || hex.start_with?("00", "f0") }
      acts.ending == ["returned"] && commands.size.between?(100, 250) && commands.all?("04")
    end
    holds("a keyboard", acts_of(source, lines: SHOWN_LINES), &read)
    { "a zero taken for a character" => ["<<0:u8>> => SOME NONE\n      | ", ""],
      "a start that asks once" => ["if Time.reached last then Err error", "if true then Err error"],
      "a start that asks without end" => ["if Time.reached last then Err error", "if false then Err error"],
      "a start that asks for one second" => ["Time.fromSeconds 2)", "Time.fromSeconds 1)"],
      "a start that asks without a pause" => ["(Time.fromMilliseconds 20); askUntil", "(Time.fromMilliseconds 0); askUntil"],
      "a byte above every character taken for a key" => ["if key < 0wx80 then", "if true then"],
      "the command for the keys' light" => ["characters = 0wx04", "characters = 0wx01"],
      "a command of two bytes" => ["<<characters:u8>>", "<<characters:u8, 0:u8>>"] }.each do |what, change|
      caught("#{what}, of a keyboard", acts_of(source, libraries: { "keyboard" => [change] }, lines: SHOWN_LINES), &read)
    end
    absent = { "registers" => [["I2c.Exchange.Unavailable => Err Bus", "I2c.Exchange.Unavailable => Err NoAnswer"]] }
    caught("a bus of no use taken for a keyboard that is not there", acts_of(source, libraries: absent, lines: SHOWN_LINES), &read)
  end

  # Each call starts the keyboard, by the one command, and one that has to wait says what to
  # look at, once.
  def a_key_is_waited_for
    source = File.join(@programs, "library_keyboard_plain")
    lines = ["the keyboard does not answer: switch the board off and on",
             "the wires to the keyboard fail: switch the board off and on"]
    starts = ->(acts) { acts.sent.count("04") }
    returns = ->(acts) { acts.ending == ["returned"] && acts.said == lines && starts.(acts) == 9 }
    holds("the next key", acts_of(source), &returns)
    { "a look without a start" => ["val* started = start keys in next started end", "val started = Started keys in next started end"],
      "a press without a character taken for a failure" => ["else SOME NONE", "else NONE"],
      "looks without a pause" => ["(Process.sleep (Time.fromMilliseconds 20); next started)", "next started"] }.each do |what, change|
      caught("#{what}, of the next key", acts_of(source, libraries: { "keyboard" => [change] }), &returns)
    end
    gone = [["0:u8, 1:u8, 0:u8, 0:u8>>", "1:u8>>"]]
    holds("a keyboard that never answers", acts_of(source, program: gone, lines: SHOWN_LINES)) do |acts|
      acts.ending.empty? && acts.said == lines.first(1) && acts.openings > 300
    end
    nobody = [["typed (keys, 0wx68)", "typed (keys, 0wx00)"]]
    waits = ->(acts) { acts.ending.empty? && acts.said.empty? && acts.openings > 3000 }
    holds("a keyboard that nobody types on", acts_of(source, program: nobody, lines: SHOWN_LINES), &waits)
    frames = [["next started)\n", "(case next started of Ok key => Ok key | Err error => Err error))\n"]]
    caught("a wait that keeps memory for each look, of the next key",
           acts_of(source, program: nobody, libraries: { "keyboard" => frames }, lines: SHOWN_LINES), &waits)
  end

  # Most faults leave a distance that the program finds wrong, or a wait without end, and
  # those of the pause a pulse too soon.
  def a_distance_is_measured
    source = File.join(@programs, "library_hcsr04")
    measured = ->(acts) { acts.ending == ["returned"] && acts.rests_before(10).min.to_i >= 60 }
    holds("a distance", acts_of(source), &measured)
    { "the bytes of the echo exchanged" => ["echo:u16le", "echo:u16be"],
      "the wait taken for the echo" => ["U16.toInt echo", "U16.toInt wait"],
      "a time alone taken for an echo" => ["| _ => NONE", "| <<echo:u16le>> => SOME (U16.toInt echo)\n    | _ => NONE"],
      "an echo that was under way" => ["wait = 0w0 orelse ", ""],
      "the range's near end unchecked" => ["echo < nearest orelse ", ""],
      "the range's far end unchecked" => ["orelse echo > farthest ", ""],
      "the near end without the recorder's figure" => ["soundInOneCentimeter - 4", "soundInOneCentimeter"],
      "the far end without the recorder's figure" => ["soundInOneCentimeter + 4", "soundInOneCentimeter"],
      "a distance cut off, not rounded" => [" + soundInOneCentimeter div 2", ""],
      "a pulse shorter than the part's least" => ["val pulse = 10 ", "val pulse = 9 "],
      "one time asked for" => ["val times = 2 ", "val times = 1 "],
      "no pause" => ["; pause quiet", ""],
      "a pause that is too short" => ["val quiet = 60 ", "val quiet = 50 "],
      "a pause before the outcome that was left is taken" =>
        ["ignore (Pulse.answer (sonar, fn _ => ()))\n    ; pause quiet", "pause quiet\n    ; ignore (Pulse.answer (sonar, fn _ => ()))"],
      "an outcome that stays" => ["ignore (Pulse.answer (sonar, fn _ => ()))", "()"],
      "a busy line given up" => ["Busy => send sonar", "Busy => ()"],
      "no answer yet taken for no distance" => ["Empty => (pause 1; finish sonar)", "Empty => NONE"],
      "lost times waited for" => ["Lost => NONE", "Lost => finish sonar"] }.each do |what, change|
      caught(what, acts_of(source, libraries: { "hcsr04" => [change] }), &measured)
    end
  end

  # Each fault leaves an answer that the program finds wrong, or a wait without end.  The
  # program of dht has no device to call, and shows by its own fault that it found one.
  def an_answer_on_one_wire_is_read
    { "dht" => { "dht" => {
        "a 0 as long as the least 1" => ["(high, 22, 30)", "(high, 22, 58)"],
        "a 1 as short as the greatest 0" => ["(high, 68, 75)", "(high, 40, 75)"],
        "a 0 of any shorter length" => ["(high, 22, 30)", "(high, 0, 30)"],
        "a 1 of any greater length" => ["(high, 68, 75)", "(high, 68, 1000)"],
        "a time held to the sheets with no room for the recorder" => ["val slack = 10\n", "val slack = 3\n"],
        "the pulse unchecked" => ["within (own, pulse, pulse + longer) andalso", "true andalso"],
        "the pulse alone unchecked" => ["if within (own, pulse, pulse + longer)\n", "if true\n"],
        "the wait unchecked" => ["andalso within (wait, 10, 200)", ""],
        "the answer's low unchecked" => ["andalso within (low, 75, 88)", ""],
        "the answer's high unchecked" => ["andalso within (high, 75, 92)", ""],
        "the low of a bit unchecked" => ["(within (low, 48, 58), bit high)", "(true, bit high)"],
        "the sum unchecked" => ["= sum\n", "= sum orelse true\n"],
        "a reply that is cut taken for a whole one" => ["if left = 0 then checked", "if true then checked"],
        "the pulse alone taken for a wrong answer" => ["then Err NoAnswer\n", "then Err Unexpected\n"] } },
      "dht22" => {
        "dht" => {
          "one time less asked for" => ["4 + 2 * bits ", "3 + 2 * bits "],
          "an outcome that stays" => ["ignore (Pulse.answer (line, fn _ => ()))", "()"],
          "a busy line given up" => ["; send (line, pulse) )", "; () )"],
          "no answer yet taken for a wrong one" => ["Empty => (pause (); finish (line, take))", "Empty => Err Unexpected"],
          "lost times waited for" => ["Lost => Err Unexpected", "Lost => finish (line, take)"] },
        "dht22" => {
          "a pulse shorter than the sensor's least" => ["val pulse = 2000 ", "val pulse = 900 "],
          "the sign unchecked" => ["if temperature >= sign then sign - temperature else temperature", "temperature"],
          "the humidity's far end unchecked" => ["humidity > 1000 orelse ", ""],
          "the temperature's near end unchecked" => ["degrees < ~400 orelse ", ""],
          "the temperature's far end unchecked" => ["orelse degrees > 800 ", ""],
          "whole degrees for tenths" => ["val tenth = 100 ", "val tenth = 1000 "] } },
      "dht11" => { "dht11" => {
        "a pulse shorter than the sensor's least" => ["val pulse = 20000 ", "val pulse = 17000 "],
        "the sign unchecked" => ["if last >= 128 then ~size else size", "size"],
        "the tenths left out" => [" + tenths * 100", ""],
        "the second byte unchecked" => ["humidity mod 256 <> 0 orelse ", ""],
        "ten tenths taken" => ["tenths > 9 orelse ", ""],
        "the humidity's near end unchecked" => ["percents < 5 orelse ", ""],
        "the humidity's far end unchecked" => ["orelse percents > 100", ""],
        "the temperature's near end unchecked" => ["degrees < ~20000 orelse ", ""],
        "the temperature's far end unchecked" => ["orelse degrees > 60000", ""] } } }.each do |name, libraries|
      source = File.join(@programs, "library_#{name}")
      returns = ->(acts) { acts.ending == ["returned"] }
      acted = name == "dht" ? /\A0 0 faulted unreachable\z/ : / called /
      holds("the answer that #{name} reads", acts_of(source), &returns)
      libraries.each do |library, changes|
        changes.each do |what, change|
          caught("#{what}, in #{name}", acts_of(source, libraries: { library => [change] }), acted:, &returns)
        end
      end
    end
  end

  # Each call of a plain reading rests once before each try, and one that has to wait says
  # what failed first, once.
  def a_climate_is_read_plainly
    { "dht11" => [20_000, "no DHT11 answers: look at its three wires",
                  "the DHT11's answer is not right: look at its wires, and whether it is a DHT22",
                  [0, 1, 1, 1, 0, 1, 1]],
      "dht22" => [2000, "no DHT22 answers: look at its three wires, and whether it is a DHT11",
                  "the DHT22's answer is not right: look at its wires, and whether it is a DHT11",
                  [0, 1, 1, 1]] }.each do |name, (pulse, nobody, wrong, said)|
      source = File.join(@programs, "library_#{name}_plain")
      waited = lambda do |acts|
        acts.said == said.map { [nobody, wrong][_1] } && acts.rests_before(pulse).all? { _1.between?(2000, 2100) }
      end
      returns = ->(acts) { acts.ending == ["returned"] && waited.call(acts) }
      holds("the plain readings of #{name}", acts_of(source), &returns)
      { "a line at each try" => ["; ask true)", "; ask said)"],
        "the sensor asked too soon" => ["val rest = 2 ", "val rest = 1 "],
        "a second rest behind a failure" => ["else Log.line (explain error); ask true)",
                                             "else Log.line (explain error); Process.sleep (Time.fromSeconds rest); ask true)"] }.each do |what, change|
        caught("#{what}, of plain #{name}", acts_of(source, libraries: { "dht" => [change] }), &returns)
      end
    end
    # A pulse that no such sensor hears.
    unheard = { "dht22" => [["val pulse = 2000 ", "val pulse = 999 "]] }
    holds("a sensor that never answers", acts_of(File.join(@programs, "library_dht22_plain"), libraries: unheard)) do |acts|
      acts.ending.empty? && acts.said.size == 1 && acts.rests_before(999).size > 30
    end
  end

  def the_air_is_measured
    source = File.join(@programs, "library_bme280")
    lines = ["the part that answers is no BME280, or loses its power: a BMP280 looks the same",
             "no climate sensor answers: look at its four wires, then at its address",
             "the climate sensor's wires fail: one is loose or touches another"]
    returns = ->(acts) { acts.ending == ["returned"] && acts.said == lines }
    holds("the air", acts_of(source, lines: SHOWN_LINES), &returns)
    { "any part taken for the sensor" => ["<<0x60:u8>> => SOME ()", "<<_:u8>> => SOME ()"],
      "what an earlier program set" => ["val* () = Registers.write (part, reset, 0wxB6)", "val () = ()"],
      "the humidity set behind the control" =>
        ["(part, humidityControl, 0wx01)\n      val* () = Registers.write (part, control, 0wx25)",
         "(part, control, 0wx25)\n      val* () = Registers.write (part, humidityControl, 0wx01)"],
      "a loss of power that nobody sees" => ["<<_:u5, 1:u3>>", "<<_:u8>>"],
      "no trimming values taken for some" => ["<<0xFFFFFFFF:u32, _:bytes>> => NONE\n        | ", ""],
      "the bytes of a value exchanged" => ["t3:i16le,", "t3:i16be,"],
      "the halves of a shared byte exchanged" => ["low5:u4, low4:u4", "low4:u4, low5:u4"],
      "a value of humidity without its sign" => ["I8.toInt high * 16", "Int.abs (I8.toInt high) * 16"],
      "the pressure not corrected by the warmth" => ["warmth / 2.0 - 64000.0", "0.0 - 64000.0"],
      "a dry air below zero" => ["F32.max (0.0, F32.min (100.0,", "F32.max (~10.0, F32.min (100.0,"],
      "a wet air past a hundred" => ["F32.min (100.0,", "F32.min (200.0,"],
      "a colder air than it measures" => ["~40.0, 85.0", "~60.0, 85.0"],
      "a higher pressure than it measures" => ["30000.0, 110000.0", "30000.0, 210000.0"] }.each do |what, change|
      caught(what, acts_of(source, libraries: { "bme280" => [change] }, lines: SHOWN_LINES), &returns)
    end
    holds("the weather", acts_of(File.join(@examples, "weather/weather"))) do |acts|
      acts.said.first(4) == ["25 C, 57 %, 1007 hPa", "~40 C, 26 %, 909 hPa", "85 C, 100 %, 1099 hPa", "25 C, 0 %, 308 hPa"]
    end
  end

  def the_light_is_measured
    source = File.join(@programs, "library_veml7700")
    lines = ["no light sensor answers: look at its four wires",
             "the light sensor's wires fail: one is loose or touches another",
             "the part that answers is no VEML7700, or loses its power: look at its name and its wires"]
    returns = ->(acts) { acts.ending == ["returned"] && acts.said == lines }
    holds("the light", acts_of(source), &returns)
    { "any part taken for the light sensor" => ["<<0x81:u8, _:u8>>", "<<_:u8, _:u8>>"],
      "a count of what an earlier program set" => ["val* () = write (part, settings, off)", "val () = ()"],
      "power still saved" => ["val* () = write (part, powerSaving, 0w0)", "val () = ()"],
      "the bytes of a count exchanged" => ["<<count:u16le>>", "<<count:u16be>>"],
      "a loss of power that nobody sees" => ["found = on andalso", ""],
      "more light than it can tell" => ["andalso lux <= most", ""],
      "a count that is not corrected" => ["corrected (F32.fromInt", "(F32.fromInt"],
      "no time to count" => ["Time.fromMilliseconds 250", "Time.fromMilliseconds 100"] }.each do |what, change|
      caught("#{what}, of light", acts_of(source, libraries: { "veml7700" => [change] }), &returns)
    end
    # Lights of 109, 1658, 0, 1 and 6251.
    holds("a lamp at dusk", acts_of(File.join(@examples, "daylight/daylight"))) do |acts|
      acts.lines.filter_map { _1[/ called 0 0 (\d) =/, 1] }.first(5) == %w[0 0 1 1 0]
    end
  end

  def letters_are_printed
    source = File.join(@programs, "library_lcd")
    lines = ["no display answers: look at its four wires, then at its address, mostly 0x27 or 0x3F",
             "the display's wires fail: one is loose or touches another",
             "the part that answers is no such display: another part has this address"]
    returns = ->(acts) { acts.ending == ["returned"] && acts.said == lines }
    holds("the letters", acts_of(source, lines: SHOWN_LINES), &returns)
    { "the halves of a letter exchanged" => ["[half (kind, U8.andb (byte, 0wxF0)), half (kind, U8.shiftLeft (byte, 0w4))]",
                                             "[half (kind, U8.shiftLeft (byte, 0w4)), half (kind, U8.andb (byte, 0wxF0))]"],
      "a letter whose kind comes with its first half" => ["Bytes.buildHeap <<(rest letter):u8>>\n               :: ", ""],
      "a command whose kind comes with its first half" => ["(resting :: command (U8.orb", "(command (U8.orb"],
      "one line" => ["command 0wx28", "command 0wx20"],
      "letters that go as an earlier program had them" => [" command 0wx06,", ""],
      "a glass that an earlier program moved" => [", command 0wx02]", "]"],
      "a light that is off" => ["val light = 0wx08", "val light = 0wx00"],
      "a cursor" => ["command 0wx0C", "command 0wx0F"],
      "a display that stays dark" => ["command 0wx0C, resting]", "resting]"],
      "the third line in the place of the second" => ["0wx40, 0wx14", "0wx14, 0wx40"],
      "a line of 16" => ["val columns = 20", "val columns = 16"],
      "a box for each byte" => ["U8.andb (byteAt i, 0wxC0) = 0wx80 orelse", ""],
      "no sign for degree" => ["(0wxC2, 0wxB0) => 0wxDF\n    | ", ""],
      "an arrow for a minus" => ["(0wx7E, _) => 0wx2D\n    | ", ""],
      "a yen for a backslash" => ["(0wx5C, _) => box\n    | ", ""],
      "any part taken for the display" => ["if U8.orb (wires, light) = light then", "if true then"] }.each do |what, change|
      caught("#{what}, of letters", acts_of(source, libraries: { "lcd" => [change] }, lines: SHOWN_LINES), &returns)
    end
    halves = ->(**changes) { acts_of("#{source}_halves", lines: SHOWN_LINES, **changes) }
    right = ->(acts) { acts.ending == ["returned"] }
    holds("the letters behind a half", halves.(), &right)
    caught("a half of an earlier program kept, of letters",
           halves.(libraries: { "lcd" => [["[eightWires, eightWires, half", "[eightWires, half"]] }), &right)
    # A print is 15 exchanges, and the times of the display's sheet are before the first three.
    shows = lambda do |acts|
      prints = acts.timed_sent(1).each_slice(15).first(3)
      prints.each_with_index.all? do |sent, i|
        before = i.zero? ? 0 : prints[i - 1].last.first
        character_lines(sent.map { |_, bytes| [bytes].pack("H*").bytes }) == ["The chip has", "#{i - 2} \xDFC".b, "", ""] &&
          [before, *sent.map(&:first)].each_cons(2).first(3).zip([41, 5, 3]).all? { |(from, to), least| to - from >= least }
      end
    end
    example = File.join(@examples, "lcd/lcd")
    holds("the warmth of the chip", acts_of(example), &shows)
    { "no time for its power" => "wait 50 ", "no time for its first command" => "wait 5\n",
      "no time for its way back" => "wait 3\n" }.each do |what, pause|
      caught(what, acts_of(example, libraries: { "lcd" => [[pause, pause.sub(/\d+/, "0")]] }), &shows)
    end
  end

  def a_clock_is_set_and_read
    source = File.join(@programs, "library_ds3231")
    # The time in one exchange, and what says that the clock goes behind it.
    given = %w[0009051801290228 0e1c08]
    returns = lambda do |acts|
      acts.ending == ["returned"] && acts.said == ["no clock answers: look at its four wires"] &&
        acts.sent.each_cons(2).include?(given)
    end
    holds("a clock", acts_of(source), &returns)
    { "a clock that stopped taken for one that goes" => ["if stopped = 0w1 orelse", "if"],
      "an hour of twelve taken for one of a day" => ["orelse twelve = 0w1", ""],
      "another century taken for this one" => ["orelse century = 0w1", ""],
      "a part of zeros taken for a clock" => ["if weekday = 0w0 then NONE\n          else ", ""],
      "digits that are no numbers" => ["digits (number byte) = byte", "true"],
      "a day that its month has not" => ["day <= days (year, month)", "day <= 31"],
      "no 29 February" => ["then 29 else 28", "then 28 else 28"],
      "a clock that is not told that it goes" => ["0x1C:u8, 0x08:u8", "0x1C:u8, 0x88:u8"],
      "two digits as one number" => ["number div 10 * 16", "number div 10 * 10"] }.each do |what, change|
      caught("#{what}, of a clock", acts_of(source, libraries: { "ds3231" => [change] }), &returns)
    end
    never = [["set (clock, (2028, 2, 29)", "set (clock, (2026, 2, 29)"]]
    stops = ->(acts) { acts.ending == ["faulted unreachable"] && acts.sent.none? { _1.start_with?("00090518") } }
    holds("a day that there is not", acts_of(source, program: never), &stops)
    anything = { "ds3231" => [["if not (exists time)", "if false"]] }
    caught("a day that there is not, set", acts_of(source, program: never, libraries: anything), &stops)
    # The part of the runners has zeros, which are no time.
    holds("the example's clock", acts_of(File.join(@examples, "clock/clock"))) do |acts|
      acts.said.uniq == ["the part that answers is no DS3231: a motion sensor can have the same address"]
    end
  end

  def effects_are_played
    source = File.join(@programs, "library_sound")
    holds("effects", acts_of(source)) { played?(_1) }
    { "a wave that begins again at each block" => ["write (room, block, left, done, up, still, sum)", "write (room, block, left, done, false, 0, 0)"],
      "a pitch that is not added up" => ["sum + samples * pitch - half", "0"],
      "a sweep that stays" => ["if from = to then from", "if true then from"],
      "a wave at the full scale" => ["flat 0wxAF", "flat 0wx80"],
      "a pitch that is too high" => ["Int.min (4000, pitch)", "pitch"],
      "a block for each part of a row" => ["write (room, free - now, rest, 0, false, 0, 0)", "beginning rest"],
      "a sound behind the one before it" => ["until (Samples.cut, speaker)", "()"],
      "a play that does not wait for the end" => ["sayGaps (until (Samples.over, speaker))", "()"],
      "a room that is empty before the library comes back" => ["rest (restFor place)", "rest 300"],
      "a start that waits for the end" => ["hand (speaker, beginning sound) )", "hand (speaker, beginning sound); ignore (until (Samples.over, speaker)) )"],
      "a rest that is longer than the sound needs" => ["rest (restFor place)", "rest 128"] }.each do |what, change|
      caught("#{what}, of an effect", acts_of(source, libraries: { "sound" => [change] })) { played?(_1) }
    end
  end

  # The room of the runners (runtime/test/runner_microphone.h) has a clap in each second, from its
  # 200th thousandth on, and an echo until the 384th.
  def claps_are_heard
    source = File.join(@programs, "library_microphone")
    holds("claps", acts_of(source)) { heard?(_1) }
    { "a figure asked for of a microphone that rests" => ["(listen (microphone, measuring); pause 8; next microphone)", "(pause 8; next microphone)"],
      "a rest that goes on listening" => ["listen (microphone, resting)", "()"],
      "a wait that one loud moment ends twice" => ["until (microphone, fn heard => heard <= decibels)\n", "()\n"],
      "a wait for what is as quiet as before" => ["heard > decibels", "heard >= 54"] }.each do |what, change|
      caught("claps, #{what}", acts_of(source, libraries: { "microphone" => [change] })) { heard?(_1) }
    end
  end

  # The other board of the runners (runtime/test/runner_radio.h) says once more what it hears,
  # and is asked for what strangers send, of which three are no text, and for ten messages at
  # once.
  def messages_are_sent_and_heard
    source = File.join(@programs, "library_radio")
    holds("messages", acts_of(source)) { messages?(_1) }
    { "a text cut within a character" => ["ending room)", "room)"],
      "a name as long as a text" => ["start (name, 32)", "start (name, 36)"],
      "a number with its high byte first" => ["<<2:u8, number:i32le>> => SOME", "<<2:u8, number:i32be>> => SOME"],
      "a name that is no text" => ["Option.map (fn name => Named (name, number)) (text name)", "NONE"],
      "a third message given up" => ["(Process.sleep (Time.fromMilliseconds 10); put (radio, write))", "()"] }.each do |what, change|
      caught("messages, #{what}", acts_of(source, libraries: { "radio" => [change] })) { messages?(_1) }
    end
  end

  def messages?(acts)
    said = ["text 5 heart", "text 0 ", "as much as goes", "number ~2147483648", "number 2147483647",
            "named temp ~5", "named #{"\u00E9" * 16} 7", "text 5 heart",
            "named temp ~2", "named #{"n" * 32} 1", "named  0", "number 21", *["nothing"] * 4,
            *Array.new(10) { |n| "text 1 #{n}" }, "nothing", "text 7 watched"]
    acts.said == said.map(&:b)
  end

  # A parrot that loses blocks says again what the program sends, and a stranger says what it
  # asks for (runtime/test/runner_voice.h).
  def voices_are_sent_and_heard
    source = File.join(@programs, "library_voice")
    holds("voices", acts_of(source, lines: SHOWN_LINES)) { voices?(_1) }
    { "sent once" => ["round (); round ()", "round ()"],
      "a wait that each block begins anew" => [" orelse Time.reached limit", ""],
      "a message waited for to its last block" => ["Int.min (U8.toInt parts, most)", "U8.toInt parts"],
      "a bound in blocks alone" => ["samples, 8 * length)", "samples, 8 * length + 4000)"],
      "a voice that is over and comes again" => ["Packet.dropVoice (radio, number);", ""],
      "a block that is counted twice" => ["SOME _ => Again", "SOME _ => Kept 0"],
      "two voices as one" => ["if its <> number then Other", "if false then Other"],
      "half a voice" => ["3 * Array.length", "2 * Array.length"],
      "a silence left out" => ["silence longest ::", ""],
      "a silent message that is waited for" => ["fromMilliseconds 300", "fromMilliseconds 900"] }.each do |what, change|
      caught("voices, #{what}", acts_of(source, lines: SHOWN_LINES, libraries: { "voice" => [change] })) { voices?(_1) }
    end
  end

  # A stranger by chance, to a program that judges by itself what it hears.
  def any_voice_is_within_its_bounds
    source = File.join(@programs, "library_voice_any")
    holds("any voice", acts_of(source, lines: 2 * SHOWN_LINES)) { within_bounds?(_1) }
    { "a sound that is not cut" => ["samples, 8 * length)", "samples, 8 * length + 4000)"],
      "a place for each block" => ["Int.min (U8.toInt parts, most)", "U8.toInt parts"],
      "a part behind the last place" => ["if part >= Array.length places then Again", "if false then Again"] }.each do |what, change|
      caught("any voice, #{what}", acts_of(source, lines: 2 * SHOWN_LINES, libraries: { "voice" => [change] })) { within_bounds?(_1) }
    end
  end

  def within_bounds?(acts) = acts.said.size == 1 && acts.said.first[/\Aheard (\d+)\z/, 1].to_i > 50

  # What is heard at each word of library_voice, as the speaker gets it, and how long it took
  # until then, where the word is that of one call.
  def voices_heard
    block = ->(part, bytes = 124) { [part] * bytes }
    gap = wave(0, 0, 30)
    { "nobody" => [nil, 0..1],
      "whole" => [[*(0..8).map(&block), block.(9, 20)]],
      "a gap" => [[*(0..13).map(&block), gap, *(15..19).map(&block)]],
      "a row" => [[*Array.new(3) { [*(0..2).map { |part| block.(part, 60) }, []] }.flatten(1)[...-1]]],
      "a tone" => [nil],
      "a block of no codec" => [[block.(0, 60), [], block.(2, 60)]],
      "beside a text" => [(0..2).map { |part| block.(part, 60) }],
      "endless" => [(0..131).map(&block), 1340..1460],
      "the second time alone" => [(0..9).map(&block)],
      "two at once" => [(0..11).map(&block)],
      "another count" => [(0..7).map(&block)],
      "a quarter lost" => [[gap, *(1..6).map(&block), gap]],
      "more lost" => [nil],
      "no blocks of a codec" => [(0..3).map { |part| block.(part, 5) }],
      "cut" => [(0..5).map(&block)],
      "cut by gsm" => [(0..11).map { |part| block.(part, 65) }],
      "a dawdler" => [nil, 1000..1020], "and behind it" => [nil, 0..1], "one block" => [nil, 1000..1020],
      "and once more" => [nil, 0..1],
      "ever new" => [nil, 300..320], "the next" => [nil, 0..320], "no time for it" => [nil, 0..1] }
  end

  def voices?(acts)
    sounds = acts.sounds(1).map { |blocks| blocks.map(&:last) }
    words = acts.timed_words.reject { |_, word| word == "text between" }
    return false if words.size.even?

    heard = words[...-1].each_slice(2).to_h do |(from, word), (to, answer)|
      [word, [(sounds.shift if answer == "heard"), to - from]]
    end
    wanted = voices_heard
    heard.keys == wanted.keys && acts.said.include?("text between") && words.last.last == "over" &&
      wanted.all? { |word, (sound, time)| heard[word][0] == sound && (time.nil? || time.cover?(heard[word][1])) }
  end

  def heard?(acts)
    words = acts.timed_words
    claps = words.last(3).map(&:first)
    words.map(&:last) == ["first 54", "loudest of a while 100", "now 84", "behind a rest 54", *["clap"] * 3] &&
      claps.each_with_index.all? { |moment, n| (1200 + 1000 * n..1250 + 1000 * n).cover?(moment) } &&
      acts.on_the_desk.calls(0, 0).count([[0], [0]]) == 1 &&
      acts.ending == ["returned"] && acts.ends == { "microphone" => "drop" }
  end

  # The samples of each sound of library_sound, in its order.
  EFFECTS = [[[1000, 1000, 100]], [[440, 440, 250]], [[600, 150, 200]], [[150, 600, 1000]], [], [[440, 440, 257]],
             [[523, 523, 100], [0, 0, 50], [659, 659, 7], [20, 4000, 30], [0, 0, 3], [4000, 4000, 20]]].freeze

  # The samples of a wave from one pitch to another, one by one: of a tone by the number of each,
  # and of a sweep by adding up the pitch, which changes at the end of each half wave.
  def wave(from, to, length)
    count = 16 * length
    return [0xFF] * count if from.zero?
    return Array.new(count) { |at| (at * from / 8000).even? ? 0xAF : 0x2F } if from == to

    sum, pitch, up = 0, from, true
    Array.new(count) do |at|
      sum, pitch, up = sum - 8000, from + (to - from) * at / count, !up if sum >= 8000
      sum += pitch
      up ? 0xAF : 0x2F
    end
  end

  def played?(acts)
    sounds = acts.sounds
    told = sounds.map { |blocks| blocks.flat_map(&:last) }
    words = acts.timed_words
    moments = words.map(&:first)
    lasted = [0, *moments].each_cons(2).map { |from, to| to - from }
    told == EFFECTS.map { |pieces| pieces.flat_map { wave(*_1) } } && sounds.all? { whole?(_1) && in_time?(_1) } &&
      words.map(&:last) == ["played", "begun", "swept", "begun, and long", "silent", "begun, and a little long"] &&
      lasted.zip([100..130, 0..0, 200..250, 740..900, 0..0, 32..70]).all? { |time, wanted| wanted.cover?(time) } &&
      acts.ending == ["returned"] && acts.ends == { "speaker" => "finish" }
  end

  # Every block but the last has all the samples that it has room for.
  def whole?(blocks) = blocks[..-2].all? { |_, samples| samples.size == 512 }

  # Each block comes before those that went ahead of it have been heard.
  def in_time?(blocks)
    ahead = 0
    blocks.all? { |clock, samples| (ahead += samples.size) && clock - blocks.first.first <= (ahead - samples.size) / 16 }
  end

  def recordings_are_played
    source = File.join(@programs, "library_record")
    holds("recordings", acts_of(source, lines: SHOWN_LINES)) { said_again?(_1, **ADPCM) }
    dense = { lines: SHOWN_LINES, project: [["\"MICROPHONE\"", '{ at = "MICROPHONE", codec = "gsm" }']] }
    holds("recordings by the denser codec", acts_of(source, **dense)) { said_again?(_1, **GSM) }
    caught("two recordings with nothing between them", acts_of(source, **dense, libraries: { "sound" => [BETWEEN] })) { said_again?(_1, **GSM) }
    { "the newest block first" => ["microphone", "List.rev newest", "newest"],
      "a microphone that is left on" => ["microphone", "rest microphone;\n", "();\n"],
      "a wait for the loudness that outlives its recording" =>
        ["microphone", "(listen (microphone, measuring); pause 8; next microphone)", "(pause 8; next microphone)"],
      "a loss that nobody is told of" => ["microphone", "Log.line (\"the recording lacks", "ignore (\"the recording lacks"],
      "a function that is never asked" => ["microphone", "if isWanted () then", "if true then"],
      "the first block alone" => ["sound", "Ok () => handSpeech (speaker, later)", "Ok () => ()"],
      "a block that finds no room and is left out" => ["sound", "handSpeech (speaker, blocks))\n", "handSpeech (speaker, later))\n"],
      "a room that is empty before the library comes back" => ["sound", "= 128\n    | restForSpeech", "= 400\n    | restForSpeech"],
      "what stands behind speech left out" => ["sound", "| _ => ()\n        ; hand (speaker, beginning rest) )", "| _ => () )"] }
      .each do |what, (library, *change)|
      caught("#{what}, of a recording", acts_of(source, lines: SHOWN_LINES, libraries: { library => [change] })) { said_again?(_1, **ADPCM) }
    end
  end

  # Twenty seconds are 500 blocks, in the memory that the program states.
  def twenty_seconds_fit
    holds("twenty seconds by the denser codec", acts_of(File.join(@programs, "library_record_long"), lines: 200_000)) do |acts|
      said, played = acts.recordings(0).first.last, acts.sounds(1).first.map(&:last)
      acts.ending == ["returned"] && acts.said.empty? && said.map(&:size) == [65] * 500 && played == said
    end
  end

  BETWEEN = ["Speech _ :: _ => handSpeech (speaker, [nothing]) | _ => ()", "_ => ()"].freeze

  # The bytes of a full block by each codec, the samples that are coded at once, how many
  # thousandths of a second the program that was away lacks, and how loud its room is at the end:
  # in the quiet, or while a clap's echo lasts.
  ADPCM = { full: 124, step: 8, lacking: 355..365, loud: 84 }.freeze
  GSM = { full: 65, step: 160, lacking: 290..310, loud: 54 }.freeze

  # The recordings of that program in their order, in thousandths of a second: one, two, the one
  # that a function ends at its sixth question, ten, none, one with a gap, and one of a single run.
  RECORDED = [500, 100, 130, 2000, *[30] * 10, 0, 1000, 8].freeze

  def said_again?(acts, full:, step:, lacking:, loud:)
    heard = acts.recordings(0)
    one, first, second, held, *short, none, late, asked = heard.map(&:last)
    lacks = acts.said.filter_map { _1[/\Athe recording lacks (\d+) ms: the program was late\z/, 1]&.to_i }
    heard.map(&:first) == RECORDED && none.empty? &&
      [one, first, second, *short, asked].zip([500, 100, 130, *[30] * 10, 8]).all? { |blocks, length| lasts?(blocks, length, step) } &&
      held.all? { _1.size == full } && (100..200).cover?(held.sum { spoken(_1) } / 8) &&
      lacks.one? && lacking.cover?(lacks.first) && (late.sum { spoken(_1) } + lacks.first * 8 - 8000).abs <= step &&
      acts.sounds(1).map { |blocks| blocks.map(&:last) } ==
        [one, one, [*first, *wave(1000, 1000, 50).each_slice(512), *second], held, in_a_row(short), [], late, asked] &&
      acts.sounds(1).all? { heard_through?(_1) } && acts.rests(0) == RECORDED.size + 1 &&
      (acts.said - ["the recording lacks #{lacks.first} ms: the program was late"]) ==
        ["recorded", "played", "again", "two", "held", "short", "nothing", "late", "asked", "loud #{loud}"]
  end

  # How many samples a recorded block is played as, and whether blocks last so many thousandths of
  # a second, up to the next step of so many samples.
  def spoken(block) = { 0 => 0, 33 => 160, 65 => 320 }[block.size] || (block.size - 4) * 2 + 1
  def lasts?(blocks, length, step) = (length * 8..length * 8 + step).cover?(blocks.sum { spoken(_1) })

  # Recordings one behind the other, with a block of no bytes between each two.
  def in_a_row(recordings) = recordings.flat_map { [[], *_1] }.drop(1)

  # Each block of a sound, recorded or not, is there before those ahead of it have been heard.
  def heard_through?(blocks)
    ahead = 0
    blocks.all? do |clock, bytes|
      comes = clock - blocks.first.first
      is_in_time = comes <= ahead / 16
      ahead += bytes.size > 124 ? bytes.size : 2 * spoken(bytes)
      is_in_time
    end
  end

  # Sound says of a block of each length what the specification says, and takes a row apart with a
  # block of no bytes between two recordings, whatever stands there.
  def blocks_say_how_long
    source = File.join(@programs, "library_speech")
    holds("recorded blocks", acts_of(source)) { told_of_blocks?(_1) }
    { "a whole block by the denser codec taken for half of one" => ["65 => 320", "65 => 160"],
      "a length of no codec" => ["length mod 4 <> 0", "length mod 2 <> 0"],
      "two recordings as one" => ["speech @ nothing :: later", "speech @ later"] }.each do |what, change|
      caught("#{what}, of recorded blocks", acts_of(source, libraries: { "sound" => [change] }), acted: / said /) { told_of_blocks?(_1) }
    end
  end

  def told_of_blocks?(acts)
    speech = Strata.program(files: [File.join(__dir__, "../../../spec/speech/speech.dl")]).database.check!
    spoken = [:adpcm_block, :gsm_block].flat_map { |codec| speech.rows(codec).map { [_1.bytes, _1.samples] } }.to_h
    acts.said == [*(0...140).map { spoken.fetch(_1, 0) }.each_slice(10), [65, 33, 0, 124, 0, 65, 33]].map { _1.join(" ") }
  end

  def a_sound_is_waited_for_by_the_next_process
    source = File.join(__dir__, "sounds/again")
    begun = lambda do |acts, moments|
      acts.sounds.size == 2 && moments.cover?(acts.sounds.last.first.first) && acts.sounds.uniq { _1.map(&:last) }.size == 1
    end
    holds("a sound behind that of an ended process", acts_of(source)) { begun.(_1, 200..240) }
    cut = [["end = \"finish\"", "end = \"cut\""]]
    holds("a sound behind one that is cut with its process", acts_of(source, project: cut)) { begun.(_1, 8..50) }
    caught("a cut that was refused and is not made again",
           acts_of(source, libraries: { "sound" => [["fun stop speaker = until (Samples.cut, speaker)", "fun stop speaker = ignore (Samples.cut speaker)"]] })) { begun.(_1, 200..240) }
  end

  # The steps of a second, waits included: 66 for each half wave of a tone, 80 of a sweep, and few
  # where nothing sounds.
  def an_effect_takes_few_steps
    source = File.join(__dir__, "sounds/again")
    runner = File.join(@runners, "app_runner_counts")
    once = [["on_exit = \"restart\"\nrestart_limit = 1\nrestart_window_ms = 60000\n", ""]]
    steps = lambda do |sound, **changes|
      program = [["Sound.start (speaker, Sound.tone (440, 200))", "Sound.play (speaker, #{sound})"]]
      acts_of(source, runner:, project: once, program:, lines: SHOWN_LINES, **changes).on_the_desk.steps
    end
    { "Sound.tone (880, 1000)" => 1760 * 66, "Sound.sweep (600, 150, 1000)" => 750 * 80, "Sound.tone (0, 1000)" => 12_000 }.each do |sound, most|
      taken = steps.(sound)
      wrong(sound, "it takes #{taken} steps, more than #{most}") unless taken.between?(1, most)
      wrong("#{sound}, sample by sample", "it is not found out") if steps.(sound, libraries: { "sound" => [["val run = 64", "val run = 1"]] }) <= most
    end
  end

  def an_exchange_past_the_room_ends_the_process
    source = File.join(@programs, "library_registers")
    # Nothing goes before the reading, so no other fault can end the process.
    past = ->(count) { [["  ( fated (part, 0w4)\n", "  ( ignore (Registers.read (part, 0wx20, #{count}, one))\n  ; fated (part, 0w4)\n"]] }
    stops = ->(acts) { acts.ending == ["faulted unreachable"] && acts.openings == 1 }
    ["33", "~1"].each { |count| holds("a reading of #{count} bytes", acts_of(source, program: past.call(count)), &stops) }
    answered = { "registers" => [["TooLarge => General.unreachable ()", "TooLarge => Err Bus"]] }
    caught("a refusal of registers answered", acts_of(source, program: past.call("33"), libraries: answered), &stops)
  end

  private

  # What a servo at an angle takes, and a motor at a percent: the input that rests
  # and then the other.
  def pulse(degrees) = ["servo", SERVO_PERIOD, 500_000 + degrees * 2_000_000 / 180]

  def motor(forward, back, percent)
    rests, turns = percent.negative? ? [forward, back] : [back, forward]
    [[rests, MOTOR_PERIOD, 0], [turns, MOTOR_PERIOD, MOTOR_PERIOD * percent.abs / 100]]
  end

  def side(name, percent) = motor("#{name}_forward", "#{name}_back", percent)

  # The teeth of a stepper motor's gears, and its half steps in one turn of the shaft.
  HALF_STEPS = 64 * Rational(32 * 22 * 26 * 31, 9 * 11 * 9 * 10)

  # Which coils have a current at each half step of these turns, and that none has behind each
  # turn.  A turn ends at the half step that is nearest to the sum of the degrees.
  def coils_of(turns)
    sum = 0
    step = 0
    turns.flat_map do |degrees|
      sum += degrees
      from, step = step, (sum * HALF_STEPS / 360).round
      way = step <=> from
      (1..(step - from).abs).map { |count| coils_at(from + way * count) } << []
    end
  end

  # The coils lie two half steps apart, and each has its current for one before it and one behind.
  def coils_at(step) = (0..3).select { |coil| [0, 1, 7].include?((step - 2 * coil) % 8) }

  # Whether each step has its 2 ms.  By the runner's clock of whole ones a pause is never short,
  # so it takes one more at each of its two readings.
  def paced?(coils) = coils.each_cons(2).all? { |(from, on), (to, _)| on.empty? || to - from == 4 }

  def all_low?(acts) = acts.ends == %w[in1 in2 in3 in4].to_h { [_1, "low"] }

  # Whether the waves are those wanted, of which a run that is read no further may
  # lack the last ALL_BUT.
  def begins_with(waves, wanted, all_but:)
    waves == wanted.first(waves.size) && wanted.size - waves.size <= all_but
  end

  # Whether whatever stands between a start, or a question that was asked, and the next
  # question is one window of the chip's memory and as many bytes as it holds.
  def one_pass?(acts)
    windows = []
    bytes = 0
    asked = acts.sent.map do |sent|
      case sent
      when /\A00(?:e3){6}ae/ then (windows, bytes = [], 0) && nil
      when /\A00200021(..)(..)22(..)(..)\z/
        windows << [$1, $2, $3, $4].map(&:hex).then { |left, right, top, bottom| (right - left + 1) * (bottom - top + 1) }
        nil
      when /\A40/ then (bytes += sent.size / 2 - 1) && nil
      when "00" then [windows == [bytes], windows = [], bytes = 0].first
      end
    end.compact
    asked.size > 40 && asked.all?
  end

  # Whether there are as many words to take dots as pictures, each behind a window of the
  # chip's memory; whether the dots before the next word are as many as that holds, two bytes
  # each; and whether each word that lights the screen stands behind black ones.
  def one_window_each?(acts)
    writes = acts.orders.each_cons(4).filter_map do |(columns, across), (rows, down), (write, dots), (follows, _)|
      next unless write == "2c"

      area = [across, down].map { |span| span.scan(/..../).map(&:hex).then { |first, last| last - first + 1 } }.reduce(:*)
      [columns, rows] == %w[2a 2b] && dots.size == 4 * area && (follows != "29" || dots.count("0") == dots.size)
    end
    writes.size == WINDOWS && writes.all? && acts.orders.each_cons(2).all? { |(before, _), (word, _)| word != "29" || before == "2c" }
  end

  # Whether a chip had the times that its sheet asks for: 120 ms between the end of its
  # sleep and a reset, as many between a reset and the end of sleep, and 5 behind that end.
  def rested?(acts)
    woken = 0
    rests = acts.orders.each_cons(2).flat_map do |(word, _, at), (follows, _, later)|
      woken = at if word == "11"
      [({ "01" => 120, "11" => 5 }[word]&.then { later - at >= _1 }), (later - woken >= 120 if follows == "01")].compact
    end
    rests.size > 8 && rests.all?
  end

  # Whether every word that lights the screen stands behind a start's word to be dark and
  # the 1,024 bytes of a dark picture, but for the first, which is no start's.
  def lit_last?(acts)
    since = nil
    lights = acts.sent.drop(1).map do |bytes|
      case bytes
      when /\A00(?:e3)*ae/ then (since = 0) && nil
      when /\A40((?:00)+)\z/ then since && (since += $1.size / 2) && nil
      when /\A00d5.*af\z/ then [since, since = nil].first == 1024
      end
    end.compact
    lights.size > 10 && lights.all?
  end

  # The process ended at its first wave, which was refused, and at the one place.
  def stopped_by_a_refusal(acts, place)
    acts.ending == ["faulted unreachable"] && acts.refusals == 1 && acts.waves.empty? && acts.stops == [place]
  end

  def wrong(what, message)
    @failures += 1
    puts "#{what}: #{message}"
  end

  def holds(what, acts)
    wrong(what, "it does not hold: #{acts.lines.last(3).inspect}, stops at #{acts.stops}") unless yield(acts)
  end

  # A run with a seeded fault goes on to act, which a line of the form ACTED shows, and not
  # as it should.
  def caught(what, acts, acted: / (called|opened) /)
    return wrong(what, "it did nothing") if acts.lines.none? { _1.match?(acted) }

    wrong(what, "it is not found out") if yield(acts)
  end

  def library(name) = File.join(@libraries, name, "#{name}.sml")
  def line_of(name, words) = File.foreach(library(name)).find_index { _1.include?(words) } + 1
  def outputs_of(source) = File.read("#{source}.toml").scan('end = "low"').size

  # The text with each of the changes, a pair of what it says and what it is to say.
  def changed(text, changes)
    changes.reduce(text) do |so_far, (from, to)|
      raise "nothing says #{from}" unless so_far.include?(from)

      so_far.gsub(from) { to }
    end
  end

  # What the program does whose two files are SOURCE.toml and SOURCE.sml, in a
  # project with copies of the libraries that change.
  def acts_of(source, runner: File.join(@runners, "app_runner_switch"), lines: LINES, pace: 0, hands: "", **changes)
    said = said_of_a_build(source, **changes)
    raise "#{source}: #{said}" unless said.empty?

    toml, listing, image = %w[toml txt img].map { File.join(@work, "program.#{_1}") }
    fields = File.read(toml)[/^\[devices\]\n(.*?)(?=^\[|\z)/m, 1].to_s.scan(/^(\w+) =/).flatten.sort
    LibraryActs.new(run(runner, image, lines, pace, hands), File.read(listing), fields)
  end

  # The image of that program, as a person builds it, and the bytes that it has.
  def image_of(source, **changes)
    said = said_of_a_build(source, ways: [], **changes)
    raise "#{source}: #{said}" unless said.empty?

    File.binread(File.join(@work, "program.img"))
  end
  def size_of(source) = image_of(source).bytesize

  # What the build of that program says, which is nothing where it leaves an image.  The project
  # file is that of SIZES, or its own.
  def said_of_a_build(source, sizes: source, program: [], project: [], libraries: {}, ways: ["--debug"])
    FileUtils.rm_rf(@work)
    FileUtils.mkdir_p(@work)
    libraries.each do |name, changes|
      FileUtils.cp_r(File.join(@libraries, name), @work)
      path = File.join(@work, name, "#{name}.sml")
      File.write(path, changed(File.read(path), changes))
    end
    toml, sml, listing, image = %w[toml sml txt img].map { File.join(@work, "program.#{_1}") }
    File.write(toml, changed(File.read("#{sizes}.toml"), project))
    File.write(sml, changed(File.read("#{source}.sml"), program))
    said, status = Open3.capture2e(@smlmc, "build", *ways, "--listing", listing, toml, sml, image, stdin_data: "")
    raise "#{source}: a build that says nothing and fails" if said.empty? && !status.success?

    said
  end

  # The first COUNT lines of a run, or all, where it ends as a run does.  The clock moves on by
  # PACE at each reading, or with 0 only once every process waits.  HANDS are those on its inputs.
  def run(runner, image, count, pace, hands)
    output = IO.popen([runner, image, "1000000", "0", pace.to_s, "-", "0", hands], in: File::NULL)
    lines = Timeout.timeout(SECONDS) { output.each_line(chomp: true).first(count) }
    output.close
    return lines if lines.size == count || ($?.success? && lines.last == "quiet")

    raise "#{runner}: it ends with #{lines.last}"
  rescue Timeout::Error
    Process.kill(:KILL, output.pid)
    output.close
    raise "#{runner}: nothing for #{SECONDS} seconds"
  end
end

smlmc, runners, libraries, examples, programs, work = ARGV
abort "usage: libraries.rb SMLMC RUNNERS LIBRARIES EXAMPLES PROGRAMS WORK" if work.nil?
checked = ShippedLibraries.new(smlmc:, runners:, libraries:, examples:, programs:, work:)
checked.a_servo_goes_where_it_is_told
checked.a_servo_follows_its_knob
checked.a_joystick_is_read
checked.a_robot_follows_its_eye
checked.a_motor_is_set
checked.a_robot_goes_each_way
checked.a_stepper_goes_step_by_step
checked.a_stepper_has_no_current_behind_its_end
checked.a_refusal_ends_the_process
checked.every_port_makes_the_waves
checked.registers_are_read_and_written
checked.a_motion_sensor_is_read
checked.a_motion_is_read_plainly
checked.the_motion_of_a_microbit_is_read
checked.a_compass_points_north
checked.pictures_are_shown
checked.a_picture_is_a_rectangle
checked.lines_are_drawn
checked.lines_are_made_by_the_build
checked.a_program_without_lines_pays_nothing
checked.a_picture_is_its_exchanges
checked.a_screen_comes_back
checked.colors_are_shown
checked.a_glass_lies_in_its_chip
checked.a_color_picture_is_its_exchanges
checked.a_program_has_its_own_chip
checked.a_program_lays_for_its_own_chip
checked.a_text_is_printed
checked.a_print_waits_for_its_screen
checked.screens_stand_apart
checked.a_screen_is_known
checked.things_lie_over_one_another
checked.frames_show_their_things
checked.frames_keep_their_time
checked.a_ball_is_played
checked.a_ball_is_played_on_a_panel
checked.leds_are_screens
checked.a_scan_starts_again
checked.a_busy_strip_is_waited_for
checked.a_thing_beside_a_panel_sends_nothing
checked.a_panel_has_whole_rows
checked.things_are_kept
checked.a_program_without_frames_pays_little
checked.a_color_screen_comes_back
checked.the_air_is_measured
checked.the_light_is_measured
checked.letters_are_printed
checked.a_clock_is_set_and_read
checked.effects_are_played
checked.claps_are_heard
checked.recordings_are_played
checked.messages_are_sent_and_heard
checked.twenty_seconds_fit
checked.blocks_say_how_long
checked.voices_are_sent_and_heard
checked.any_voice_is_within_its_bounds
checked.a_sound_is_waited_for_by_the_next_process
checked.an_effect_takes_few_steps
checked.an_exchange_past_the_room_ends_the_process
checked.a_keyboard_is_read
checked.a_key_is_waited_for
checked.a_distance_is_measured
checked.an_answer_on_one_wire_is_read
checked.a_climate_is_read_plainly
puts "libraries.rb: the libraries that set outputs or read a part hold" if checked.failures.zero?
exit(checked.failures.zero? ? 0 : 1)
