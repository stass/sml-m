(* Sends ten voices of four seconds, one each five seconds, with nobody's voice in them: 133
   blocks of 124 bytes, twice, each of whose bytes says which time it is.  Behind each goes a
   number, which is how many voices it has sent.  voice_counts on another board counts both. *)
val parts = 133

fun put (voice, number, part, time) =
  case Packet.sendBlock (voice, fn room =>
         Buffer.buildInto (room,
           <<number:i32le, 0:u8, (U8.fromInt part):u8, (U8.fromInt parts):u8, 4:u8,
             (Bytes.tabulate (124, fn _ => U8.fromInt time)):bytes>>)) of
    Ok () => ()
  | Err _ => (Process.sleep (Time.fromMilliseconds 5); put (voice, number, part, time))

fun round (voice, number, part, time) =
  if part = parts then () else (put (voice, number, part, time); round (voice, number, part + 1, time))

fun run (_, _, 10) = Log.line "sent them all"
  | run (radio, voice, sent) =
      let val number = Random.below 2147483647 in
        Process.sleep (Time.fromMilliseconds 2300);
        Log.line ("voice " ^ Int.toString (sent + 1) ^ " begins");
        round (voice, number, 0, 1);
        round (voice, number, 0, 2);
        Radio.sendNumber (radio, sent + 1);
        Log.line ("voice " ^ Int.toString (sent + 1) ^ " is handed over");
        run (radio, voice, sent + 1)
      end

fun main {radio : Radio.radio, voice : Packet.voice} = run (radio, voice, 0)
