(* The room's temperature and humidity on a small screen.  For degrees Celsius write
   celsius in the place of fahrenheit, and C in the place of F. *)
fun words climate =
  Int.toString (Dht11.fahrenheit climate) ^ " \u00B0F\n" ^ Int.toString (Dht11.percent climate) ^ " %"

fun run (climate, screen) =
  ( Screen.print (screen, words climate)
  ; run (climate, screen) )

fun main {climate : Dht11.sensor, oled : I2c.device} = run (climate, Screen.create oled)
