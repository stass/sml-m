(* The DHT22 that the app runners play, by the plain readings of the library that ships:
   each waits for the sensor's next answer that is a reading, and is one number of it, to
   the nearest whole one.  A wrong one ends the process. *)
fun is (found : int, wanted) = if found = wanted then () else General.unreachable ()

fun main ({climate : Dht22.sensor}, _) =
  ( is (Dht22.celsius climate, 35)
  ; is (Dht22.fahrenheit climate, 95)       (* 35.1, behind no answer and three others *)
  ; is (Dht22.percent climate, 66)          (* 65.8, behind lost times *)
  ; is (Dht22.celsius climate, ~10)         (* ~10.1, behind a wrong sum *)
  ; is (Dht22.fahrenheit climate, 176)      (* 80 *)
  ; is (Dht22.fahrenheit climate, ~40) )    (* ~40, behind two beyond the ranges *)
