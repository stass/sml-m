# 3. A change, and a mistake

At the end of this page the light beats like a heart: two short flashes, a rest, and again. You also
know what a mistake looks like, since everybody makes them.

## Steps of your own

For two flashes you could write the four steps twice. It is less work to give one flash a name, and
to use the name twice. Open the program again,

```sh
cd ~/blink
nano blink.sml
```

delete everything in it, and write this. In `nano`, Control and K deletes a whole line.

```sml blink.sml
(* Lights the LED for a moment, and leaves it dark for as long. *)
fun flash (led, time) =
  (Pin.set (led, true);
   Process.sleep (Time.fromMilliseconds time);
   Pin.set (led, false);
   Process.sleep (Time.fromMilliseconds time))

(* Two short flashes, a rest, and again. *)
fun beat led =
  (flash (led, 100);
   flash (led, 100);
   Process.sleep (Time.fromMilliseconds 600);
   beat led)

fun main {led : Pin.output} = beat led
```

`flash` works on two things: the pin, and a `time`. Where it is used, `flash (led, 100)`, the number `100`
takes the place of `time`.

```sh
smlm run
```

The light beats. Press Control and C.

## A mistake

Make one on purpose. Take one letter out of `flash`, in the first of the two lines that use it:

```sml from
  (flash (led, 100);
   flash (led, 100);
```

```sml to
  (flsh (led, 100);
   flash (led, 100);
```

```sh
smlm run
```

```text
smlmc build: blink.sml:10:4: there is no name `flsh` here: did you mean `flash`?
10 |   (flsh (led, 100);
        ^^^^
```

Nothing is broken, and the light goes on beating: a program with a mistake never reaches the board. The
message has four parts:

| Part | What it says |
|---|---|
| `smlmc build:` | Who speaks: the part of SMLMicro that reads your program |
| `blink.sml:10:4:` | Where: in the file `blink.sml`, line 10, at the fourth place, blanks counted |
| `there is no name ...` | What is wrong, and often what you may have meant |
| the last two lines | The line itself, with a mark under the place |

Put the letter back:

```sml from
  (flsh (led, 100);
```

```sml to
  (flash (led, 100);
```

## A mistake that shows further down

Now forget the `)` at the end of `beat`:

```sml from
   Process.sleep (Time.fromMilliseconds 600);
   beat led)
```

```sml to
   Process.sleep (Time.fromMilliseconds 600);
   beat led
```

```sh
smlm run
```

```text
smlmc build: blink.sml:15:1: syntax error: `fun` is not expected here: a `)` is missing, for the `(` at 10:3 is still open
15 | fun main {led : Pin.output} = beat led
     ^^^
```

The mark is on line 15, where nothing is wrong. Only there did it become clear that something was
missing. So **look at the marked place first, and then at the lines above it**. This message helps: the
parenthesis that is still open stands on line 10. Put the `)` back:

```sml from
   Process.sleep (Time.fromMilliseconds 600);
   beat led
```

```sml to
   Process.sleep (Time.fromMilliseconds 600);
   beat led)
```

## The other mistakes that everybody makes

| You wrote | What the message says |
|---|---|
| `Pin.Set` | `` `Pin` has no `Set`: did you mean `Pin.set`? `` Large and small letters are different |
| no `;` at the end of a step | ``a `;` is probably missing after it`` |
| `Milliseconds 2.5` | ``an int is a whole number, written without a point`` |

Run the program once more, now that it is whole again:

```sh
smlm run
```

Next: [A button](4-a-button.md)
