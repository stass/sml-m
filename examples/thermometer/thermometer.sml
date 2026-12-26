(* A thermometer that a phone reads, and is told of when it changes. *)

datatype message = Tick

(* The chip's temperature comes in thousandths of a degree. The value is in
   hundredths: two bytes, the low one first. *)
fun measure (sensor, temperature, inbox) =
  case Process.receive inbox of
    Tick =>
      let val t = I16.fromInt (Temperature.read sensor div 10) in
        ignore (Bluetooth.write (temperature, Bytes.buildHeap <<t:i16le>>));
        measure (sensor, temperature, inbox)
      end

fun main ({sensor : Temperature.sensor, temperature : Bluetooth.characteristic}, inbox) =
  ( Process.sendEvery (inbox, Time.fromSeconds 1, Tick)
  ; measure (sensor, temperature, inbox) )
