(* What a hand does to the logo and the three rings of a micro:bit, on its LEDs.  While a
   pad is touched the LEDs of its place are lit: the whole top row for the logo, and in the
   bottom row two on the left, the middle one or two on the right for the rings 0, 1 and 2.
   The three rows between light one LED more at each touch, and begin anew behind 15. *)

val places = 15

fun row (lit, text) = if lit then text else "00000"

(* The bottom row: two LEDs, one and two. *)
fun feet (zero, one, two) =
  (if zero then "11" else "00") ^ (if one then "1" else "0") ^ (if two then "11" else "00")

(* The row of so many of the counted touches, from so many on. *)
fun counted (count, from) =
  String.concat (List.tabulate (5, fn place => if from + place < count then "1" else "0"))

fun rows (logo, zero, one, two, count) =
  [ row (logo, "11111"), counted (count, 0), counted (count, 5), counted (count, 10)
  , feet (zero, one, two) ]

fun both (finger, pad) = Button.step (finger, Touch.down pad)

fun more (finger, count) =
  if not (Button.pressed finger) then count else if count = places then 1 else count + 1

fun run (pads as {logo, zero, one, two}, (a, b, c, d), count, shown) =
  let
    val a = both (a, logo)
    val b = both (b, zero)
    val c = both (c, one)
    val d = both (d, two)
    val count = more (d, more (c, more (b, more (a, count))))
    val lit = rows (Touch.down logo, Touch.down zero, Touch.down one, Touch.down two, count)
    val now = String.concat lit
  in
    if now = shown then () else ignore (Grid.show (Services.screen, Grid.picture lit));
    Process.sleep (Time.fromMilliseconds 10);
    run (pads, (a, b, c, d), count, now)
  end

fun main (pads : {logo : Touch.pad, zero : Touch.pad, one : Touch.pad, two : Touch.pad}) =
  let val up = Button.released in
    run (pads, (up, up, up, up), 0, "")
  end
