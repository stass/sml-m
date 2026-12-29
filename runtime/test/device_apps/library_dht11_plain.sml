(* The DHT11 that the app runners play, by the plain readings of the library that ships:
   each waits for the sensor's next answer that is a reading, and is one number of it, to
   the nearest whole one.  A wrong one ends the process. *)
fun is (found : int, wanted) = if found = wanted then () else General.unreachable ()

fun main ({climate : Dht11.sensor}, _) =
  ( is (Dht11.celsius climate, 26)
  ; is (Dht11.celsius climate, 27)          (* 26.9, behind no answer and a wrong sum *)
  ; is (Dht11.celsius climate, ~10)         (* ~10.1, behind ten tenths *)
  ; is (Dht11.fahrenheit climate, ~4)       (* ~20 *)
  ; is (Dht11.percent climate, 100)         (* behind two beyond the ranges *)
  ; is (Dht11.percent climate, 33)          (* behind four that are no DHT11's *)
  ; is (Dht11.fahrenheit climate, 80)       (* 26.9: 80.42, and 80.6 were it 27 *)
  ; is (Dht11.fahrenheit climate, 14)       (* ~10.1: 13.82 *)
  ; is (Dht11.percent climate, 5)
  ; is (Dht11.fahrenheit climate, 140) )
