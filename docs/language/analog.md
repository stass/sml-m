# Reading a voltage

An analog input answers the voltage on a pin, for example that of a potentiometer
wired between the board's supply and ground with its middle leg on `A0`. Never put
more than the board's supply on such a pin.

| Board | Analog inputs | Supply | `65535` is |
|---|---|---|---|
| KB2040 | `A0` to `A3` | 3.3 V | 3.3 V |
| Raspberry Pi Pico and Pico W | `A0` to `A2` | 3.3 V | 3.3 V |
| Raspberry Pi Pico 2, not tried with a knob yet | `A0` to `A2` | 3.3 V | 3.3 V |
| Feather RP2040 DVI | `A0` to `A3` | 3.3 V | 3.3 V |
| nRF54L15-PDK, firmware built with Zephyr | `P1.12` | 1.8 V as delivered | 1.8 V |

If you have set the nRF54L15-PDK's supply above 1.8 V, every voltage from 1.8 V up
reads as `65535`.

A program names the input in what its entry takes, `{knob : Analog.input}`, and
the project file says which pin that is:

```toml
[devices]
knob = "A0"
```

Two functions read it, and each measures once:

- `Analog.read knob` answers from 0 to 65535: 0 at ground, 65535 at the supply, or up
  to a hundredth or two beside them.
  Use it for a potentiometer, where only the part counts:
  [`examples/dimmer`](../../examples/dimmer/dimmer.sml) makes an LED as bright as one is turned. It is not
  tried on a board; a kit's potentiometer was, on a Pico W.
- `Analog.microvolts knob` answers millionths of a volt: 1650000 is 1.65 V. On the
  KB2040, the Pico and the Pico 2 it is as true as the 3.3 V supply, whose real voltage the board
  does not measure. The nRF54L15 compares with a voltage of its own, true to about one or two hundredths.

## One reading may be off by two hundredths

A knob that nobody turns does not give the same number each time. On a Pico W
single readings lay up to about 1,100 below the mean, out of 65,535: almost two
hundredths of the whole turn. The board's supply goes up and down a little while
the board has little to do. The knob follows it at once, and the voltage that the
converter compares with follows slowly. A Pico 2 has a supply of the same kind, and on
the one that was measured single readings lay up to about 600 from the mean, one
hundredth. Nobody has measured a plain Pico.

Often that does not matter: a light that is a hundredth too dark looks the same.
Where it does, take the mean of a few readings with a pause between them. A second
reading at once does not help, because the supply is still low:

```sml
(* The mean of 16 readings, a millisecond apart. *)
fun steady knob =
  let
    fun sum (0, total) = total
      | sum (n, total) =
          ( Process.sleep (Time.fromMilliseconds 1)
          ; sum (n - 1, total + Analog.read knob) )
  in
    sum (16, 0) div 16
  end
```

On the same Pico W the mean of 16 such readings stayed within about 300 of 65,535, half a
hundredth, and on the Pico 2 within about 250. It was measured with a test firmware, not
with this program.

A program that switches something at a level, such as a fan at half a turn, switches
back and forth while the knob stands there. Give it the mean too, and let it switch on
at one level and off at one that is two hundredths lower.

## A broken converter reads as 0 V

The part of the chip that measures can fail. If it does not answer in its time,
both functions answer 0, and your program cannot tell that from an input at
ground. There is no error to handle, and no report says so. This is a limit of
version 0.1.

It takes a broken chip, so most programs need do nothing about it. If a wrong 0
could do harm, for example by switching a heater on, wire the sensor so that a
good reading is never 0, and treat 0 as a fault.
