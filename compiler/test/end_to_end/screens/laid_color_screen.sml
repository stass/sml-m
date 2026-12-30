(* Things over one another on the color screen that the app runners play: every dot of the
   glass against the rule for one dot, and those beside the rectangle that is drawn against
   what was there.  The library draws so for no program yet, so this one is built with a copy
   that has one more function, Screen.lay.  A wrong dot is a fault.

   THINGS *)

fun holds true = ()
  | holds false = General.unreachable ()

fun done outcome = holds (case outcome of Ok () => true | Err _ => false)
fun answers (outcome, wanted : Screen.error) = holds (case outcome of Err error => error = wanted | Ok () => false)

type devices = {bus : Spi.device, command : Pin.output}

fun finish (bus, take : local (local bytes -> bool)) =
  case Spi.answer (bus, take) of
    Ok right => holds right
  | Err Spi.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); finish (bus, take))
  | Err _ => General.unreachable ()

fun asked ({bus, command} : devices, wanted, bytes : bytes, take : local (local bytes -> bool)) =
  ( holds (case Spi.exchange (bus, wanted, fn room => (Pin.set (command, false); Buffer.buildInto (room, <<bytes:bytes>>))) of
             Ok () => true | Err _ => false)
  ; finish (bus, take) )

val across = 40
val high = 30
val glass = {width = 40, height = 30, left = 0, top = 0, turn = 0, inverted = false, blueFirst = false}
val whole = (0, 0, across, high)

(* The two bytes of a color: its upper five, six and five bits. *)
fun asSent color =
  let fun part (right, least) = U32.toInt (U32.andb (U32.shiftRight (color, right), 0wxFF)) div least
  in U16.fromInt (part (0w16, 8) * 2048 + part (0w8, 4) * 32 + part (0w0, 8)) end

(* The glass as a person sees it: these things in the rectangle, and else one color. *)
fun shows (devices, things, (left, top, width, height), around) =
  List.app (fn y =>
      let
        fun color x =
          if x >= left andalso x < left + width andalso y >= top andalso y < top + height then dotOf (things, x, y) else around
        val right = Bytes.concatHeap (List.tabulate (across, fn x => let val dot = asSent (color x) in Bytes.buildHeap <<dot:u16>> end))
      in
        asked (devices, 1 + 2 * across, Bytes.buildHeap <<0xF1:u8, 0:u8, (U16.fromInt y):u16>>, fn reply =>
          Bytes.sub (reply, 0) = 0w1 andalso Bytes.equal (Bytes.slice (reply, 1, 2 * across), right))
      end)
    (List.tabulate (high, fn y => y))

fun lay (screen, (left, top, width, height), things) = Screen.lay (screen, left, top, width, height, things)

fun main (devices : devices) =
  let
    val screen = Screen.createColor (glass, devices)
    val () = answers (lay (screen, whole, []), Screen.Unexpected)
    val screen = case Screen.start screen of Ok screen => screen | Err _ => General.unreachable ()

    (* So many rounds, each with things of its own, over a glass of a color of its own. *)
    fun rounds (_, 0) = ()
      | rounds (seed, left) =
          let
            val column = below (seed, across)
            val row = below (after seed, high)
            val seed = after (after seed)
            val area =
              if left mod 5 = 0 then whole
              else (column, row, 1 + below (seed, across - column), 1 + below (after seed, high - row))
            val things = thingsOf (after seed, 1 + left mod 6, area, left mod 7)
            val around = colorOf (left, 6)
          in
            done (Screen.show (screen, 0, 0, Screen.box (across, high, around)))
          ; done (lay (screen, area, things))
          ; shows (devices, things, area, around)
          ; rounds (after (after (after seed)), left - 1)
          end
    val () = rounds (1701, 84)

    (* A dark color covers a bright dot, a black dot does not, and the last thing is on top. *)
    val dark = Color.rgb (0, 0, 9)
    val sheet = Screen.box (30, 24, Color.rgb (200, 30, 90))
    val holes = Screen.picture (List.tabulate (9, fn y => if y mod 2 = 0 then "101010101" else "010101010"))
    val () = List.app (fn things => (done (lay (screen, whole, things)); shows (devices, things, whole, 0w0)))
      (tallThings (Color.rgb (255, 255, 255), dark) @
      [ [], [(3, 3, sheet), (5, 4, Screen.colors (dark, 0w0, holes)), (20, 5, holes), (30, 1, Screen.box (4, 40, 0w0))]
      , [(20, 5, holes), (3, 3, sheet)], [(5, 4, holes), (6, 4, holes)]
      , [(5, 4, holes), (6, 4, Screen.colors (dark, 0w0, holes))]
      , [(3, 3, sheet), (8, 9, Screen.box (3, 3, dark)), (9, 7, holes)] ])

    (* The bus fails within the dots: nothing is known then, and nothing sent before a start. *)
    val () = asked (devices, 0, Bytes.buildHeap <<0xF0:u8, 0x87:u8, 3:u8, 0:u8>>, fn _ => true)
    val () = answers (lay (screen, whole, []), Screen.Bus)
    val () = answers (lay (screen, whole, []), Screen.Unexpected)
    val () = done (Result.map ignore (Screen.start screen))
    val little = [(20, 11, holes)]
  in
    done (lay (screen, (16, 8, 16, 16), little)); shows (devices, little, whole, 0w0)
  end
