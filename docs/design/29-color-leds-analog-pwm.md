# 29 Color LEDs, analog inputs and PWM outputs

## Decisions every reader needs

- **Three kinds of device, each of calls alone.** `ColorLed.strip`, `Analog.input` and `Pwm.output` are kinds of section 13 whose every operation is a call: scalars in, scalars or a status out, one step. None lends bytes, and nothing is added to the instruction set, the image or the load. So each stands on what a pin's driver stands on. The chip's own temperature is a fourth such kind, `Temperature.sensor`, of one call ("Analog inputs").
- **A strip's frame has one owner at a time.** The driver keeps the colors of a strip's pixels in storage of its own, the **frame**. The program edits it with `set`, and `show` hands it to the wire as it is. Until the wire has finished, `set` and `show` answer `Busy` and change nothing; then the frame is the program's again, with its contents. This is section 13's rule of one operation at a time and nothing beside it: no second buffer, and no storage that a program writes while a block reads it.
- **What is common to color LEDs is written once, and a port's part is a waveform.** The kind, the order of colors, the frame's states, the ends and the facts of the timing are portable C beside the pin driver's, and the colors' arithmetic is a structure of the Basis. A port stores one pixel in the form its block sends, starts a frame, and reports its end. A board adds rows to its table. A panel of LEDs that keeps no picture is a strip too, whose port shows a frame until the next one ("A panel that keeps no picture").
- **An analog input answers on two scales that mean the same on every board:** 0 to 65535 of the converter's full scale, and microvolts. One call converts and answers, in a time that the chip fixes (section 11).
- **A PWM output is a period and a high time, in nanoseconds.** One operation states both, and serves an LED's brightness, a servo's position and a tone's pitch with no second kind.
- **An output has its counter to itself.** The unit of a PWM output occupies its pad and its counter, so section 13's rule that a pin has one unit refuses the second pin of a counter at load, with both named, and a period may change while the program runs.
- **Every number is an integer.** No kind takes or answers a float (section 13), so one scale serves a core with a floating-point unit and one without.

## Context and requirements

The owner decided on 24 December 2026 that the three kinds are in 0.1, and asked for color LEDs "a reusable library/driver": any suitable pin, one LED or many, any board (section 20). The ports are the RP2040's first, on the KB2040 and the Raspberry Pi Pico (section 23); the RP2350 has the RP2040's drivers, on the Pico 2 (section 35); the nRF54L15 (section 24) and the Alif (section 25) follow with no change of what a program sees.

Two consumers judge the color LEDs, in this order: a panel of 256 pixels whose every color the program computes for every frame, at 30 frames a second or more on the RP2040; and the KB2040's own LED, the only light of that board that a program controls, which a level cannot light (section 23). The person who judges all three kinds knows CircuitPython, whose first examples are a rainbow on the board's LED, a potentiometer read, an LED faded, a servo moved and a tone played [H22] [H52].

**What the parts ask for.**

- *A color LED of the WS2812B's family* takes 24 bits for each pixel, green, red, then blue, the high bit first, as pulses: a 0 is high for 0.4 µs and low for 0.85 µs, a 1 high for 0.8 µs and low for 0.45 µs, each within 150 ns, and a line low for more than 50 µs latches what was sent [H51]. A pixel passes on what follows its own 24 bits, and keeps its color while it has power. So a pixel takes 30 µs on the wire, a panel of 256 takes 7.7 ms, and no processor of section 16's boards makes these pulses from interpreted code or from a handler for each bit. Other parts of the family need a longer low time to latch; the datasheets that say how long are not yet in appendix C, and the library's one constant for it is 300 µs (tracker `color_led_latch_time`).
- *The RP2040* has two programmable I/O blocks of four state machines each, with a shared program memory and a FIFO that a DMA channel can feed; its datasheet gives a program of four instructions that makes this waveform from the FIFO's words at ten cycles of the state machine for a bit [H16, 3.6.2]. It has eight PWM slices, each one 16-bit counter with a fractional divider and two outputs of one period, GPIO *n* on slice *n*/2 modulo 8; a slice's period and levels change at a wrap of its counter [H16, 4.5]. Its converter has 12 bits, of which 8.7 are effective, converts in 2 µs, and has four inputs on GPIO 26 to 29 and a fifth on the chip's temperature sensor, which answers a voltage [H16, 4.9].
- *The RP2350* has the RP2040's PWM block with twelve slices, of which its smaller package reaches the RP2040's eight under the RP2040's map of the pads; the same converter on the same pads, good to 9.2 bits and without the RP2040's wide steps; and a third programmable I/O block. Its system clock is 150 MHz, whose cycle is no whole number of nanoseconds [H71, 12.5, 12.4, 11.1.1, 8.6.3].
- *The nRF54L15* has three PWM units, each one counter with four outputs, whose duty values a unit takes from memory with no work of the processor; a converter with up to eight inputs, whose range is 0 to the supply; and its temperature as a peripheral of its own, no input of the converter [H26, 8.15, 8.18, 8.21]. It has no programmable I/O block: a color LED's waveform comes from a PWM unit's sequence or from SPI, which need several bits of memory for each bit on the wire. Its PWM units, its converter and the serial controllers beside them drive pins of one port alone (section 24).
- *The Alif E3* has three 12-bit converters, one input of which is the temperature sensor, and twelve timers, each one counter with two compare outputs [H42, 13.2 and 19].

**What a call affords.** Every whole step fits its price at its board's R (section 13). On the RP2040, `Pin.set` is a step of at most 246 cycles and of 286 on average in a loop, at a price of 4 units, of which 1 is the driver's; a unit is worth at least 1,594 cycles there (section 23) (`records:measurements/2026-12-24-pin-set-cycles-rp2040.md@899daea`). So a conversion of 2 µs, 250 cycles, is less work than a step may take, and a frame of 7.7 ms is a long operation.

