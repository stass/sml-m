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
