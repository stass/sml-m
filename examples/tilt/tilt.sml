(* Tilt the sensor and the strip changes color: green to the sides, blue to the
   front and back.  A strip that is red says that the sensor does not answer. *)
fun shade tilt = Int.min (255, abs tilt * 255 div Mpu6050.g)

fun main ({imu : I2c.device, strip : ColorLed.strip}, _) =
  let
    (* Asks for the sensor once a second until it is there. *)
    fun find () =
      case Mpu6050.start imu of
        Ok sensor => follow sensor
      | Err _ =>
          ( Strip.fill (strip, Color.rgb (255, 0, 0))
          ; Process.sleep (Time.fromSeconds 1)
          ; find () )

    (* Colors the strip up to 50 times a second, and looks for the sensor again once a
       reading fails. *)
    and follow sensor =
      case Mpu6050.acceleration sensor of
        Ok {x, y, z = _} =>
          ( Strip.fill (strip, Color.rgb (0, shade x, shade y))
          ; Process.sleep (Time.fromMilliseconds 20)
          ; follow sensor )
      | Err _ => find ()
  in
    find ()
  end