**What the kinds rest on.** Section 13's calls, the board's table, the choice in the project file, the refusals of double use, the ends and, for a strip's signal, its watch; nothing of its lent bytes or its streams. A console is a stream, so each first example below shows its result on a light and needs none.

## Overview

### Color LEDs

The rainbow on the KB2040's own LED is the whole of this program and this project file:

```sml
datatype msg = Tick

fun turn (led, self : msg Process.mailbox, hue) =
  case Process.receive self of
    Tick =>
      ( ColorLed.set (led, 0, Color.dim (Color.wheel hue, 77))
      ; ColorLed.show led
      ; turn (led, self, (hue + 1) mod 256) )

fun main ({led : ColorLed.strip}, self) =
  ( ignore (Process.sendEvery (self, Time.fromMilliseconds 20, Tick))
  ; turn (led, self, 0) )
```

```toml
[devices]
led = "NEOPIXEL"
```

CircuitPython writes `pixel = neopixel.NeoPixel(board.NEOPIXEL, 1)`, `pixel.brightness = 0.3` and `pixel[0] = colorwheel(v)` in a loop that sleeps [H22]: there the program opens the pin and each assignment waits for the wire; here the project file names the LED and nothing waits. The program takes neither answer: a tick that found the last frame still on the wire would be skipped, and a pixel's frame is out in a third of a millisecond.

A panel differs in its line of the project file and in a loop over its pixels:

```toml
[devices]
panel = { at = "D5", pixels = 256 }
```

```sml
fun paint (panel, heat, i, n) =
  if i = n then ignore (ColorLed.show panel)
  else case ColorLed.set (panel, i, flame (Array.sub (heat, i))) of
         Ok () => paint (panel, heat, i + 1, n)
       | Err _ => ()    (* the last frame is still on the wire: this one is skipped *)
```

Here `n` is `ColorLed.length panel`, asked once, and `flame` is the program's own function from a cell's heat to a color.

**Operations.** All are calls; a price is the driver's part (section 13).

| Operation | Arguments | Answers | Price |
|---|---|---|---|
| `ColorLed.set (strip, index, color)` | `i32` index from 0; `u32` color | `Ok ()`; `Err ColorLed.Set.Busy` while the frame is not the program's; `Err ColorLed.Set.Range` for an index outside the strip. An error has changed nothing | 1 |
| `ColorLed.show strip` | | `Ok ()`, the frame accepted for the wire; `Err ColorLed.Show.Busy` | 1 |
| `ColorLed.length strip` | | `i32`, the count of pixels that the project file states | 1 |

A **color** is one `u32`: red, green and blue from 0 to 255 in its three low bytes, as `0wxFF8000` is orange, and white in the top byte for a strip that has a white LED in each pixel; a strip without one ignores that byte, and no white is made of the three colors. `Color` is a structure of the Basis, written in the language: `Color.rgb (r, g, b)` and `Color.rgbw (r, g, b, w)` make a color of numbers, each held to 0 to 255; `Color.wheel n` is the color at place *n* of a wheel of 256 from red through green and blue back to red, every number being a place, since the wheel goes round: 256 is 0 again and ~1 is 255; `Color.dim (color, level)` scales each part by *level* of 255, a level held to 0 to 255, and rounds down, so 255 changes nothing and 0 is off. A driver holds no brightness: dimming is arithmetic on a color, done once, where the program can see it.

**Parameters** of a line in `[devices]`: `pixels`, the strip's length, 1 where it is not stated; and `order`, the order in which the strip takes a pixel's bytes: one of the six orders of red, green and blue, as `"grb"`, or `"grbw"` or `"rgbw"` for a strip with white. A panel has the same parameter, with the orders of its three lines ("A panel that keeps no picture"). A line that states no `order` has the word `"default"`, the usual order of the part behind the entry, and each entry says what that is: green, red, blue for a strip, the lines' own colors for a panel, and the soldered part's for a board's own LED. So each other word means one thing under every entry, and a line states an order only where its part is unusual. An entry admits as many pixels as the board's C gives its frame and its block can send. The entry of a board's own LED admits one pixel, and `"default"`, with the order of the part that is soldered there where the two are neighbors in the kind's list, as `"grb"` and `"rgb"` are. A wrong length or order is refused at load by section 13's rule of admitted values, with the key named.

**The frame and the wire.** The contract is five sentences.

1. A `set` that answers `Ok` changes the frame and sends nothing.
2. A `show` that answers `Ok` hands the frame to the wire as it is at that call: every pixel of the strip, then the latch. It says that the frame was accepted, not that an LED received it: nothing on the wire answers.
3. From then until the last bit is out and the line has rested for the latch time, the frame is the wire's: `set` and `show` answer `Busy`, `set` whatever its index.
4. Then the frame is the program's again, with its contents, so a program that changes three pixels and shows has changed three pixels. If a `set` or a `show` was refused while the frame was the wire's, the device signals then (section 13, "A watch"): a program that was refused is told when an attempt is useful, and one that was refused nothing is told nothing. So a program that draws at an event watches its strip and draws again at each signal, and comes to rest once a drawing is not refused, or it draws by the library `strip`, which waits, as the lamp whose color a phone sets does (section 31); a program that draws at a tick sets no watch, since the next tick repairs a frame that was skipped.
5. From the start of the apps, and after every end, the frame is all off.

