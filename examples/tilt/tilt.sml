(* A light that is dark while the sensor lies flat, and brighter the more it is
   tilted: an LED, and an MPU6050 on two wires. *)

(* The MPU6050 tells how it is pulled along its three axes: the earth pulls at
   16384, all on the axis that points up or down. *)
structure Mpu6050 =
struct
  (* It starts asleep, and answers zeros until register 0x6B is cleared. *)
  fun wake sensor =
    I2c.exchange (sensor, 0, fn w => Buffer.buildInto (w, <<0x6B:u8, 0:u8>>))

  (* The six bytes from register 0x3B are the three axes. *)
  fun ask sensor =
    I2c.exchange (sensor, 6, fn w => Buffer.buildInto (w, <<0x3B:u8>>))

  (* The axes; or none, when what it answers is that it is awake. *)
  fun answer sensor =
    I2c.answer (sensor, fn reply =>
      case reply of
        <<x:i16be, y:i16be, z:i16be>> => SOME (I16.toInt x, I16.toInt y, I16.toInt z)
      | _ => NONE)
end

datatype message = Tick | Answered

val step = 61              (* nanoseconds of light for each of the 16384 *)
val period = 16384 * step  (* about a thousandth of a second *)

fun shine (led, x) =
  ignore (Pwm.set (led, period, Int.min (Int.abs x, 16384) * step))

(* A sensor that does not answer may have lost its power: it is woken again. *)
fun follow (sensor, led, awake, inbox) =
  case Process.receive inbox of
    Tick =>
      ( ignore (if awake then Mpu6050.ask sensor else Mpu6050.wake sensor)
      ; follow (sensor, led, awake, inbox) )
  | Answered =>
      ( case Mpu6050.answer sensor of
          Ok (SOME (x, _, _)) => ( shine (led, x) ; follow (sensor, led, true, inbox) )
        | Ok NONE => follow (sensor, led, true, inbox)
        | Err I2c.Answer.Empty => follow (sensor, led, awake, inbox)
        | Err _ => follow (sensor, led, false, inbox) )

fun main ({sensor : I2c.device, led : Pwm.output}, inbox) =
  ( Process.watch (sensor, inbox, Answered)
  ; Process.sendEvery (inbox, Time.fromMilliseconds 20, Tick)
  ; follow (sensor, led, false, inbox) )
