(* Roll the marble to the light.  Tilt the board, and the marble rolls to the edge that is
   lowest.  Another LED blinks: each time the marble gets there is a point, and the next
   light waits for a shorter time.  The game ends when a light has waited in vain. *)

val dot = Screen.box (1, 1, Color.rgb (255, 255, 255))

(* The way across one LED.  In each frame the marble goes as far as it is pulled, in
   thousandths of the earth's pull: a board tilted by 15 degrees pulls with 259, so the
   marble is on the next LED after 8 frames, a quarter of a second. *)
val led = 2000

(* The marble's way from the left or from the top, which ends at the edges. *)
fun rolled (way, pull) = Int.max (0, Int.min (way + pull, 5 * led - 1))

(* One of the 24 other LEDs, by chance.  They are counted from the marble on, row after row,
   and behind the last one from the first again. *)
fun newLight (x, y) =
  let val place = (5 * y + x + 1 + Random.below 24) mod 25
  in (place mod 5, place div 5) end

(* Starts the board's own motion sensor, once a second until it answers, and says once why
   it does not. *)
fun find sensor = Registers.wait (sensor, Lsm303agr.start, Lsm303agr.explain)

(* One frame, and then the next.  The light waits for so many frames, and it has waited for
   some of them.  When the game is over, this gives the score. *)
fun play (screen, sensor, started, (right, down), light, wait, waited, score) =
  case Lsm303agr.read started of
    (* A sensor that fails may have lost its power.  The game stands still until it is back. *)
    Err _ => play (screen, sensor, find sensor, (right, down), light, wait, waited, score)
  | Ok {x = pullRight, y = pullUp, z = _} =>
      let
        val (right, down) = (rolled (right, pullRight), rolled (down, ~pullUp))
        val (x, y) = (right div led, down div led)
        val (lightX, lightY) = light
        (* The light is on for four frames and off for four. *)
        val lights = if waited mod 8 < 4 then [(lightX, lightY, dot)] else []
      in
        Screen.frame (screen, (x, y, dot) :: lights);
        if x = lightX andalso y = lightY then
          (* The next light waits for nine tenths of the time. *)
          play (screen, sensor, started, (right, down), newLight (x, y),
                wait - wait div 10, 0, score + 1)
        else if waited + 1 = wait then score
        else play (screen, sensor, started, (right, down), light, wait, waited + 1, score)
      end

(* One game after another.  Each begins with the marble in the middle and three seconds for
   the first light.  Behind it the score moves over the LEDs. *)
fun games (screen, sensor) =
  let
    val middle = 2 * led + led div 2
    val score = play (screen, sensor, find sensor, (middle, middle), newLight (2, 2), 90, 0, 0)
  in
    ignore (Grid.scroll (Services.screen, Int.toString score));
    games (screen, sensor)
  end

fun main {sensor : Lsm303agr.sensor} = games (Screen.grid Services.screen, sensor)
