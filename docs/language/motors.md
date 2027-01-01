# Servos, motors and a robot

Four libraries that ship with SML/M move things. `servo` turns a hobby servo to an
angle. `motor` drives a motor both ways through a DRV8833, a small chip that people use for
this. `robot` drives two such motors. `stepper` turns [a stepper motor](#a-stepper-motor) by so
many degrees. You name a library in the first line of your project
file, and there is nothing to download.

A kit's servo followed a knob on a Raspberry Pi Pico W, and was still while nobody turned it. That
program kept the servo still in another way than the example below, which nobody has watched with a
servo yet. Nobody has run `motor`, `robot` or `stepper` on a board yet. They were tested against a
stand-in for the pins on a computer. Try yours with the wheels off the ground.

The wiring here is for a board whose pins give 3.3 V, such as the KB2040, a Raspberry Pi Pico
or a Feather RP2040. The pins of the nRF54L15-PDK give 1.8 V as delivered, which is too little
for the DRV8833 to read.

## A servo

[examples/knob](../../examples/knob/knob.sml) turns a servo as far as a knob is turned:

```toml
libraries = ["servo"]

[devices]
knob = "A0"
servo = { at = "D9", end = "low" }
```

These are pins of a KB2040. On a Raspberry Pi Pico write `"GP26"` for the knob and
`at = "GP16"` for the servo.

`Servo.set (servo, 90)` turns the servo to 90 degrees. The angle goes from 0 to 180, and
what lies past either end counts as that end. The call returns at once and the servo turns
as fast as it can; nothing tells your program when it has arrived. A second servo is a second
line in the project file, `arm = "D7"`, and the same function: `Servo.set (arm, 90)`.

A servo has three wires: ground, its supply, and the signal, which goes to the pin. Give the
servo a supply of its own, of the voltage that its data sheet names, and join that supply's
ground to a `GND` of the board. The knob's middle leg goes to `A0` and its outer legs to `3V`
and `GND`, never to the servo's supply. On a Pico the knob's supply is `3V3`, and that of one
small servo can be `VBUS`, the 5 V of the USB cable.

### A servo that trembles

A knob that nobody turns does not [read the same each time](analog.md#one-reading-may-be-off-by-two-hundredths).
On a Pico W its reading went up and down by some 3 degrees of the servo, and a servo that was
turned to each reading trembled all the time. So the example goes only a quarter of the way to
the knob, 50 times a second:

```sml
fun follow (knob, servo, last) =
  let val next = last + Int.quot (angle (Analog.read knob) - last, 4) in
    Servo.set (servo, next);
    Process.sleep (Time.fromMilliseconds 20);
    follow (knob, servo, next)
  end
```

`Int.quot` drops what is left over, so a quarter of 1, 2 or 3 degrees is 0, and the servo stays
where it is. After a big turn of the knob it gets there in about a third of a second. It may
stop up to 3 degrees beside the knob, so a full turn can end at 177. By the readings that were
measured on that board the servo is still. The program that was tried there took the mean of 16
readings, and turned the servo only for more than 2 degrees.

### At the ends of its travel

A servo reads the length of a pulse. The library sends 0.5 ms for 0 degrees and 2.5 ms for
180, and many servos turn less far than that:

| Servo | Its ends, as its sheet gives them | The same ends as angles of `Servo.set` |
|---|---|---|
| SG90 | 0.5 ms and about 2.4 ms | 0 and 171 |
| Parallax Standard Servo, digital | 0.62 ms and 2.42 ms for 0 and 180 degrees | 11 and 173 |
| a servo that is sold for 1 to 2 ms | 1 ms and 2 ms | 45 and 135 |

The numbers of the SG90 are from a sheet that shops pass on, which names no maker. Copies of it
differ, and the maker says of its usual servos that they turn 150 degrees. So take the table
as a hint and find the ends of the servo that you have.

**Past its end a servo pushes against its own stop.** It hums, takes more current, gets warm
and wears out sooner. To find the ends:

1. Start in the middle, at 90, and go outward in steps of 5 degrees.
2. Where the servo stops turning or begins to hum, you are past its end. Go back a step at
   once.
3. Keep your program between the two angles that you found. In `examples/knob` the function
   `angle` says them: `10 + reading * 160 div 65535` goes from 10 to 170.

If you want 0 and 180 to be the two ends of your own servo, make a directory `servo` beside
your project file and copy `libraries/servo/servo.sml` of SML/M into it. The build then
takes yours. Change the two numbers, `least` and `most`, which are in millionths of a
thousandth of a second: 0.62 ms is `620000`.

## A motor

**Never connect a motor to a pin of the board.** A pin gives enough current for an LED. A motor
takes many times that, and sends a jolt back when it is switched off; either can destroy the chip. A
bridge stands between them: the pins tell it what to do, and it switches the motor's own
supply.

The library is for one bridge, Texas Instruments' DRV8833, which drives two motors. It is sold
soldered to a small board with a row of pins. For one motor:

| The DRV8833's pin | Goes to |
|---|---|
| `AIN1` | the pin of the line `forward`, here `D2` |
| `AIN2` | the pin of the line `back`, here `D4` |
| `AOUT1` and `AOUT2` | the two wires of the motor |
| `nSLEEP` (some boards print `SLP` or `EEP`) | `3V` of the board. Left open, the bridge sleeps and no motor turns |
| `VM` | the plus of the motor's supply, 2.7 to 10.8 V |
| `GND` | the minus of the motor's supply, **and** a `GND` of the board |

- **Look at your small board's own drawing before you wire the sleep pin.** If the board joins
  that pin to `VM` itself, leave the pin alone: a wire from it to `3V` would put the motors'
  battery on the 3.3 V of your board and destroy it.
- **The motor's supply is its own**: a battery pack that suits the motor. A motor pulls the
  voltage down when it starts, and a board on the same supply would start again each time.
  Never join `VM` to the board's `3V`.
- **The grounds are joined.** Without that wire the bridge cannot tell high from low, and the
  motor jerks or does nothing.
- The bridge gives 1.5 A to a motor at the most. In one of its forms it gives 0.5 A, and from
  a battery under 5 V less again. Go by the number of your board, and take a motor that needs
  less than that when it is held still.

```toml
libraries = ["motor"]

[devices]
forward = { at = "D2", end = "low" }
back = { at = "D4", end = "low" }
```

```sml
(* Ahead at half its power for two seconds, back for two, and out. *)
fun main {forward : Pwm.output, back : Pwm.output} =
  let val wheel = {forward = forward, back = back} in
    Motor.set (wheel, 50);
    Process.sleep (Time.fromSeconds 2);
    Motor.set (wheel, ~50);
    Process.sleep (Time.fromSeconds 2);
    Motor.set (wheel, 0)
  end
```

`Motor.set` takes a percent of the full power. Above 0 the motor turns forward, below 0 it
turns back (a minus sign is written `~` here), and at 0 it coasts to a stop: nothing holds it.
What lies past 100 or `~100` counts as that end. The number is a power and no speed: a motor
that pulls a load turns slower for the same number, and at a low one it may not start at all.

You may turn a motor round with no pause. For a moment both inputs of the bridge may be high,
and on a DRV8833 that only brakes the motor. **On a bridge built of bare transistors it is a
short circuit of the battery**, so do not use this library with one. Other bridges that
you can buy, such as the L298N and the TB6612, have not been checked.

`end = "low"` stops the motor when your program ends or makes a mistake. When the board itself
starts again its pins are let go, and the DRV8833 pulls its own inputs low, so the motor stops
then too, until your program runs again and sets it.

**Nothing stops the motor when your program hangs**, for it has not ended. It can also go on
when the firmware itself fails, or while you load new firmware, until the board is reset
([what a pin does when your app ends](when-your-app-ends.md)). Put a switch in the wire from the motors'
battery, where you can reach it while the robot drives.

## A robot

[examples/robot](../../examples/robot/robot.sml) drives ahead while a sensor sees something
move. It has two motors on the two halves of one DRV8833. The left one is wired as above; the
right one has `D6` on `BIN1`, `D8` on `BIN2` and its wires on `BOUT1` and `BOUT2`.

The motion sensor has three wires: its supply, of the voltage that its data sheet names, its
ground to `GND`, and its signal to `D10`. **Its signal must not go above 3.3 V**, whatever its
supply is; a signal of 5 V can destroy the chip.

```toml
libraries = ["robot"]

[devices]
eye = { at = "D10", pull = "down" }
left_forward = { at = "D2", end = "low" }
left_back = { at = "D4", end = "low" }
right_forward = { at = "D6", end = "low" }
right_back = { at = "D8", end = "low" }
```

| Call | What the robot does |
|---|---|
| `Robot.forward robot`, `Robot.backward robot` | drives, both motors at full power |
| `Robot.left robot`, `Robot.right robot` | turns on the spot |
| `Robot.stop robot` | lets both motors coast |
| `Robot.drive (robot, 100, 60)` | the left motor at 100 percent and the right at 60: a curve to the right |

The robot goes on with the last call until the next one. If a wheel turns the wrong way,
exchange the names of its two pins in the project file, or its two wires at the bridge.

Your program names `robot` alone. If it also calls `Motor.set` itself, write
`libraries = ["robot", "motor"]`.

## A stepper motor

A stepper motor goes on by small steps, and a program that counts them knows how far it has turned. The
library `stepper` is for one of them: the 28BYJ-48, a small motor with gears, which is sold together
with a board that has the chip ULN2003. In [examples/second_hand](../../examples/second_hand/second_hand.sml)
it turns the second hand of a clock:

```toml
libraries = ["stepper"]

[devices]
in1 = { at = "GP10", end = "low" }
in2 = { at = "GP11", end = "low" }
in3 = { at = "GP12", end = "low" }
in4 = { at = "GP13", end = "low" }
```

```sml
(* The second hand of a clock: each second it goes on by 6 degrees, a sixtieth of a turn. *)
datatype message = Second

fun run (hand, inbox) =
  case Process.receive inbox of
    Second => (Stepper.turn (hand, 6); run (hand, inbox))

fun main (wires : Stepper.wires, inbox) =
  ( Process.sendEvery (inbox, Time.fromSeconds 1, Second)
  ; run (Stepper.create wires, inbox) )
```

| The motor's board | Goes to |
|---|---|
| `IN1`, `IN2`, `IN3`, `IN4` | the pins of the lines `in1` to `in4`, on a Pico `GP10` to `GP13` |
| its plus, which may be printed `5-12V` or `VCC` | 5 V, and no more for this motor. A Pico has those of its USB cable at `VBUS` |
| its minus, or `GND` | `GND` of the Pico, and of the 5 V if they come from somewhere else |
| its white socket | the motor's plug |

- **The motor never goes to a pin.** The pins only tell the chip on its board what to do, and the chip switches the
  motor's own 5 V. Somebody who measured it found about 0.3 A, which is far too much for a pin, and too much for `3V3`.
- There is a pin for each of the motor's four **coils**, and any pin will do. Most of these boards have four small
  lights that show which coil is on.

`Stepper.create wires` makes a motor of the four pins, once, in `main`. `Stepper.turn (hand, 90)` turns
it by 90 degrees, and `Stepper.turn (hand, ~90)` back. If it goes the other way round than you want, write the minus
where there is none, or exchange the pins of `in1` and `in3` in the project file.

- **The call comes back when the move is over.** The motor is slow: a whole turn takes between 8 and 9 seconds, and 6
  degrees take a seventh of a second. It is no fault of yours. Other processes run meanwhile, and a message waits until
  the move is over. Where they keep the board busy the motor turns slower, and loses no step by that.
- **Small moves add up.** The motor has about 11 steps for a degree, and no whole number of them. What one move leaves
  over the next makes up for, so 60 moves of 6 degrees are one turn.
- **Nothing tells whether the hand followed.** One that is too heavy, or held, is left behind, and the program does not
  learn of it. Nor does it know where the hand stands when it starts, so put it at 12 first.

### No coil stays on

A coil that stays on warms the motor and uses the supply, also while nothing moves. So `Stepper.turn` turns all four
off before it comes back, and `end = "low"` in the four lines does it when your program ends or makes a mistake in the
middle of a move. When the board starts again its pins are let go, and the chip takes that for off.

If the firmware itself fails in the middle of a move, or you load new firmware then, a coil can stay on until the board
is reset ([what a pin does when your app ends](when-your-app-ends.md)). If the motor gets warm while it stands, take its
5 V away.

With the coils off only the gears hold the hand. A weight on it may turn it.

### If a turn is not quite a turn

Shops say that the gears of this motor are 64 to 1, which makes 4096 steps in a turn. People who opened theirs found
63.68 to 1 in some, which makes 4076 steps, and 64 to 1 in others. The library is made for 63.68. To see which yours is,
mark where the hand stands and have it make ten turns, `Stepper.turn (hand, 3600)`. If it stops 18 degrees before the
mark, it has 64 to 1. Then make a directory `stepper` beside your project file, copy
`libraries/stepper/stepper.sml` of SML/M into it, and write 64 for `driven` and 1 for `driving`. A motor that makes
about four turns for one is a third sort, with gears of 16 to 1: write 16 and 1.

### If it hums and does not turn

- Look at the four wires first: with two neighbors exchanged, such as `IN1` and `IN2`, the motor trembles where it
  stands. In some of these motors two wires lie the other way round in the plug, so try that exchange too.
- Take the load off. This motor is weak, and weaker the faster it goes. For a heavier hand, copy the library as above
  and make `pace`, the time of one step, 4 thousandths of a second or more.

## Which pins

A stepper motor takes any four pins. Each line of a servo, a motor or a robot needs a part
of the chip that makes pulses, and two neighboring pins often share one. On the KB2040
`D2` and `D3` are such a pair, and so are `D4` and `D5`, `D6` and `D7`, `D8` and `D9`.
That is why the robot is on `D2`, `D4`, `D6` and `D8`. If you take two pins of a pair, the
board refuses the program when you load it and says that the two "share a part of the
chip".

## If a program stops in `servo.sml` or `motor.sml`

A message that ends with `Unreachable` at a line of `servo/servo.sml` or `motor/motor.sml` says
that the pin could not make the pulses that the library asked for. Every board that SML/M
ships for makes them all, so you should not see it. If you changed the numbers of a copy, look
at those first: a pulse cannot be longer than its period.