So a frame on a strip is always one that a program completed and showed, and the storage has one writer or one reader and never both. A program that draws on a tick needs no watch: a refused tick is skipped, and the next draws a later frame. For the panel at 30 frames a second, a frame is on the wire for 8 of every 33 ms, and the program has the other 25 to compute and set its 256 pixels; whether its computing fits is the panel's measurement ("Verification").

**Ends.** `off`, the default, and `hold`. At an end the reset lets a frame that is on the wire finish, since no frame is ever aborted, and then the frame is turned off, in the reset's call or, where one was out, in its report; with `off` that frame is sent and the pad released as a pin is released (section 13), which leaves the line as a reset of the board does. With `hold` it sends nothing: the strip keeps what it shows, and the pad stays driven low, since a line that floats can clock noise into a strip. Under both, the frame that the next process of the slot finds is all off, so nothing of the ended process is shown again by the next one's first `show` (section 13, "Invariants"); what `hold` keeps is the strip's light, until that `show`. The device answers `Busy` until all of this is done, and signals. When the apps start, the driver's configuration sends one frame of all pixels off, whatever the policy, and the device is `Busy` until it is out: a reset of the chip that leaves the LEDs their power leaves them lit, and no end policy is carried out at such a reset (section 13). The same holds when `smlm stop` takes the chip into its loader (section 28): a strip with power of its own stays lit until an app that holds it starts. A unit is quiet, in section 13's sense, when its frame is not the wire's, no reset is at work, and the report has left the driver. A port with a frame out is not quiet, so it takes no engine until then (section 14): no configuration meets a frame of an engine that was given up.

**Generators and what is in use.** What makes the waveform is a **generator**: on the RP2040 a state machine with a DMA channel. A generator and its frame serve one strip, so the board's table gives each generator a pin number of its own, as section 13 does for anything that one unit at a time can have, and the unit of each entry occupies its pad and its generator. The KB2040's table lists every pad of its edge as a `ColorLed.strip` on one generator, whose entry admits a strip of up to 512 pixels, and its own LED on a second generator with a frame of one pixel, under the names `NEOPIXEL`, which the maker's pinout gives it, and `LED`. The other boards of the RP2040 list their edges alike (section 23). So an app, or two, can hold the board's LED and one strip on any pad, and a second strip is refused at load by the rule that a pin has one unit:

```
lamps: second = "D6": D6 needs the board's strip generator, which the app lamps uses (panel)
```

The refusal is the one of every use (section 13): it carries the name asked and the holder, and whoever composes the line knows from the kind of both entries what they share beyond a pad, a generator here and a counter for a PWM output. Two strips at once need a second generator that any pad can take, which that rule cannot state (tracker `color_led_second_strip`).

**A panel that keeps no picture.** A strip's pixels keep their colors, so a frame is sent once. A panel of plain LEDs behind shift registers, as a HUB75 panel is, keeps nothing: its generator sends the shown frame again and again, and stops only when no unit holds the panel. It is a `ColorLed.strip` all the same, with its pixels counted along the rows from the top left, and the five sentences hold with one reading changed: the frame is the wire's from a `show` until the generator sends the new frame in place of the old one and the program's frame holds the same picture again. So the strip's place has two frames, the one that is shown and the one that the program writes, and the port changes them over at the end of a refresh and copies the new one back; a frame goes back to the program only when nothing that the generator can reach leads to it, so each frame still has one writer or one reader. What else differs:

- *The end.* The entry admits `off` alone: the panel goes dark, the generator stops, and the next holder's frame is all off. A frame that outlived its holder would leave the generator and its storage with no unit that owns them.
- *The start of the apps* sends nothing. A panel that is not sent to must not stay lit, in a reset of the chip too, on a wiring that gives the board and the panel one supply; a panel that keeps a supply of its own when its board has lost power is outside this. What a board's pads do while power comes up is a pulse with a stated bound, shown on the board, and a generator that stops by itself is found within a stated time, counted from when it stopped; where a board gives neither, its table has no such entry (section 34).
- *The parameters.* The entry admits the one length that is the panel's. A panel takes colors on lines and no bytes, so for a panel `order` says which colors the lines carry that its socket names red, green and blue, in that order. The entry admits the orders of three colors and none with white: `"rgb"` is the common panel, whose lines carry their own colors, and what a line without an `order` means; `"rbg"` is one whose green and blue lines are exchanged. The library puts the colors in order before the port stores a pixel, for a panel as for a strip, so every order costs the same.

The ESP32-S3's port has the first such generator (section 34).

**The line between the library and a port.** The library is portable C beside the pin driver's, and owns everything that a program or a project file can tell: the kind's functions, the test of the index, the order of a pixel's bytes and whether it has four, whose the frame is and when it changes hands, the ends, the signal, the rows of which a board's table is made, and the datasheet's timing as named constants of its header. A port says how a frame lies in the place of its strip, in the form that its block sends, with the bytes that it takes for each pixel, and supplies five things for each kind of generator that it has; a generator names the five that serve it, so a strip's and a panel's stand in one firmware. Each is handed the strip's place and touches the frame for the pixels that the strip states and none past them, since other memory of the engine follows:

| A port supplies | Its contract |
|---|---|
| Store a pixel | Given a pixel's number in the strip and the pixel's bytes in wire order, keeps them in the port's own form, whatever the core's byte order. Constant work. Called from `set` alone, while the frame is the program's |
| Turn the frame off | Every pixel off when it returns, whatever the length, within the price of a reset. Called from a configuration, a reset and a report, never while a frame is out |
| Start a frame | Takes the pad, whoever drove it, and begins to put the frame's first *n* pixels of three or four bytes on it with the header's timing, with no work of the processor for a bit or a pixel, and returns at once. The storage is the block's from here to the report, coherent with the caches |
| Go dark | Makes the LEDs dark, with the frame all off, at the start of the apps and at an end `off`. LEDs that keep their colors are sent that frame, whose end is reported as a start's is; a generator that sends its frame again and again stops instead, and answers that the LEDs are dark at its return and no report follows |
| Report an end | One call of the library for each frame that is out, from the port's handler, when the last bit has left the block, not when the DMA channel has ended, and the line has been low for the latch time. The handler runs on the engine's core and interrupts the engine's thread; a port where it cannot must exclude the two itself |

