(* The motion sensor of a micro:bit that the app runners play, by the plain reading of the
   library that ships: each reading starts the sensor, whatever was left in it, and waits
   for one that fails.  A wrong answer is a fault. *)
fun holds true = ()
  | holds false = General.unreachable ()

(* Each start drops one pull. *)
fun reads (imu, (right, front, up)) =
  let val {x, y, z} = Lsm303agr.acceleration imu
  in holds (x = right andalso y = front andalso z = up) end

(* What becomes of the next exchanges, a byte for each: 0 whole, 1 not acknowledged, 3 a
   failure of the bus, 6 a reply of ones. *)
fun fated (part, fates : bytes) =
  holds (Result.isOk (I2c.exchange (part, 0, fn room => Buffer.buildInto (room, <<0xF0:u8, fates:bytes>>))))

fun main ({imu : Lsm303agr.sensor}, _) =
  let
    (* A range of 16 g. *)
    val () = holds (Result.isOk (Registers.write (imu, 0wx23, 0wx30)))
    val () = reads (imu, (500, 0, 866))
    val () = fated (imu, Bytes.buildHeap <<1:u8, 0:u8>>)
    val () = reads (imu, (0, ~250, 968))
    val () = fated (imu, Bytes.buildHeap <<3:u8, 0:u8>>)
    val () = reads (imu, (1999, ~2000, ~62))
    val () = fated (imu, Bytes.buildHeap <<6:u8, 0:u8>>)
  in
    reads (imu, (500, 0, 866))
  end
