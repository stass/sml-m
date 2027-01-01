(* The first sounds of a T-Deck, with no library, for an ear and for a meter at the pads: a
   tone of 440 hertz for a second three times, each twice as loud as the one before, and
   silence behind each.  The first is quiet, a sixteenth of the full scale. *)

(* A level and its opposite as the samples that say them, and a name for both. *)
val quiet = ("a sixteenth", 0xbf, 0x3f)
val louder = ("an eighth", 0xaf, 0x2f)
val loudest = ("a quarter", 0x9f, 0x1f)

(* The samples of a square wave from number n on, as many as a block takes. *)
fun put (w, n, left, (name, high, low)) =
  if left = 0 then Ok ()
  else
    let
      val sample = if n * 880 div 16000 mod 2 = 0 then high else low
    in
      case Buffer.buildInto (w, <<(U8.fromInt sample):u8>>) of
        Ok () => put (w, n + 1, left - 1, (name, high, low))
      | Err why => Err why
    end

fun send (speaker, n, count, level) =
  case Samples.send (speaker, fn w => put (w, n, count, level)) of
    Ok () => ()
  | Err _ => (Process.sleep (Time.fromMilliseconds 8); send (speaker, n, count, level))

fun tone (speaker, n, level) =
  if n = 16000 then ()
  else
    let
      val count = Int.min (16000 - n, 512)
    in
      send (speaker, n, count, level); tone (speaker, n + count, level)
    end

fun rest speaker =
  case Samples.over speaker of
    Ok () => ()
  | Err _ => (Process.sleep (Time.fromMilliseconds 8); rest speaker)

fun play (speaker, (name, high, low)) =
  ( Log.line ("440 hertz at " ^ name ^ " of the full scale")
  ; tone (speaker, 0, (name, high, low))
  ; rest speaker
  ; Log.line "silence"
  ; Process.sleep (Time.fromSeconds 2) )

fun main {speaker : Samples.output} =
  ( play (speaker, quiet)
  ; play (speaker, louder)
  ; play (speaker, loudest)
  ; Log.line "done" )
