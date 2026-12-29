(* Mpu6050: the motion sensor of that name, on an I2C bus.  Its address is 0x68, or 0x69
   where its pad AD0 is high.  A board that is sold under that name may bear a relative,
   and those that tell acceleration as it does serve as well. *)
structure Mpu6050 :> sig
  (* The sensor on its bus, as main takes it. *)
  type sensor = I2c.device

  (* A sensor that was started. *)
  type started

  datatype error = datatype Registers.error

  (* One g, as a reading counts it: 1000, so it counts in thousandths. *)
  val g : int

  (* Asks the part who it is, resets it, and wakes it, which takes a fifth of a second.
     A part that is another is Unexpected and is left as it was.  A sensor that failed
     is started again. *)
  val start : sensor -> (started, error) result

  (* How the sensor is pulled along each of its axes, in thousandths of g, from ~2000 to
     2000.  One that lies flat reads about 0, 0 and 1000.  A sensor that lost its power
     since it was started is Unexpected. *)
  val read : started -> ({x : int, y : int, z : int}, error) result

  (* The same for a program with nothing else to do: it starts the sensor and reads it, at
     every call.  A sensor that fails is started again each second, without end, and the
     call says the first failure with Log.line. *)
  val acceleration : sensor -> {x : int, y : int, z : int}

  (* What to look at, as a line for a person. *)
  val explain : error -> string
end = struct
  type sensor = I2c.device
  datatype error = datatype Registers.error
  datatype started = Started of I2c.device

  val g = 1000

  (* A reset puts every register at its default, whatever an earlier program left there:
     the range is 2 g each way, and the sensor sleeps. *)
  val identity = 0wx75 : u8

  (* The MPU-6050 and its relatives with the same registers and scale of acceleration:
     MPU-6500, MPU-9250, MPU-9255, MPU-6515 and ICM-20689. *)
  fun known (who : u8) =
    case who of
      0wx68 => true | 0wx70 => true | 0wx71 => true | 0wx73 => true | 0wx74 => true
    | 0wx98 => true
    | _ => false

  val power = 0wx6B : u8
  val reset = 0wx80 : u8
  val awake = 0wx01 : u8         (* by the clock of a gyroscope, the steadier one *)
  val measured = 0wx3B : u8      (* six bytes, two for each axis *)
  val countsInOneG = 16384       (* in that range *)

  fun settle () = Process.sleep (Time.fromMilliseconds 100)

  fun start part =
    let
      val* () = Registers.read (part, identity, 1, fn reply =>
        case reply of <<who:u8>> => if known who then SOME () else NONE | _ => NONE)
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

  fun read (Started part) =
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

  fun explain NoAnswer = "no motion sensor answers: look at its four wires, then at its address"
    | explain Bus = "the motion sensor's wires fail: one is loose or touches another"
    | explain Unexpected =
        "the part that answers is no known motion sensor: look at the name on its chip, \
        \and at its VCC wire"

  fun acceleration sensor =
    let
      fun ask said =
        case (let val* started = start sensor in read started end) of
          Ok pull => pull
        | Err error =>
            ( if said then () else Log.line (explain error)
            ; Process.sleep (Time.fromSeconds 1)
            ; ask true )
    in
      ask false
    end
end
