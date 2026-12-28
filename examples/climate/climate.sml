(* The room's temperature and humidity, every five seconds. *)
fun run climate =
  ( Process.sleep (Time.fromSeconds 5)
  ; case Dht22.read climate of
      Ok {temperature, humidity} =>
        Log.line (Int.toString (Int.quot (temperature, 1000)) ^ " C, " ^ Int.toString (humidity div 1000) ^ " %")
    | Err Dht22.NoAnswer => Log.line "no sensor answers"
    | Err Dht22.Unexpected => Log.line "the reading did not check"
  ; run climate )

fun main ({climate : Pulse.line}, _) = run climate
