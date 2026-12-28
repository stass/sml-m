(* Dht22: the sensor of temperature and humidity of that name, which is also sold as an
   AM2302, on a line of pulses without a trigger. *)
structure Dht22 :> sig
  (* NoAnswer: no sensor answers: the wiring, a sensor that is not ready yet, or a
     DHT11, for which the pulse is too short.
     Unexpected: something answers, and it is no reading of a DHT22, or was not heard
     whole.  A later reading may be right. *)
  datatype error = datatype Dht.error

  (* The temperature in thousandths of a degree Celsius, from ~40000 to 80000, and the
     humidity in thousandths of a percent, from 0 to 100000.  The sensor wants two
     seconds before its first reading and between two.  A call takes up to some 70
     thousandths of a second, and longer while another line has the recorder or behind an
     exchange of the program's own. *)
  val read : Pulse.line -> ({temperature : int, humidity : int}, error) result
end = struct
  datatype error = datatype Dht.error

  val pulse = 2000               (* microseconds, of the 1000 to 10000 that all sheets take *)
  val tenth = 100                (* in thousandths *)

  (* Both numbers count tenths, and the highest bit of the temperature says that it is
     below zero. *)
  fun reading (humidity, temperature) =
    let
      val sign = 0x8000
      val degrees = if temperature >= sign then sign - temperature else temperature
    in
      if humidity > 1000 orelse degrees < ~400 orelse degrees > 800 then NONE
      else SOME {temperature = degrees * tenth, humidity = humidity * tenth}
    end

  fun read line = Dht.read (line, pulse, reading)
end