A strip's pad is released by the pin driver's function, which every port has; the pads of a generator that stops are that generator's, which leaves them as its board needs them, and the library releases none of them. The port's timing is held to the header's constants where it is computed, by a static assertion on the port's divider. On the RP2040 the frame is a word for each pixel, which the DMA channel hands to the state machine, and a pixel's store is one write. On the nRF54L15 the store expands a pixel into the bits that its PWM unit or SPI sends, 9 to 48 bytes for a pixel, which is why the store, and not the start, is where a port's form is made: an expansion at the start would be work of the strip's length in one step, and a second copy of the frame.

**What whoever supports a board writes.** For a board of a chip whose port has a generator: a row for each pad in the board's table, the length of the frame, and a row for the board's own LED with its order; some 10 to 15 lines of C. For a chip without one: the functions above with their handler, some 200 lines on the RP2040 and about 200 where a pixel is expanded. The library is some 150 lines, the declaration 15 and `Color` 40, and none of them changes for a board or a chip. A port that is a guest of an operating system and owns no hardware writes them once over that system's SPI interface, for all of its boards (section 30, "Lights and analog inputs").

### Analog inputs

A potentiometer between the supply and ground, its wiper on `A0`, turns the color of the board's LED:

```sml
datatype msg = Tick

fun follow (knob, led, self : msg Process.mailbox) =
  case Process.receive self of
    Tick =>
      ( ColorLed.set (led, 0, Color.wheel (Analog.read knob div 256))
      ; ColorLed.show led
      ; follow (knob, led, self) )

fun main ({knob : Analog.input, led : ColorLed.strip}, self) : unit =
  ( ignore (Process.sendEvery (self, Time.fromMilliseconds 50, Tick))
  ; follow (knob, led, self) )
```

```toml
[devices]
knob = "A0"
led = "NEOPIXEL"
```

CircuitPython reads `analogio.AnalogIn(board.A0).value`, on the same scale of 0 to 65535, and computes volts as `value * 3.3 / 65535`, with the board's 3.3 in the program [H22]; here `Analog.microvolts` answers them.

| Operation | Answers | Price |
|---|---|---|
| `Analog.read input` | `i32` from 0 to 65535: the level as a part of the converter's full scale, 0 its least and 65535 its greatest | 1 |
| `Analog.microvolts input` | `i32`: the level in microvolts, by the full scale that the board's table states for the entry | 1 |

Each call makes one conversion and answers it. The driver selects the input, starts the conversion, lets its time pass and looks once at the result: the time is a fact of the chip, 2 µs on the RP2040, 250 of the 1,594 cycles that a unit is worth there, and nothing outside the chip decides when it ends. Section 11 lets a driver's function hold the processor for such a time and for no other. The driver counts the time in the processor's own cycles, so a converter that has stopped, and a flag that never comes, end the call no later than any other. A driver that has to ask its converter for several steps may look for each, with one bound on all its looks: then a converter that has stopped holds the processor for that bound, which the board's section states (section 36). A converter whose conversion does not fit the price on its board is no entry of this kind there. Neither operation has an error: a converter that is not ready when its time has passed answers 0, as an input at ground does. That is a broken chip and not a state that a program meets, and a limit of 0.1 that the user's note states: a program that must act on a voltage it cannot trust checks that the value lies where its part can put it. The health report is where such a chip will show (section 14; tracker `analog_converter_health`). The kind has one end policy, `release`: an input drives nothing.

`read` is the scale for what is wired between the supply and ground, as a potentiometer is, where only the part counts. A driver spreads its converter's counts over the scale, rounded to the nearest, so that both ends are reached whatever the converter's width; the arithmetic of both scales is one piece of portable C beside the pin driver's, and a port gives it the count and the greatest count. `microvolts` is the scale for a part that answers a voltage. It is as true as the board's reference: the KB2040's is its 3.3 V regulator, stated as 3,300,000 in its table and not measured, and so is that of the RP2040's other boards. The driver tells its port which of the two scales a conversion is for, so that a board whose supply changes measures each against what makes it true: `read` against the supply, and `microvolts` against a reference of the chip's. The micro:bit V2, which runs from batteries, does (section 36); on a board with one reference the two are one measurement.

The converter is no pin of the table: a call converts whole, and one call runs at a time (section 13), so no conversion meets another and any number of inputs can be held at once, in one app or in several. An entry's unit occupies its pad, so `A0` as an input and `A0` as an output are never both bound. The KB2040 and the Feather RP2040 DVI list `A0` to `A3`, and the Pico, the Pico W and the Pico 2 `A0` to `A2`.

