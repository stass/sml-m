(* Sends a number each half second, sixty of them, and once a second says how many numbers of
   the other board came and the last of them. *)
datatype event = Heard | Half

fun run (given as (radio, self), sent, heard, last) =
  case Process.receive self of
    Heard =>
      (case Radio.heard radio of
         SOME (Radio.Number n) => run (given, sent, heard + 1, n)
       | _ => run (given, sent, heard, last))
  | Half =>
      ( if sent < 60 then Radio.sendNumber (radio, sent + 1) else ()
      ; if sent mod 2 = 0 then
          Log.line (String.concat ["sent ", Int.toString (Int.min (sent, 60)), ", heard ", Int.toString heard,
                                   ", the last was ", Int.toString last])
        else ()
      ; run (given, sent + 1, heard, last) )

fun main ({radio : Radio.radio}, self) =
  ( ignore (Process.watch (radio, self, Heard))
  ; ignore (Process.sendEvery (self, Time.fromMilliseconds 500, Half))
  ; run ((radio, self), 0, 0, 0) )
