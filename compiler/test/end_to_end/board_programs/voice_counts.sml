(* Counts what arrives of each voice that voice_sends says: how many of its 133 blocks the
   first time, how many the second, and how many neither time, which a listener would hear as
   silence.  And the number that comes behind each, which is a text's way. *)
val parts = 133

datatype packet = Nothing | Block of int * int * int

fun next voice =
  case Packet.takeBlock (voice, fn packet =>
         case packet of
           <<number:i32le, _:u8, part:u8, _:u8, _:u8, time:u8, _:bytes>> =>
             Block (number, U8.toInt part, U8.toInt time)
         | _ => Nothing) of
    Ok packet => packet
  | Err Packet.TakeBlock.Empty => Nothing

fun sum (times, isSo) = Array.foldl (fn (seen, count) => if isSo seen then count + 1 else count) 0 times

fun say (voice, times) =
  Log.line (String.concat
    ["voice ", Int.toString voice, ": ",
     Int.toString (sum (times, fn seen => seen = 1 orelse seen = 3)), " the first time, ",
     Int.toString (sum (times, fn seen => seen = 2 orelse seen = 3)), " the second, ",
     Int.toString (sum (times, fn seen => seen = 0)), " never, of ", Int.toString parts])

(* The blocks of a voice, each place with the times at which it came: 1, 2 or 3 for both. *)
fun count (voice, number, times, quiet) =
  if quiet = 30 then ()
  else
    case next voice of
      Nothing => (Process.sleep (Time.fromMilliseconds 10); count (voice, number, times, quiet + 1))
    | Block (its, part, time) =>
        ( if its = number andalso part < parts andalso (time = 1 orelse time = 2)
             andalso Array.sub (times, part) <> time andalso Array.sub (times, part) <> 3
          then Array.update (times, part, Array.sub (times, part) + time)
          else ()
        ; count (voice, number, times, 0) )

fun run (given as (radio, voice), voices) =
  ( case Radio.heard radio of
      SOME (Radio.Number number) => Log.line ("the number " ^ Int.toString number)
    | _ => ()
  ; case next voice of
      Nothing => (Process.sleep (Time.fromMilliseconds 10); run (given, voices))
    | Block (number, part, time) =>
        let val times = Array.array (parts, 0) in
          if part < parts andalso (time = 1 orelse time = 2) then Array.update (times, part, time) else ();
          count (voice, number, times, 0);
          Packet.dropVoice (voice, U32.fromInt number);
          say (voices + 1, times);
          run (given, voices + 1)
        end )

fun main {radio : Radio.radio, voice : Packet.voice} = (Log.line "counts"; run ((radio, voice), 0))