**The chip's temperature is a kind of its own, `Temperature.sensor`.** On the RP2040 it is a voltage on the converter's fifth input, from which a formula of the datasheet makes degrees [H16, 4.9.5]; on the nRF54L15 it is a peripheral of its own and no input of the converter [H26, 8.21]. A program that read volts under a name `TEMP` would hold one chip's formula, so the formula is the driver's: `Temperature.read sensor` answers an `i32`, thousandths of a degree Celsius, on every board. It is one call without an error, which measures and answers in a time that the chip fixes, as an analog read does and under the same rule of section 11. A sensor that has not answered in its time gives the least `i32`, colder than anything: 0, which an analog input gives, is a temperature here, and a program could not tell it from one. A program that narrows the number, as section 31's do, ends with `Overflow` on it and sends no temperature that is not one. The kind has no parameter, no watch and one end policy, `release`. A board's table lists the sensor as `TEMPERATURE`, a unit that occupies no pad, where the board's port serves one. What it measures is the chip, which its own work warms, and not the room; how true it is, is the chip's datasheet's to say and a board's section's to state. The owner admitted the kind to 0.1 so that section 31's sensor needs nothing wired to the board (section 20). Its cases are those of an analog input's call: on a host each port's arithmetic from a fake of its reading at both ends of the range, seeded with a driver that answers hundredths; on a host, or under QEMU over the chip's registers as memory, a sensor that does not answer, which holds no call for longer, seeded with a driver that waits for it; on a board a reading recorded beside a thermometer's, a record and no pass.

### PWM outputs

An LED with its resistor on `D5` fades up and down:

```sml
datatype msg = Tick

val period = 1000000    (* a thousandth of a second, in nanoseconds *)

fun fade (led, self : msg Process.mailbox, level, step) =
  case Process.receive self of
    Tick =>
      let
        val level = level + step
        val step = if level = 0 orelse level = 100 then ~step else step
      in
        Pwm.set (led, period, level * (period div 100));
        fade (led, self, level, step)
      end

fun main ({led : Pwm.output}, self) : unit =
  ( ignore (Process.sendEvery (self, Time.fromMilliseconds 10, Tick))
  ; fade (led, self, 0, 1) )
```

```toml
[devices]
led = "D5"
```

A servo and a tone are the same operation with other numbers:

```sml
(* A hobby servo: a pulse each 20 ms, of 1 ms at one end of its travel and 2 ms at the other. *)
fun turnTo (servo, degrees) =
  Pwm.set (servo, 20000000, 1000000 + degrees * 1000000 div 180)

(* A tone: a square wave of the pitch.  A high time of 0 is silence. *)
fun tone (speaker, hertz) =
  let val period = 1000000000 div hertz in Pwm.set (speaker, period, period div 2) end
```

CircuitPython opens `pwmio.PWMOut(pin, frequency=500)` and sets `duty_cycle` from 0 to 65535; a servo is a library that computes the same pulse, and a tone needs `variable_frequency=True` when the pin is opened [H52].

| Operation | Arguments | Answers | Price |
|---|---|---|---|
| `Pwm.set (output, period, high)` | two `i32`, in nanoseconds | `Ok ()`, or `Err Pwm.Set.Range`, having changed nothing: a period outside what the port makes, a high time below 0 or above the period, or one strictly between them that the counter would round to either end | 2 |

Nanoseconds are the unit and no promise of that precision: the wave has the nearest period and high time that the output's counter makes at the finest count that holds the period, and each port states that count. A high time of 0 is a pad held low and one equal to the period a pad held high, both exactly. A change takes effect at the end of a period, and no pulse ever has another width than the old or the new, which a servo needs. A change of the high time alone keeps the wave's beat. A change of the period ends the old wave with a whole period, and the new one begins with a whole pulse; between them the pad is low for as long as the port takes to load its counter, which each port states: microseconds, or under Zephyr, whose interface does not tell that a counter has stopped, up to a period of the old wave and an eighth of it (section 30). Several sets before a period's end leave the last one's wave, and a set that meets the very end of a period may leave the pad low for one period more. An end acts at once and may cut a pulse, but for a port whose interface cannot, where it acts at the end of the period: a program that must not cut one sets a high time of 0 and lets a period pass. A constant level has no period, so a high time of 0 or of the whole period changes no beat, and going from one constant level to the same leaves the pad as it is. From the start of the apps until the first `set` the pad is not driven, as a pin's is (section 13). The end policies are a pin's, with the same default: `release`, `low`, `high` and `hold`, under which the wave goes on; an entry admits `hold` only where the counter runs on with nothing of the driver at work, once a load that was due at the end is done. A held wave goes on until the chip is reset or an engine configures an output of its counter, which ends it and leaves its pad not driven (section 13, "Ends").

**Time, not a part of 65535.** A servo's position is a time, a tone's pitch is the inverse of one, and a brightness is a part, which one multiplication makes of a period, as the example does. A duty from 0 to 65535 would need the period stated elsewhere, in the project file, where a tone cannot change it, or in a second operation, and a servo's millisecond would be a part of a period that the program must know anyway. An `i32` of nanoseconds reaches 2.1 s and resolves the RP2040's counter, whose count is 8 ns.

**One counter, one output.** An RP2040 slice gives its two pads one period, an nRF54L15 PWM unit its four, an Alif timer its two. The table gives each counter a pin number, and the unit of each PWM entry occupies its pad and its counter. So the load refuses the second pad of a counter with what it has for every double use (section 13):

```
lamp: blue = "D5": D5 shares a part of the chip with D4, which the app lamp uses (red)
```

On the KB2040 that leaves seven outputs at a time, one for each slice that reaches its edge, and on the nRF54L15 three at most. Two pads of one counter at one period are not designed: the period is an argument of `Pwm.set` and changes while the program runs, so a load has nothing to hold two outputs to (tracker `unit_wide_parameters`), and no first example needs two.

### What each kind takes of section 13

