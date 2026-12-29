(* Dht22: the sensor of temperature and humidity of that name, which is also sold as an
   AM2302, on a line of pulses without a trigger. *)
structure Dht22 :> sig
  (* The sensor on its line, as main takes it. *)
  type sensor = Pulse.line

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
  val read : sensor -> ({temperature : int, humidity : int}, error) result

  (* One number of a reading, to the nearest whole one, for a program with nothing else to
     do: degrees Celsius, degrees Fahrenheit, and percents of humidity.  A call waits the
     sensor's two seconds and then for a whole reading, without end.  Where it has to ask
     more than once, it says with Log.line what failed first. *)
  val celsius : sensor -> int
  val fahrenheit : sensor -> int
  val percent : sensor -> int

  (* What to look at, as a line for a person. *)
  val explain : error -> string
end = struct
  type sensor = Pulse.line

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

  fun read sensor = Dht.read (sensor, pulse, reading)

  fun explain Dht.NoAnswer = "no DHT22 answers: look at its three wires, and whether it is a DHT11"
    | explain Dht.Unexpected =
        "the DHT22's answer is not right: look at its wires, and whether it is a DHT11"

  fun measured sensor = Dht.wait (sensor, read, explain)

  fun celsius sensor = let val {temperature, ...} = measured sensor in Dht.whole temperature end
  fun fahrenheit sensor = let val {temperature, ...} = measured sensor in Dht.fahrenheit temperature end
  fun percent sensor = let val {humidity, ...} = measured sensor in Dht.whole humidity end
end
