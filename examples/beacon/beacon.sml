(* A thermometer that sends its reading to whoever listens. Nobody connects. *)

datatype message = Tick

(* The reading is in hundredths of a degree: two bytes, the low one first. *)
fun measure (sensor, reading, inbox) =
  case Process.receive inbox of
    Tick =>
      let val t = I16.fromInt (Temperature.read sensor div 10) in
        ignore (Bluetooth.advertise (reading, Bytes.buildHeap <<t:i16le>>));
        measure (sensor, reading, inbox)
      end

fun main ({sensor : Temperature.sensor, reading : Bluetooth.advertisement}, inbox) =
  ( Process.sendEvery (inbox, Time.fromSeconds 10, Tick)
  ; measure (sensor, reading, inbox) )
