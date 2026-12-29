(* The DHT11 that the app runners play, by the library that ships: each of its answers, in
   turn, is the reading or the error that it should be.  A wrong one ends the process. *)
fun holds true = ()
  | holds false = General.unreachable ()

fun is climate wanted =
  holds (case (Dht11.read climate, wanted) of
           (Ok {temperature, humidity}, Ok (degrees, percent)) =>
             temperature = degrees andalso humidity = percent
         | (Err found, Err error) => found = (error : Dht11.error)
         | _ => false)

fun main ({climate : Dht11.sensor}, _) =
  List.app (is climate)
    [ Ok (26000, 33000)         (* an example of the sheets *)
    , Err Dht11.NoAnswer        (* the pulse alone *)
    , Err Dht11.Unexpected      (* a sum that does not fit *)
    , Ok (26900, 33000)
    , Err Dht11.Unexpected      (* ten tenths *)
    , Ok (~10100, 33000)
    , Ok (~20000, 5000)         (* the ends of the ranges, each with a step beyond *)
    , Err Dht11.Unexpected
    , Err Dht11.Unexpected
    , Ok (60000, 100000)
    , Err Dht11.Unexpected
    , Err Dht11.Unexpected
    , Err Dht11.Unexpected      (* a second byte that is not 0 *)
    , Err Dht11.Unexpected ]    (* a DHT22's reading *)
