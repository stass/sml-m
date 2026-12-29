(* Dht11: the sensor of temperature and humidity of that name, on a line of pulses
   without a trigger. *)
structure Dht11 :> sig
  (* The sensor on its line, as main takes it. *)
  type sensor = Pulse.line

  (* NoAnswer: no sensor answers: the wiring, or a sensor that is not ready yet.
     Unexpected: something answers, and it is no reading of a DHT11, or was not heard
     whole.  A later reading may be right. *)
  datatype error = datatype Dht.error

  (* The temperature in thousandths of a degree Celsius, from ~20000 to 60000, and the
     humidity in thousandths of a percent, from 5000 to 100000, in whole percents.  The
     sensor wants a second before its first reading and two between two, or five by one
     sheet.  A call takes up to some 70 thousandths of a second, and longer while
     another line has the recorder or behind an exchange of the program's own. *)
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

  fun read sensor = Dht.read (sensor, pulse, reading)

  fun explain Dht.NoAnswer = "no DHT11 answers: look at its three wires"
    | explain Dht.Unexpected =
        "the DHT11's answer is not right: look at its wires, and whether it is a DHT22"

  fun measured sensor = Dht.wait (sensor, read, explain)

  fun celsius sensor = let val {temperature, ...} = measured sensor in Dht.whole temperature end
  fun fahrenheit sensor = let val {temperature, ...} = measured sensor in Dht.fahrenheit temperature end
  fun percent sensor = let val {humidity, ...} = measured sensor in Dht.whole humidity end
end
