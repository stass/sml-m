(* Bme280: the sensor of temperature, humidity and air pressure of that name, on an I2C
   bus.  Its address is 0x76, or 0x77 where its pad SDO is high. *)
structure Bme280 :> sig
  (* The sensor on its bus, as main takes it. *)
  type sensor = I2c.device

  datatype error = datatype Registers.error

  (* Measures once: the temperature in thousandths of a degree Celsius, from ~40000 to
     85000, the humidity in thousandths of a percent, from 0 to 100000, and the pressure
     of the air in thousandths of a hectopascal, from 300000 to 1100000.  It asks the part
     who it is and sets it up each time, whatever was left in it, and sleeps some 15
     thousandths of a second.  A part that is another is Unexpected and is left as it was,
     and so is a measurement beyond these ranges, or one in which the sensor lost its
     power. *)
  val read : sensor -> ({temperature : int, humidity : int, pressure : int}, error) result

  (* One number of a reading, to the nearest whole one, for a program with nothing else to
     do: degrees Celsius, degrees Fahrenheit, percents of humidity, and hectopascals, which
     are millibars.  A sensor that fails is asked again each second, without end, and the
     call says the first failure with Log.line. *)
  val celsius : sensor -> int
  val fahrenheit : sensor -> int
  val percent : sensor -> int
  val hectopascals : sensor -> int

  (* What to look at, as a line for a person. *)
  val explain : error -> string
end = struct
  type sensor = I2c.device
  datatype error = datatype Registers.error

  val identity = 0wxD0 : u8
  val reset = 0wxE0 : u8
  val humidityControl = 0wxF2 : u8   (* heard at the next write to the control *)
  val control = 0wxF4 : u8
  val trimming = 0wx88 : u8          (* of temperature and pressure, and one of humidity *)
  val measured = 0wxE1 : u8          (* the rest of the trimming values, and the counts *)

  fun float value = F32.fromInt value
  fun signed value = float (I16.toInt value)
  fun unsigned value = float (U16.toInt value)
  fun small value = float (I8.toInt value)

  (* The maker's formulas, over the counts that were measured and the trimming values of
     the part.  Warmth is the temperature in 5120ths of a degree Celsius, which the other
     two are corrected by. *)
  fun warmth (count, t1, t2, t3) =
    let
      val above = float count / 16384.0 - unsigned t1 / 1024.0
      val bend = above / 8.0
    in
      above * signed t2 + bend * bend * signed t3
    end

  (* In pascals.  A part whose first value is 0 gives an infinity or no number. *)
  fun pascals (count, warmth, (p1, p2, p3, p4, p5, p6, p7, p8, p9)) =
    let
      val warm = warmth / 2.0 - 64000.0
      val offset =
        (warm * warm * signed p6 / 32768.0 + warm * signed p5 * 2.0) / 4.0 + signed p4 * 65536.0
      val scale =
        (1.0 + (signed p3 * warm * warm / 524288.0 + signed p2 * warm) / 524288.0 / 32768.0)
        * unsigned p1
      val rough = (float (1048576 - count) - offset / 4096.0) * 6250.0 / scale
    in
      rough
      + (signed p9 * rough * rough / 2147483648.0 + rough * signed p8 / 32768.0 + signed p7) / 16.0
    end

  (* In percents.  Air is never drier than dry nor wetter than wet, and what the formula
     gives beyond them is held to them, as the maker holds it. *)
  fun percents (count, warmth, (h1, h2, h3, h4, h5, h6)) =
    let
      val warm = warmth - 76800.0
      val above = float count - (float h4 * 64.0 + float h5 / 16384.0 * warm)
      val slope =
        signed h2 / 65536.0
        * (1.0 + small h6 / 67108864.0 * warm * (1.0 + float (U8.toInt h3) / 67108864.0 * warm))
      val rough = above * slope
    in
      F32.max (0.0, F32.min (100.0, rough * (1.0 - float (U8.toInt h1) * rough / 524288.0)))
    end

  fun within (value : f32, least, most) = value >= least andalso value <= most

  (* One measurement of each of the three, after which the sensor sleeps. *)
  fun read part =
    let
      val* () = Registers.read (part, identity, 1, fn reply =>
        case reply of <<0x60:u8>> => SOME () | _ => NONE)
      val* () = Registers.write (part, reset, 0wxB6)
      val () = Process.sleep (Time.fromMilliseconds 5)
      val* () = Registers.write (part, humidityControl, 0wx01)
      val* () = Registers.write (part, control, 0wx25)
      val () = Process.sleep (Time.fromMilliseconds 10)
      (* Ones are what a bus gives where nobody answers. *)
      val* ((t1, t2, t3), pressures, h1) = Registers.read (part, trimming, 26, fn reply =>
        case reply of
          <<0xFFFFFFFF:u32, _:bytes>> => NONE
        | << t1:u16le, t2:i16le, t3:i16le,
             p1:u16le, p2:i16le, p3:i16le, p4:i16le, p5:i16le, p6:i16le, p7:i16le, p8:i16le,
             p9:i16le, _:u8, h1:u8 >> =>
            SOME ((t1, t2, t3), (p1, p2, p3, p4, p5, p6, p7, p8, p9), h1)
        | _ => NONE)
      (* Two trimming values of 12 bits share a byte.  The measurement has ended where two
         bits of the status are 0.  Of the counts the first two have 20 bits. *)
      val* (warm, air, wet) = Registers.read (part, measured, 30, fn reply =>
        case reply of
          << h2:i16le, h3:u8, high4:i8, low5:u4, low4:u4, high5:i8, h6:i8, _:u64, _:u24,
             _:u4, 0:u1, _:u2, 0:u1, _:u24,
             pressure:u20, _:u4, temperature:u20, _:u4, humidity:u16be >> =>
            let
              fun joined (high, low) = I8.toInt high * 16 + U8.toInt low
              val h4 = joined (high4, low4)
              val h5 = joined (high5, low5)
              val warm = warmth (U32.toInt temperature, t1, t2, t3)
            in
              SOME
                ( warm
                , pascals (U32.toInt pressure, warm, pressures)
                , percents (U16.toInt humidity, warm, (h1, h2, h3, h4, h5, h6)) )
            end
        | _ => NONE)
      (* A part that lost its power since it was told of the humidity has lost that. *)
      val* () = Registers.read (part, humidityControl, 1, fn reply =>
        case reply of <<_:u5, 1:u3>> => SOME () | _ => NONE)
      val degrees = warm / 5120.0
    in
      if within (degrees, ~40.0, 85.0) andalso within (air, 30000.0, 110000.0)
      then
        Ok
          { temperature = F32.round (degrees * 1000.0)
          , humidity = F32.round (wet * 1000.0)
          , pressure = F32.round (air * 10.0) }
      else Err Unexpected
    end

  fun explain NoAnswer = "no climate sensor answers: look at its four wires, then at its address"
    | explain Bus = "the climate sensor's wires fail: one is loose or touches another"
    | explain Unexpected =
        "the part that answers is no BME280, or loses its power: a BMP280 looks the same"

  fun measured sensor = Registers.wait (sensor, read, explain)

  fun celsius sensor =
    let val {temperature, ...} = measured sensor in Dht.whole temperature end
  fun fahrenheit sensor =
    let val {temperature, ...} = measured sensor in Dht.fahrenheit temperature end
  fun percent sensor =
    let val {humidity, ...} = measured sensor in Dht.whole humidity end
  fun hectopascals sensor =
    let val {pressure, ...} = measured sensor in Dht.whole pressure end
end
