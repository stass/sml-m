(* The motion sensor that the app runners play, by the plain reading of the library that
   ships: each reading starts the sensor, whatever was left in it, and waits for one that
   fails.  A wrong answer is a fault. *)
fun holds true = ()
  | holds false = General.unreachable ()

fun put (part, register, value) = holds (Result.isOk (Registers.write (part, register, value)))

fun reads (imu, (right, front, up)) =
  let val {x, y, z} = Mpu6050.acceleration imu
  in holds (x = right andalso y = front andalso z = up) end

(* What becomes of the next exchanges, a byte for each: 0 whole, 1 not acknowledged, 3 a
   failure of the bus, 6 a reply of ones. *)
fun fated (part, fates : bytes) =
  holds (Result.isOk (I2c.exchange (part, 0, fn room => Buffer.buildInto (room, <<0xF0:u8, fates:bytes>>))))

fun main ({imu : Mpu6050.sensor}, _) =
  let
    (* A range of 16 g, and then a sensor that lost its power. *)
    val () = put (imu, 0wx1C, 0wx18)
    val () = reads (imu, (0, 0, 1000))
    val () = put (imu, 0wx6B, 0wx80)
    val () = reads (imu, (500, 0, 866))

    (* Two starts fail, and then the reading behind a third: three pauses of a second, and
       two starts of a fifth. *)
    val () = fated (imu, Bytes.buildHeap <<1:u8, 1:u8, 0:u8, 0:u8, 0:u8, 1:u8, 0:u8>>)
    val three = Time.deadline (Time.fromSeconds 3)
    val four = Time.deadline (Time.fromSeconds 4)
    val () = reads (imu, (~1000, 0, 0))
    val () = holds (Time.reached three andalso not (Time.reached four))

    val () = fated (imu, Bytes.buildHeap <<3:u8, 0:u8>>)
    val () = reads (imu, (0, ~250, 968))
    val () = fated (imu, Bytes.buildHeap <<6:u8, 0:u8>>)
  in
    reads (imu, (63, ~63, 62))
  end
