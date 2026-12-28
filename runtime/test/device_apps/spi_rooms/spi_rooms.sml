(* Two parts of one SPI bus by turns, a thousand rooms each way for each, with no part
   wired: every byte that comes in is the level of the bus's data in.  Zeros go out while a
   reply comes in, so a wire from the bus's data out to its data in reads as 0, and no wire
   as 255.  It says which, and lights its lamp if every byte was of that level. *)

val room = 256
val rooms = 2000

datatype msg = Answered

fun ask (part, sent) =
  case Spi.exchange (part, room, fn w => Buffer.buildInto (w, <<sent:bytes>>)) of
    Ok () => ()
  | Err _ => General.unreachable ()

(* The reply's one level, or none for a reply of two or of another length. *)
fun level (reply : bytes) =
  let
    val first = Bytes.sub (reply, 0)
  in
    if Bytes.length reply = room andalso Bytes.all (fn byte => byte = first) reply
    then SOME (U8.toInt first)
    else NONE
  end

fun turn (_, _, _, _, bad, seen, 0) = (bad, seen)
  | turn (part, next, sent, self, bad, seen, left) =
      ( case Process.receive self of
          Answered => ()
      ; case Spi.answer (part, level) of
          Err Spi.Answer.Empty => turn (part, next, sent, self, bad, seen, left)
        | outcome =>
            let
              val came = case outcome of Ok (SOME level) => level | _ => ~1
              val seen = if seen < 0 then came else seen
            in
              ask (next, sent);
              turn (next, part, sent, self,
                if came >= 0 andalso came = seen then bad else bad + 1, seen, left - 1)
            end )

fun main ({first : Spi.device, second : Spi.device, lamp : Pin.output}, self) =
  let
    val sent = Bytes.tabulate (room, fn i => U8.fromInt (i mod 251))
  in
    Process.watch (first, self, Answered);
    Process.watch (second, self, Answered);
    ask (first, sent);
    let
      val (bad, seen) = turn (first, second, sent, self, 0, ~1, rooms)
    in
      Log.line (Int.toString rooms ^ " rooms of " ^ Int.toString seen ^ ", but " ^
        Int.toString bad);
      Pin.set (lamp, bad = 0)
    end
  end