| Kind | Form of every operation | Watch | Lent bytes | New at load |
|---|---|---|---|---|
| `ColorLed.strip` | call | the device signals when its frame is the program's again, if it refused a `set` or a `show` meanwhile; a program on a tick sets none | none | nothing: a generator is a pin of the table |
| `Analog.input` | call | none | none | nothing |
| `Temperature.sensor` | call | none | none | nothing |
| `Pwm.output` | call | none | none | nothing: a counter is a pin of the table |

The load's text says that two entries share a part of the chip where the pin that both have is the pad of neither. Section 13 changes in three sentences: a function may hold the processor for a time that the chip fixes, as section 11 says; an operation may be without an error where it answers only what its binding states, as `length` does; and a device may answer `Busy` from its configuration until its driver has brought the hardware to its kind's first state. Each kind's fake is the generated one.

## Invariants

| Invariant | Why it holds | What would break it | Checked by |
|---|---|---|---|
| A frame on a strip is one that a program completed and showed | `set` and `show` answer `Busy` from an accepted `show` to the port's report, and a start is made for an accepted `show` alone, but for the frames of all pixels off of a configuration and a reset | A `set` that stores while the frame is the wire's | The library against a port that the test scripts and that records frames: a `set` at every point of a frame answers `Busy`, and the frame recorded is the frame at the `show` |
| The frame's storage has one writer or one reader, never both | The library calls a port's store only while the frame is the program's, and the block reads only between a start and its report | A store or a turning off while a frame is out; a start while one is | The scripted port refuses each of the three between a start and its report |
| No `set` writes outside the frame | The index is compared with the configured length, which the load held to the entry's frame | The comparison with the kind's greatest length | An index of −1, of the length and of the greatest `i32` answers `Range` and leaves the frame as it was |
| Nothing of an ended process is shown by the next | Every reset turns the frame off, under `hold` too, and the device is `Busy` until it is | A frame kept under `hold` | A process that restarts, sets one pixel and shows, under each policy: the frame has that pixel alone |
| A program that was refused is told, and no other | The library signals when the frame becomes the program's, if it refused a `set` or a `show` since the frame left the program (section 13, "A watch") | A signal only after a `show` was refused, which leaves a refused `set` untold; a signal after every frame, under which a program that draws at each signal never rests | The conformance cases of the watch's rule: a `set` refused during a frame and during a reset is followed by a signal, and a frame during which nothing was refused is followed by none |
| The pulses are the datasheet's | A port's divider is held to the header's constants by a static assertion, and the board reads its own pad | A constant copied into a port | The waveform read back through the pad's input on each board, each pulse within the part's tolerance |
| Two outputs never share a counter, nor two strips a generator | The counter and the generator are pins of the units, and a pin has one unit (section 13) | A counter left out of a unit's pins | The second pad of a slice, and a second strip, are refused at load with the holder named |
| An analog value means the same on every board | Both scales are defined by the kind: full scale, and microvolts by the entry's reference | The converter's own count handed to the program | On each board a pad held at each rail reads within a margin of 0 and of 65535 that the board's section states, and `microvolts` of the upper rail within the reference's |
| A change makes no other pulse | The counter takes a level at the end of a period; a period and a divider are loaded only while the counter gives a level of 0 | A write of the counter, its period or its divider under a pulse; a wrap from before the level of 0 taken for one after it | On the board, a sweep of the high time and one of the period from the least period up, with every pulse measured |
| A call of an analog input ends in its stated time | The driver counts the time itself and looks once, or looks a bounded number of times | A loop on the converter's flag with no bound | The converter switched off, and a conversion made to take ten times its time: the call answers 0 and takes no longer, or no longer than its bound |

Each check is seeded with the first break its row names, and must fail.

## Interfaces

The declarations are `basis/kinds/color_led.toml`, `analog.toml` and `pwm.toml`, each the one source of its kind's operations, parameters and ends (section 13, "Declarations"); the tables above state what a program sees of them. `Color` is `basis/color.sml`. The library's header beside the pin driver's declares a port's functions, the rows of a board's table and the timing constants. Nothing is added to `spec/isa`, `spec/image` or `include/smlmicro.h`.

## Concurrency and failure

A port's report comes from its handler, while the engine thread may be inside `set` or `show`. The library's state for a strip is whose the frame is, the program's or the wire's, and whether a reset waits for it, two shared words, and their order keeps a reset from being lost with nothing masked: the reset leaves its mark before it reads whose the frame is, and the report gives the frame back before it reads the mark. So whichever comes second finds the other's word and carries the reset out. Only the thread hands a frame to the wire, but for a reset's own frame, so no report can come while the frame is the program's. A report changes no single pixel; the one work of the strip's length that it does is to turn the frame off, after a frame that a reset met.

A reset may come at any time. It waits for no frame: it marks the reset and returns, and the driver finishes by itself, from the report of the frame that was out to the off frame's own report. A second reset during the first changes nothing more. A process that restarts at once meets `Busy` and is told by its watch, or draws at its next tick.

No frame is aborted. An abort would have to prove that nothing of the block can still read the storage, with a DMA channel's late completion among what it must foresee, and a frame ends by itself within its wire time.

Nothing on the wire answers, so a strip that is not there, is wired to another pad or has another order fails without a sign: the load checks the order and the length against the entry and nothing against the strip. A handler that is kept from reporting delays the next frame and corrupts none: a frame's bits are sent with no work of the processor. A port that cannot give that, and feeds its block from a handler, must show that the handler's worst delay is below the latch time, or it is no port of this kind. A report that never comes leaves the device `Busy`, which the health report shows (section 14).

A period that the counter cannot make, and a high time outside its period, answer `Range` and leave the wave as it was. The state that a call of a PWM output shares with the handler that loads a period is one bit of the block, which says whether a load is due; the call withdraws it before it changes what is to be loaded, so neither meets the other's half (section 13, "The driver's side"). An end while a load is due withdraws it too, but under `hold`, where the handler still loads what the program last set. An index outside the strip answers `Range` and stores nothing.

