(* Veml7700: the sensor of light of that name, on an I2C bus.  Its address is 0x10. *)
structure Veml7700 :> sig
  (* The sensor on its bus, as main takes it. *)
  type sensor = I2c.device

  datatype error = datatype Registers.error

  (* Measures once: the light in lux, from 0 to 140000, as an eye sees it, for which its
     maker vouches up to some 100000.  A room at
     night has some 100 and the sun at noon up to 120000.  It asks the part who it is and
     sets it up each time, whatever was left in it, and sleeps a quarter of a second.  A
     part that is another is Unexpected and is left as it was, and so is more light than
     that, or a measurement in which the sensor lost its power. *)
  val read : sensor -> (int, error) result

  (* The same for a program with nothing else to do.  A sensor that fails is asked again
     each second, without end, and the call says the first failure with Log.line. *)
  val lux : sensor -> int

  (* What to look at, as a line for a person. *)
  val explain : error -> string
end = struct
  type sensor = I2c.device
  datatype error = datatype Registers.error

  val settings = 0wx00 : u8
  val powerSaving = 0wx03 : u8
  val light = 0wx04 : u8
  val identity = 0wx07 : u8

  (* An eighth of the gain and a tenth of a second.  In the sun the sensor misses so much
     of the light that this has room for it, and a shorter time would be coarser. *)
  val on = 0wx1000 : u16
  val off = 0wx1001 : u16
  val luxOfACount = 0.5376 : f32
  val most = 140000.0 : f32

  (* A register of this part has 16 bits, the low byte first. *)
  fun write (part, register, value) =
    Registers.exchange
      (part, 0, fn room => Buffer.buildInto (room, <<register:u8, value:u16le>>), fn _ => SOME ())

  (* The more light, the more of it the sensor misses, by the maker's curve. *)
  fun corrected (lux : f32) =
    (((0.00000000000060135 * lux - 0.0000000093924) * lux + 0.000081488) * lux + 1.0023) * lux

  (* Started anew, the sensor has no count of other settings.  It is given twice the time
     that a count takes. *)
  fun read part =
    let
      val* () = Registers.read (part, identity, 2, fn reply =>
        case reply of <<0x81:u8, _:u8>> => SOME () | _ => NONE)
      val* () = write (part, settings, off)
      val* () = write (part, powerSaving, 0w0)
      val* () = write (part, settings, on)
      val () = Process.sleep (Time.fromMilliseconds 250)
      val* count = Registers.read (part, light, 2, fn reply =>
        case reply of <<count:u16le>> => SOME (U16.toInt count) | _ => NONE)
      val lux = corrected (F32.fromInt count * luxOfACount)
    in
      (* A sensor that lost its power on the way is off. *)
      Registers.read (part, settings, 2, fn reply =>
        case reply of
          <<found:u16le>> => if found = on andalso lux <= most then SOME (F32.round lux) else NONE
        | _ => NONE)
    end

  fun explain NoAnswer = "no light sensor answers: look at its four wires"
    | explain Bus = "the light sensor's wires fail: one is loose or touches another"
    | explain Unexpected =
        "the part that answers is no VEML7700, or loses its power: look at its name and its wires"

  fun lux sensor = Registers.wait (sensor, read, explain)
end
