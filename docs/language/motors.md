# Servos

The library `servo`, which ships with SMLMicro, turns a hobby servo to an angle. You name it in
the first line of your project file, and there is nothing to download.

## A servo

[examples/knob](../../examples/knob/knob.sml) turns a servo as far as a knob is turned:

```toml
libraries = ["servo"]

[devices]
knob = "A0"
servo = { at = "D9", end = "low" }
```

`Servo.set (servo, 90)` turns the servo to 90 degrees. The angle goes from 0 to 180, and
what lies past either end counts as that end. The call returns at once and the servo turns
as fast as it can; nothing tells your program when it has arrived. A second servo is a second
line in the project file, `arm = "D7"`, and the same function: `Servo.set (arm, 90)`.

A servo has three wires: ground, its supply, and the signal, which goes to the pin. Give the
servo a supply of its own, of the voltage that its data sheet names, and join that supply's
ground to a `GND` of the board. The knob's middle leg goes to `A0` and its outer legs to `3V`
and `GND`, never to the servo's supply.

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
3. Keep your program between the two angles that you found.

If you want 0 and 180 to be the two ends of your own servo, make a directory `servo` beside
your project file and copy `libraries/servo/servo.sml` of SMLMicro into it. The build then
takes yours. Change the two numbers, `least` and `most`, which are in millionths of a
thousandth of a second: 0.62 ms is `620000`.

## If a program stops in `servo.sml`

A message that ends with `Unreachable` at a line of `servo/servo.sml` says that the pin could not make the pulses that the library asked for. Every board that SMLMicro
ships for makes them all, so you should not see it. If you changed the numbers of a copy, look
at those first: a pulse cannot be longer than its period.