## Security

An image is untrusted (section 13). Through a strip it can show any colors and ask for frames without end, which the wire paces: one frame at a time, each at least a pixel's time and the latch time long, so a strip of one pixel reports at most some 3,000 times a second, however often `show` is called; and as many again for each further generator. The handler has no priority over the host link's, and a late report corrupts nothing, so it can delay that link by its own few microseconds and not keep it out; the board's test shows it with every generator at that rate. It cannot write outside the frame, whose length the load compared with the entry's, nor make a frame longer than the configured strip, nor touch the storage while a block reads it. Through a PWM output it can make any wave within what the port states: the least period is the port's, since a pad switched at the counter's own rate radiates and loads the supply, and the test of a period comes before any division; it can change the wave as often as its fuel allows, each change a whole call with at most one short interrupt behind it; and it can drive the pad against what is wired there, as a pin can (section 13). Through an analog input it can read the pad it was bound to, and no other input of the converter: the entry's state names the input, and no argument does. Many LEDs at full white draw more current than a board supplies, and `Color.dim` holds no hostile program to less: that is wiring, which no table sees, and the user's note says so. No program of these kinds keeps a board from `smlm stop` (section 28).

## Verification

- **The library on a host,** against a port that the test scripts and that records every frame: the five sentences of "The frame and the wire", with a `set` and a `show` at every point of a frame; each order of colors and the white byte; an end with each policy, a reset during a frame and a second during the first; the configuration's frame; a report that comes while a call is made. Seeded: a `set` that stores while the frame is the wire's; a `show` that starts a second frame; a reset with `hold` that keeps the frame; green and red exchanged; the index compared with the kind's greatest length.
- **Conformance cases of each kind** against the generated fake and every real driver (section 13), the watch's rule for a strip among them. For `Pwm.set`: a high time of 0 and of the period, a period below and above the entry's, a negative high time, and one that would round to an end; and after each end but `hold`, a first set of the last wave and one of a high time of 0. Seeded: the test of the high time against the period removed; a strip that signals only after a refused `show`.
- **Differential tests** of the three programs above against the fakes and the evaluator, and of `Color` against the evaluator: `wheel` at each third's edges, `dim` at 0 and 255, `rgb` outside 0 to 255. Seeded: `dim` that scales the white byte only.
- **On each board, unattended:** the waveform of a frame read back through the pad's own input and held to the header's tolerances, with a 0 and a 1 in every place of a pixel, the last pixel and the latch among what is measured; the first frame of a restarted process; a pad of an analog input driven to each rail by its own output, beside the others at the other rail; a PWM wave measured through the pad's input for period and high time, within one count, across a change of the divider and under each end policy; and two engines in turn, the first with a held wave on one pad of a counter and the second with an output on another pad of it, after whose configuration the first pad is released and still. Seeded: a wrong divider, which the waveform check refuses; a latch time cut short, which the latch's measurement refuses; a configuration that leaves the counter on the first pad, which then carries the second wave.
- **Counting tests, in the gate:** a frame of *n* pixels costs *n* calls of the store and one start, and the engine copies and allocates nothing; a refused `set` and a refused `show` call the port for nothing; a reset calls the port's off once. Seeded: a store for a refused `set`.
- **The panel:** 256 pixels computed and shown at 30 frames a second on the KB2040 with USB at work, the frame's time split into the program's computing, its 257 calls and the wire, with the instructions and allocations of a frame counted, in the records; and a program that shows as fast as it can, during which `smlm stop` still takes the board.
- **A frame as long as its strip,** over each port's generator on a host, with guard words on both sides of a frame of one pixel and of one of 30 under an entry that admits 512: configuration, a `show`, each end policy and a reset while a frame is out change no guard word, since every access to a frame, its clearing included, takes its length from the strip's configured count. Seeded: the clearing by the generator's greatest count, which writes 1,928 bytes past a frame of 30.
- **Load:** the second pad of a slice, a second strip, a length above the entry's and an order that the board's LED lacks are each refused with exactly their reason. Seeded: the counter left out of a unit's pins, which admits the second pad.

## Costs

| Path | Work | Least possible |
|---|---|---|
| `ColorLed.set` | One step and one store of a pixel in the port's form. No copy of the frame, no allocation in the engine | The store |
| A frame of *n* pixels | *n* + 1 steps of calls beside the program's own computing; the block reads the frame where it lies, with no work of the processor and no second copy. For the panel: 257 steps, about 74,000 cycles by `Pin.set`'s figure, 0.6 ms of a frame of 33 ms, and 1,028 units of fuel; 8 ms on the wire | One step for each pixel that the program computes, of whatever form. Two pixels in a call would halve the crossings, and a store without a crossing would save about 200 cycles a pixel (tracker `color_led_frame_in_one_operation`) |
| A refused `set` or `show` | One step, no call of the port | The same |
| `Analog.read` | One step with one conversion: 2 µs on the RP2040 | The conversion |
| `Pwm.set` | One step: a divider and two counts computed, with divisions that an Armv6-M core makes in software; for a new period one interrupt at the end of the old one | The same |
| The end of a holder | One call for each device (section 13); for a strip the frame turned off, 2 KiB at most on the RP2040, in the call or in the report of the frame that was out, and one frame with `off` | The frame alone, where a block can send an off frame without storage |

