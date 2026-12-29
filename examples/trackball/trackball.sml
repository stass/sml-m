(* Says a line for each step of a trackball, "up", "down", "left" or "right", and "press"
   for each press of it.

   Nothing is wired: the ball is the T-Deck's own.  A sensor for each direction turns
   its pad from high to low, or back, at each step that way.  The ball's button joins its
   pad to ground while it is pressed, and its contacts bounce: they close and open several
   times in the first thousandths of a second. *)

datatype message = Rolled | Touched | Rested

(* The level that a sensor has now, where the last look found `was`. *)
fun step (sensor, was, word) =
  let val level = Pin.read sensor
  in
    if level <> was then Log.line word else ();
    level
  end

(* What the last look found: the four levels, in the order up, down, left, right, and
   whether the ball was held pressed. *)
fun run (ball as {up, down, left, right, press}, levels as (u, d, l, r), held, inbox) =
  case Process.receive inbox of
    Rolled =>
      run (ball, (step (up, u, "up"), step (down, d, "down"),
                  step (left, l, "left"), step (right, r, "right")), held, inbox)
  | Touched =>  (* the pin is not read, so it tells no more until Rested reads it *)
      ( Process.sendAfter (inbox, Time.fromMilliseconds 20, Rested)
      ; run (ball, levels, held, inbox) )
  | Rested =>
      let val now = not (Pin.read press)
      in
        if now andalso not held then Log.line "press" else ();
        run (ball, levels, now, inbox)
      end

fun main (ball as {up : Pin.input, down : Pin.input, left : Pin.input, right : Pin.input,
                   press : Pin.input}, inbox) =
  ( Process.watch (up, inbox, Rolled)
  ; Process.watch (down, inbox, Rolled)
  ; Process.watch (left, inbox, Rolled)
  ; Process.watch (right, inbox, Rolled)
  ; Process.watch (press, inbox, Touched)
  ; run (ball, (Pin.read up, Pin.read down, Pin.read left, Pin.read right), false, inbox) )
