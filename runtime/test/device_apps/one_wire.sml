(* A line of pulses with no trigger, whose part shares its one wire, as the app runners
   play it: each reply is read as it came, a pulse and what the wire did behind it.
   How many times it has and what they come to are held to what the part did; a wrong
   one ends the process. *)
fun holds true = ()
  | holds false = General.unreachable ()

(* How many times are in the reply, and all of them together. *)
fun times (reply : local bytes, count, sum) =
  case reply of
    <<time:u16le, rest:bytes>> => times (rest, count + 1, sum + U16.toInt time)
  | _ => (count, sum)

fun pause () = Process.sleep (Time.fromMilliseconds 1)

fun send (dht, pulse, count) =
  case Pulse.exchange (dht, pulse, count) of
    Ok () => ()
  | Err Pulse.Exchange.Busy => (pause (); send (dht, pulse, count))
  | Err Pulse.Exchange.Range => General.unreachable ()

(* The outcome, or NONE where the times were lost. *)
fun outcome dht =
  case Pulse.answer (dht, fn reply => times (reply, 0, 0)) of
    Ok found => SOME found
  | Err Pulse.Answer.Empty => (pause (); outcome dht)
  | Err Pulse.Answer.Lost => NONE

fun answers dht (pulse, asked, wanted) =
  ( send (dht, pulse, asked)
  ; holds (case (outcome dht, wanted) of
             (SOME (count, sum), SOME (times, all)) => count = times andalso sum = all
           | (NONE, NONE) => true
           | _ => false) )

fun main ({dht : Pulse.line}, _) =
  List.app (answers dht)
    [ (2000, 84, SOME (84, 6001))    (* a whole answer: the pulse, and 83 times of the part *)
    , (2000, 84, SOME (1, 2000))     (* no part: the pulse alone *)
    , (2000, 84, SOME (6, 65497))    (* a late one, which the end of the turn cut *)
    , (2000, 84, SOME (2, 2030))     (* the wire held low from the answer on *)
    , (2000, 84, SOME (0, 0))        (* the wire held low for good *)
    , (0, 84, SOME (1, 0))           (* no pulse: the wire was high *)
    , (2000, 3, SOME (3, 2120))      (* no more times than were asked for *)
    , (2000, 84, NONE) ]             (* times that were lost *)
