(* Flames on a panel of 64 by 32 color LEDs.

   Two processes run at once.  One is the fire.  The other makes a mistake
   every few seconds, and the fire burns on beside it. *)

datatype message = Tick

val width = 64
val height = 32
val pixels = width * height

(* The color of a heat from 0 to 255: black, dark red, orange, then a
   warm yellow.  Full power would be glaring, so red ends at 170 and green
   at 110. *)
fun color heat =
  Color.rgb (Int.min (170, 2 * heat - 20),
             Int.min (110, (heat - 70) * 3 div 4), 0)

(* The next in a row of numbers from 0 to 65535 that looks like chance. *)
fun next number = (number * 25173 + 13849) mod 65536


(* Every LED has a heat.  The heats lie in one array, row after row from
   the top, so the place below place i is i + width.  Below the last row that
   you see lies one more, the embers, which keep the fire going. *)

(* Heat rises.  An LED takes the mean of the three places below it, the
   middle one counted twice, and loses a little by chance on the way.  That
   makes tongues.  At the sides of the panel a neighbor belongs to another
   row; the eye does not notice. *)
fun rise (panel, colors, heats, i, number) =
  if i = pixels then number
  else
    let
      val below = i + width
      val warmth = Array.sub (heats, below - 1)
        + 2 * Array.sub (heats, below) + Array.sub (heats, below + 1)
      val loss = number div 2048  (* 0 to 31, of the sum of four heats *)
      val heat = Int.max (0, (warmth - loss) div 4)
    in
      Array.update (heats, i, heat);
      ColorLed.set (panel, i, Array.sub (colors, heat));
      rise (panel, colors, heats, i + 1, next number)
    end

(* Each ember grows a little hotter or colder, by chance. *)
fun glow (heats, i, number) =
  if i = pixels + width then number
  else
    let
      val change = number div 410 - 80  (* from ~80, 80 below 0, to 79 *)
      val heat = Array.sub (heats, i) + change
    in
      Array.update (heats, i, Int.max (0, Int.min (255, heat)));
      glow (heats, i + 1, next number)
    end

(* At each tick comes a new picture. *)
fun burn (panel, inbox, colors, heats, number) =
  case Process.receive inbox of
    Tick =>
      let
        val number = glow (heats, pixels, number)
        val number = rise (panel, colors, heats, 0, number)
      in
        ColorLed.show panel;
        burn (panel, inbox, colors, heats, number)
      end

(* Thirty pictures a second.  The array has a heat for each LED and each
   ember, and one place more, because the last LED looks below and to its
   right. *)
fun flames ({panel : ColorLed.strip}, inbox) =
  (Process.sendEvery (inbox, Time.fromMilliseconds 33, Tick);
   burn (panel, inbox, Array.tabulate (256, color),
         Array.array (pixels + width + 1, 0), 1))


(* This process counts down and divides by each number.  Nobody can divide
   by 0, so it ends there, and it alone.  flames.toml asks for it to be
   started again. *)

fun share left =
  (Process.sleep (Time.fromMilliseconds 1000);
   ignore (60 div left);
   share (left - 1))

fun careless () = share 3
