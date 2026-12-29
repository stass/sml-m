(* A lamp that goes on when it gets dark.  Between the two numbers it stays as it is, so
   that it does not flicker at dusk. *)
val dark = 50
val bright = 80

fun run (light, lamp) =
  let val lux = Veml7700.lux light in
    if lux < dark then Pin.set (lamp, true)
    else if lux > bright then Pin.set (lamp, false)
    else ();
    run (light, lamp)
  end

fun main {light : Veml7700.sensor, lamp : Pin.output} = run (light, lamp)
