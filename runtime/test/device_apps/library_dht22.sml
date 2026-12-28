(* The DHT22 that the app runners play, by the library that ships: each of its answers, in
   turn, is the reading or the error that it should be, and what an exchange of the
   program's own left is dropped.  A wrong one ends the process. *)
fun holds true = ()
  | holds false = General.unreachable ()

fun is climate wanted =
  holds (case (Dht22.read climate, wanted) of
           (Ok {temperature, humidity}, Ok (degrees, percent)) =>
             temperature = degrees andalso humidity = percent
         | (Err found, Err error) => found = (error : Dht22.error)
         | _ => false)

(* An exchange of the program's own, and the attempts for which its turn lasts. *)
fun begins climate = holds (Result.isOk (Pulse.exchange (climate, 2001, 84)))
fun ends climate =
  List.app (fn _ => holds (not (Result.isOk (Pulse.exchange (climate, 2001, 84))))) [1, 2, 3]

fun main ({climate : Pulse.line}, _) =
  let
    val () = List.app (is climate)
      [ Ok (35100, 65200)       (* an example of the sheets *)
      , Err Dht22.NoAnswer      (* the pulse alone *)
      , Err Dht22.Unexpected    (* a late answer, cut by the turn's end *)
      , Err Dht22.Unexpected    (* the wire held low from the answer on *)
      , Err Dht22.Unexpected    (* the wire held low for good *)
      , Ok (35100, 65200)
      , Err Dht22.Unexpected    (* times that were lost *)
      , Ok (26900, 65800)
      , Err Dht22.Unexpected    (* the same with a sum that does not fit *)
      , Ok (~10100, 65200)
      , Ok (80000, 100000)      (* the ends of the ranges, each with a step beyond *)
      , Err Dht22.Unexpected
      , Err Dht22.Unexpected
      , Ok (~40000, 0)
      , Err Dht22.Unexpected
      , Err Dht22.Unexpected ]  (* a DHT11's reading *)

    (* The first answer is under way, and then the third is there. *)
    val () = begins climate
    val () = is climate (Err Dht22.NoAnswer)
    val () = (begins climate; ends climate)
    val () = List.app (is climate)
      [Err Dht22.Unexpected, Err Dht22.Unexpected, Ok (35100, 65200)]

    (* The times of the last were lost. *)
    val () = (begins climate; ends climate)
  in
    is climate (Ok (26900, 65800))
  end
