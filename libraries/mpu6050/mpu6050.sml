(* Mpu6050: the motion sensor of that name, on an I2C bus.  Its address is 0x68, or 0x69
   where its pad AD0 is high. *)
structure Mpu6050 :> sig
  (* A sensor that was started. *)
  type sensor

  datatype error = datatype Registers.error

  (* One g, as acceleration counts it: 1000, so it counts in thousandths. *)
  val g : int

  (* Asks the part who it is, resets it, and wakes it, which takes a fifth of a second.
     A part that is another is Unexpected and is left as it was.  A sensor that failed
     is started again. *)
  val start : I2c.device -> (sensor, error) result

  (* How the sensor is pulled along each of its axes, in thousandths of g, from ~2000 to
     2000.  One that lies flat reads about 0, 0 and 1000.  A sensor that lost its power
     since it was started is Unexpected. *)
  val acceleration : sensor -> ({x : int, y : int, z : int}, error) result
end = struct
  datatype error = datatype Registers.error
  datatype sensor = Started of I2c.device

  val g = 1000

  (* A reset puts every register at its default, whatever an earlier program left there:
     the range is 2 g each way, and the sensor sleeps. *)
  val identity = 0wx75 : u8
  val power = 0wx6B : u8
  val reset = 0wx80 : u8
  val awake = 0wx01 : u8         (* by the clock of a gyroscope, the steadier one *)
  val measured = 0wx3B : u8      (* six bytes, two for each axis *)
  val countsInOneG = 16384       (* in that range *)

  fun settle () = Process.sleep (Time.fromMilliseconds 100)

  fun start part =
    let
      val* () = Registers.read (part, identity, 1, fn reply =>
        case reply of <<0x68:u8>> => SOME () | _ => NONE)
      val* () = Registers.write (part, power, reset)
      val () = settle ()
      val* () = Registers.write (part, power, awake)
      val () = settle ()
    in
      Ok (Started part)
    end

  (* Counts as thousandths of g, to the nearest, a half away from 0. *)
  fun thousandths count =
    let val half = countsInOneG div 2
    in Int.quot (count * g + (if count < 0 then ~half else half), countsInOneG) end

  (* Whether the sensor still wakes, as its start told it to. *)
  fun wakes part =
    Registers.read (part, power, 1, fn reply =>
      case reply of <<byte:u8>> => if byte = awake then SOME () else NONE | _ => NONE)

  fun acceleration (Started part) =
    let
      val* pull = Registers.read (part, measured, 6, fn reply =>
        case reply of
          <<x:i16be, y:i16be, z:i16be>> =>
            let fun axis count = thousandths (I16.toInt count)
            in SOME {x = axis x, y = axis y, z = axis z} end
        | _ => NONE)
      (* A sensor that lost its power sleeps, and what it answers is zeros. *)
      val* () = case pull of {x = 0, y = 0, z = 0} => wakes part | _ => Ok ()
    in
      Ok pull
    end
end
