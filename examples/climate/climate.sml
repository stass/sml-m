(* Says the room's temperature, again and again.  For degrees Celsius write celsius in the
   place of fahrenheit, and for the humidity percent. *)
fun run climate =
  ( Log.line (Int.toString (Dht11.fahrenheit climate) ^ " F")
  ; run climate )

fun main {climate : Dht11.sensor} = run climate
