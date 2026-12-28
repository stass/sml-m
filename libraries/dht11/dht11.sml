(* Dht11: the sensor of temperature and humidity of that name, on a line of pulses
   without a trigger. *)
structure Dht11 :> sig
  (* NoAnswer: no sensor answers: the wiring, or a sensor that is not ready yet.
     Unexpected: something answers, and it is no reading of a DHT11, or was not heard
     whole.  A later reading may be right. *)
  datatype error = datatype Dht.error

  (* The temperature in thousandths of a degree Celsius, from ~20000 to 60000, and the
     humidity in thousandths of a percent, from 5000 to 100000, in whole percents.  The
     sensor wants a second before its first reading and two between two, or five by one
     sheet.  A call takes up to some 70 thousandths of a second, and longer while
     another line has the recorder or behind an exchange of the program's own. *)
  val read : Pulse.line -> ({temperature : int, humidity : int}, error) result
end = struct
  datatype error = datatype Dht.error

  val pulse = 20000              (* microseconds; the sensor's least is 18000, its most 30000 *)

  (* Whole percents and a byte of 0, then whole degrees and their tenths, whose highest
     bit says that the temperature is below zero. *)
  fun reading (humidity, temperature) =
    let
      val percents = humidity div 256
      val last = temperature mod 256
      val tenths = last mod 128
      val size = temperature div 256 * 1000 + tenths * 100
      val degrees = if last >= 128 then ~size else size
    in
      if humidity mod 256 <> 0 orelse percents < 5 orelse percents > 100
        orelse tenths > 9 orelse degrees < ~20000 orelse degrees > 60000
      then NONE
      else SOME {temperature = degrees, humidity = percents * 1000}
    end

  fun read line = Dht.read (line, pulse, reading)
end
