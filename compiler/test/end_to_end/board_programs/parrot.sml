(* Says each voice again a second after the other board is done with it, for a board without a
   microphone and without a loudspeaker, in one of five ways: as it came, with some of its blocks
   left out, or behind a stranger's packets.  Ten in a row are more than a quarter of a voice of
   less than 1.2 seconds, of which a listener then hears nothing.  A press of the button is the next way, and a number from another
   board names one.  The light then flashes as often as the way's number says, and for way 0 not
   at all. *)
val ways = Vector.fromList
  [ "as it came"
  , "every tenth block left out of the first round"
  , "every tenth block left out of both rounds"
  , "ten blocks in a row left out of both rounds, in the middle"
  , "behind a stranger" ]

fun pause milliseconds = Process.sleep (Time.fromMilliseconds milliseconds)

fun isLeftOut (way, round, part, parts) =
  case way of
    1 => round = 1 andalso part mod 10 = 9
  | 2 => part mod 10 = 9
  | 3 => part >= parts div 2 andalso part < parts div 2 + 10
  | _ => false

fun put (voice, number, part, parts, block) =
  case Packet.sendBlock (voice, fn room =>
         Buffer.buildInto (room,
           <<number:i32le, 0:u8, (U8.fromInt part):u8, (U8.fromInt parts):u8, 4:u8, block:bytes>>)) of
    Ok () => ()
  | Err _ => (pause 5; put (voice, number, part, parts, block))

fun newNumber () = Random.below 2147483647

(* The count of the blocks, but 255 at the most, which is all that a message can have. *)
fun partsOf said = Int.min (List.length (Sound.blocks said), 255)

val noise = Bytes.tabulate (124, fn _ => 0wx77)

fun sayAgain (voice, way, number, said) =
  let
    val blocks = Sound.blocks said
    val parts = partsOf said
    (* A stranger who takes the voice's number in the middle of it, but not its count. *)
    fun meddle part =
      if way = 4 andalso part = 11 then
        put (voice, number, part, if parts = 255 then 254 else parts + 1, noise)
      else ()
    fun from (_, _, []) = ()
      | from (round, part, block :: rest) =
          if part = parts then ()
          else
            ( if round = 1 then meddle part else ()
            ; if isLeftOut (way, round, part, parts) then () else put (voice, number, part, parts, block)
            ; from (round, part + 1, rest) )
  in
    from (1, 0, blocks); from (2, 0, blocks)
  end

(* What no board sends that has a voice to say: a message of nothing, one that is no block of a
   codec, the last part of a long one and no other, and for five seconds the same block of a
   message that never becomes whole. *)
fun stranger voice =
  let
    val endless = newNumber ()
    fun again 0 = ()
      | again left = (put (voice, endless, 0, 200, noise); again (left - 1))
  in
    put (voice, newNumber (), 0, 1, Bytes.empty);
    put (voice, newNumber (), 0, 1, Bytes.tabulate (7, fn _ => 0wx77));
    put (voice, newNumber (), 254, 255, noise);
    again 500
  end

fun flash (_, 0) = ()
  | flash (lamp, times) =
      (Pin.set (lamp, false); pause 150; Pin.set (lamp, true); pause 250; flash (lamp, times - 1))

(* The way from now on. *)
fun goTo (lamp, way) =
  ( Log.line (String.concat ["way ", Int.toString way, ": ", Vector.sub (ways, way)])
  ; flash (lamp, way)
  ; way )

fun chosen (radio, lamp, finger, way) =
  if Button.pressed finger then goTo (lamp, (way + 1) mod Vector.length ways)
  else
    case Radio.heard radio of
      SOME (Radio.Number number) =>
        if number >= 0 andalso number < Vector.length ways then goTo (lamp, number) else way
    | _ => way

fun answer (voice, way, said) =
  ( Log.line (String.concat ["heard ", Int.toString (partsOf said), " blocks"])
    (* A voice can be whole at the end of its first round.  The other board then still says it
       a second time, a block each hundredth of a second, and hears nobody. *)
  ; pause (1000 + 10 * partsOf said)
  ; if way = 4 then stranger voice else ()
  ; sayAgain (voice, way, newNumber (), said)
  ; Log.line "said them again" )

fun run (given as {voice, radio, button, lamp}, finger, way) =
  let
    val finger = Button.step (finger, Button.down button)
    val way = chosen (radio, lamp, finger, way)
  in
    case Voice.heard (voice, 7700) of
      SOME said => answer (voice, way, said)
    | NONE => pause 10;
    run (given, finger, way)
  end

fun main (given : {voice : Voice.radio, radio : Radio.radio, button : Pin.input, lamp : Pin.output}) =
  ( Pin.set (#lamp given, true)
  ; Log.line "a parrot"
  ; run (given, Button.released, goTo (#lamp given, 0)) )
