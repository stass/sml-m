(* Sparks on the color LED of a board.

   Every half second a new spark is lit: red, green, blue, and red again.  Each
   is a process of its own that begins bright, burns down and ends, and at most
   four burn at once.  The LED shows the light of all of them together.

   Every fifth spark is badly made: halfway down it makes a mistake.  That ends
   it, and it alone.  The others burn on. *)

(* What main is told.  A spark has a number, by which main knows it. *)
datatype message =
    Next                (* it is time for another spark *)
  | Glow of int * int   (* the spark of this number is so bright now *)
  | Out of int          (* the spark of this number has ended, however it did *)


(* One spark: say how bright it is, wait, and go on a little darker.  Nobody can
   divide by 0, so a spark with a flaw of 22 ends when it has burned down to 22.
   A flaw of 0 does no harm: a spark that is dark has ended already. *)
fun burn (spark, bright) =
  if bright = 0 then ()
  else
    let val {number, flaw, lamp} = spark in
      Process.send (lamp, Glow (number, bright));
      Process.sleep (Time.fromMilliseconds 50);
      ignore (60 div (bright - flaw));
      burn (spark, bright - 1)
    end

(* The process of a spark starts here, with what main hands it: its number, its
   flaw and whom to tell. *)
fun spark (given, _) = burn (given, 44)


(* The light of all sparks of one color. *)
fun light (color, sparks) =
  List.foldl
    (fn ((number, bright), sum) =>
      if number mod 3 = color then sum + bright else sum)
    0 sparks

fun show (led, sparks) =
  let
    val red = light (0, sparks)
    val green = light (1, sparks)
    val blue = light (2, sparks)
  in
    ColorLed.set (led, 0, Color.rgb (red, green, blue));
    ColorLed.show led
  end

(* Keeps the list of the sparks that burn, each with its number and how bright
   it is.  A spark is on the list until main is told that its process ended. *)
fun run (led, inbox, number, sparks) =
  case Process.receive inbox of
    Next =>
      let
        val flaw = if number mod 5 = 4 then 22 else 0
        val given = {number = number, flaw = flaw, lamp = Process.self inbox}
      in
        case Process.spawn (spark, given) of
          Ok process =>
            (Process.monitor (process, inbox, Out number);
             run (led, inbox, number + 1, (number, 0) :: sparks))
        | Err _ => run (led, inbox, number, sparks)   (* four burn already *)
      end
  | Glow (which, bright) =>
      let
        fun change (n, old) = if n = which then (n, bright) else (n, old)
        val sparks = List.map change sparks
      in
        show (led, sparks);
        run (led, inbox, number, sparks)
      end
  | Out which =>
      let val sparks = List.filter (fn (n, _) => n <> which) sparks in
        show (led, sparks);
        run (led, inbox, number, sparks)
      end

fun main ({led : ColorLed.strip}, inbox) =
  (Process.sendEvery (inbox, Time.fromMilliseconds 500, Next);
   run (led, inbox, 0, []))
