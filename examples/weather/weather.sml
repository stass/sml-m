(* The temperature, the humidity and the pressure of the air, every ten seconds. *)

(* The nearest whole number to so many thousandths. *)
fun whole thousandths = Int.toString ((thousandths + 500) div 1000)

fun run climate =
  ( case Bme280.read climate of
      Ok {temperature, humidity, pressure} =>
        Log.line (whole temperature ^ " C, " ^ whole humidity ^ " %, " ^ whole pressure ^ " hPa")
    | Err error => Log.line (Bme280.explain error)
  ; Process.sleep (Time.fromSeconds 10)
  ; run climate )

fun main {climate : Bme280.sensor} = run climate