A frame is its strip's place (section 13, "A place's storage"): on the RP2040 four bytes for each pixel that the strip's line states and two words before them, one of the driver's and one that the generator sends first, reserved with the program that names the strip and shown in the planning report (section 16). A strip of 30 pixels takes 128 bytes, the board's LED three words, and a program without a strip nothing. The KB2040's entry admits 512 pixels, two panels of 256; a longer strip costs the program that states it alone, and its count is admitted once a board has run a strip of that length. The cycles of the three kinds' calls and of a strip's reset are measured on each board as `Pin.set`'s were.

## Alternatives considered

- **`"grb"` for a line that states no order, under every entry.** An image is the same for every board and holds what the build filled in, so a panel could not tell that line from one that states `"grb"`: it would have two words for the common panel and none for one whose red and green lines are exchanged, or refuse every line without an `order`.
- *The strip follows the frame:* `show` never fails, a frame that is asked for while one is out is owed and starts when the first has ended, and a `set` is always taken. Rejected: an edit that was never shown can reach the strip in the owed frame; on a port that expands a pixel, a store that meets the block's read makes a color that nobody set; the storage would have a writer and a reader at once, with the caches between them, against section 13's rule on storage that DMA uses; and section 13 would need an exception to `Busy` after a reset. What it gave, a last frame that always arrives, a watch gives.
- *A whole frame handed over in one operation,* a fill of section 13 whose callback writes the frame through a writer, with a second buffer so that the program computes the next frame while one is on the wire. Not taken for 0.1. It rests on section 13's lent bytes and scoped calls, where calls rest on a pin's machinery alone; the program still executes a step for each pixel it computes, so it saves the crossing, some 0.4 ms of the panel's 33 ms; the bytes written would be in wire order, which no writer can make for a port that expands a pixel; and a swap of buffers gives the program back an older frame, so every frame must be drawn whole. What it gives that calls do not is the wire's 8 ms for computing. The panel's measurement decides (tracker `color_led_frame_in_one_operation`).
- *A copy of the frame at each `show`.* Rejected: a second buffer and work of the strip's length in one step, for the same 8 ms.
- *One kind for one LED and another for a strip.* Rejected: a board's LED is a strip of one pixel, and every rule would be written twice.
- *Brightness held by the driver,* as CircuitPython's `brightness` is. Rejected: state that a reset must settle and that a program cannot see in the frame, where `Color.dim` is arithmetic.
- *The library keeps plain wire bytes and a port expands them at the start.* Rejected: a second form of the frame, and on a chip that expands, work of the strip's length in one step.
- *A frame for each listed pad.* Rejected: twenty frames of 4 KiB for one strip.
- *An index outside the strip ignored.* Rejected: it hides a mistake of wiring or of counting, and a driver cannot fault a process.
- *An analog conversion as a start, a watch and a take,* the long operation of section 13 with a scalar outcome. It keeps section 11's sentence as it is. Not taken: three steps, a registration and a delivery for 250 cycles of work; the first example would wait for the watches; and conversions that outlive a step meet each other at the one converter, so that either one input at a time can be bound or the transaction unit must order them. The owner decided for one call on 24 December 2026 (section 20).
- *A converter that always runs, and a `read` that answers its newest sample.* Rejected: a converter that runs with no reader, and a sample of an age, a cadence and a first value that the contract would have to state.
- *The converter's own count,* 12 bits on one chip and 10 on another. Rejected: a program would hold its chip's width.
- *One scale, and volts by a function of the Basis that the program hands the full scale.* Rejected: the board's 3.3 would stand in the program, which then runs wrong on a board of 1.8 V. *Millivolts* were rejected for microvolts: a converter of 14 bits resolves a fifth of a millivolt, and an `i32` holds either.
- *A period written while the wave runs, with no interrupt.* An RP2040 slice takes its period and its level at a wrap but its divider at once, and the two that it takes are two registers, so a wrap between the writes makes a pulse of neither wave. Rejected for the interrupt, which one rule covers whatever changes: a load happens while the level is 0. Keeping one divider for every period was rejected with it: a count fit for a servo's 20 ms leaves a wave of 25 kHz 130 steps.
- *A frequency in the project file and a duty from 0 to 65535.* Rejected in "Time, not a part of 65535". It would let two pads of a counter be told to agree at load, by a rule of the load that 0.1 lacks.
- *A kind each for an LED, a servo and a tone.* Rejected: three declarations, three drivers and three entries for each pad, for one counter and one comparison.
- *The chip's temperature as an input named `TEMP`.* Rejected in "Analog inputs".

## Risks and open questions

- **Whether the panel's computing fits beside the wire** is not known: 25 ms of each 33 are the program's, and what R promises of them in fuel is far less than what the measured steps take. If it does not fit, two pixels in a call and then the second buffer are the answers, in that order (tracker `color_led_frame_in_one_operation`).
- **A strip's supply and level.** A 5 V strip may not read a 3.3 V pad as high, and a long strip needs a supply of its own. Both are wiring, stated in the user's note of the kind.
- **The latch time** rests on one datasheet (tracker `color_led_latch_time`).
- **One external strip** beside the board's own LED, which the owner accepted for 0.1 on 24 December 2026, and **one output for each counter**, are limits of 0.1 that the refusals name (trackers `color_led_second_strip`, `unit_wide_parameters`).
- **A panel that keeps no picture** has one driver over two chips' blocks, the ESP32-S3's and the RP2350's (sections 34 and 35), which differ in the form of a list and in what the report of an end names. Whether a third block answers the driver's eight questions is not known.
- **The nRF54L15's and the Alif's generators** are not designed beyond the port's functions. Sections 24 and 25 choose their blocks when their rows are reached, and state there what a block bounds: the longest frame that one transfer of the nRF54L15's PWM unit sends, and the pads that its PWM units reach.
