# Where north is

A BBC micro:bit V2 has a compass inside. This program makes its 25 LEDs a needle: it points north, while you turn the board
under it. Nothing is wired. It is [`examples/needle`](../../examples/needle/needle.sml):

```toml
# On a BBC micro:bit V2, whose LEDs, motion sensor and compass these are.  Nothing is wired.
libraries = ["compass", "grid"]

# The two sensors of the compass, in one part on the wires inside the board.
[devices]
motion = { at = "INTERNAL", address = 0x19 }
magnet = { at = "INTERNAL", address = 0x1E }

# The five rows and five columns of the LEDs, for Grid.scan.
row1 = "ROW1"
row2 = "ROW2"
row3 = "ROW3"
row4 = "ROW4"
row5 = "ROW5"
col1 = "COL1"
col2 = "COL2"
col3 = "COL3"
col4 = "COL4"
col5 = "COL5"

# The program, which starts in the function main.
[[process]]
entry = "main"

# The process that lights the rows in turn.
[[process]]
entry = "Grid.scan"
name = "screen"
heap_space_bytes = 2048
```

```sml
(* A compass needle.  It points north, while you turn the board under it.

   First the LEDs say TURN ME and show a ring: turn the board over and over in your hand, in
   every direction, until there is a needle.  A board that nobody turns shows the ring for
   good.  The ring comes back while the top edge points straight up or down, and while a
   magnet is near. *)

val ring = Grid.picture ["01110", "10001", "10001", "10001", "01110"]

(* To the top edge first, and then round to the right, an eighth of a turn each. *)
val needles = Vector.fromList
  [ Grid.picture ["00100", "00100", "00100", "00000", "00000"]
  , Grid.picture ["00001", "00010", "00100", "00000", "00000"]
  , Grid.picture ["00000", "00000", "00111", "00000", "00000"]
  , Grid.picture ["00000", "00000", "00100", "00010", "00001"]
  , Grid.picture ["00000", "00000", "00100", "00100", "00100"]
  , Grid.picture ["00000", "00000", "00100", "01000", "10000"]
  , Grid.picture ["00000", "00000", "11100", "00000", "00000"]
  , Grid.picture ["10000", "01000", "00100", "00000", "00000"] ]

(* The board's top edge is so many degrees to the right of the north, so the north is as
   many to the left of it.  Half of an eighth more, 22, makes the nearest needle of it. *)
fun needle heading = Vector.sub (needles, (360 - heading + 22) mod 360 div 45)

fun run compass =
  ( ignore (Grid.show (Services.screen,
      case Compass.heading compass of
        SOME heading => needle heading
      | NONE => ring))
  ; Process.sleep (Time.fromMilliseconds 100)
  ; run compass )

fun main {motion : I2c.device, magnet : I2c.device} =
  ( ignore (Grid.scroll (Services.screen, "TURN ME"))
  ; run (Compass.start (motion, magnet)) )
```

`Compass.start (motion, magnet)` makes a compass of the two sensors, which has learned nothing yet. It talks to neither:
the first `Compass.heading` does. Make it once, and keep it.

`Compass.heading compass` says where the top edge of the board points, the one with the logo, as on a map: in degrees
from north to the right.

| It gives | The top edge points |
|---|---|
| `SOME 0` | North |
| `SOME 90` | East |
| `SOME 180` | South |
| `SOME 270` | West |
| `NONE` | It does not know ([why](#when-it-says-none)) |

The board need not lie flat. The sensor beside the compass feels which way is down, and the library reckons with it.

**Tried:** the program was run beside a made-up sensor. No board has run it yet.

## First turn the board

The board's own metal and the magnet of its loudspeaker are a field too, which can be stronger than the earth's. The library
learns it while you turn the board: that field turns with the board, and the earth's does not.

Take the board in your hand and turn it over and over, in every direction, as if you looked at each of its sides and edges.
That takes ten to twenty seconds. Until then `Compass.heading` gives `NONE`. Turning it round on the table is not enough.

- **Ask often**, some ten times a second. The library learns at each call and at no other time.
- **It goes on learning** as long as your program asks. The first answers can be ten degrees off and more, and a few more
  turns mend that.
- **It is learned again after each start.** Nothing is kept.
- A program whose board nobody ever turns gets `NONE` for good. So say on the LEDs what you wait for, as the example does
  with `TURN ME` and the ring.

## When it says NONE

- The board was not turned enough yet, or only round and round on the table.
- The top edge points nearly straight up or down. Such a way is no direction on a map.
- **A strong magnet is near**: a loudspeaker, headphones, a telephone, the lid of a laptop. Take the board away from it. If
  the needle does not come back by itself, turn the board over and over again. A weaker one, or the same from further away,
  gives no `NONE` but a wrong direction, as with every compass.
- The board is shaken or falls.
- A sensor does not answer. The log says a line once:
  `no LSM303AGR answers: look at its address; a micro:bit may have another motion sensor`. The library goes on asking.

## How right it is

- **It is the magnetic north**, and the map's is a little beside it: by a few degrees in much of Europe, and by twenty and
  more in some places. A compass needle and a telephone's compass without its place show the magnetic one too.
- A few degrees off are usual. The sensor that feels which way is down is itself often two degrees off, and where the
  earth's field goes steeply down, as in Europe and North America, that becomes four or five.
- Iron bends the field: a table with steel legs, a heater, a wall of concrete. Two places of one room can differ.

**What it stands on:** two sensors on the two wires inside the board, which a program can also read
[by their registers](i2c.md#a-parts-registers-in-one-call).
