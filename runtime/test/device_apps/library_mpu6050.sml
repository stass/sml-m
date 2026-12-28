(* The motion sensor that the app runners play, by the library that ships: what is read
   of each of its pulls, whatever an earlier program left in the part, a part that is
   another, one that fails at each step and comes back, and one that lost its power.  A
   wrong answer is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

fun put (part, register, value) =
  holds (case Registers.write (part, register, value) of Ok () => true | Err _ => false)

fun has (part, register, value : u8) =
  holds (case Registers.read (part, register, 1, fn reply =>
           case reply of <<byte:u8>> => SOME byte | _ => NONE) of
           Ok byte => byte = value
         | Err _ => false)

(* An exchange of the program's own, whose outcome nobody takes. *)
fun sent (part, bytes : bytes) =
  holds (case I2c.exchange (part, 0, fn room => Buffer.buildInto (room, <<bytes:bytes>>)) of
           Ok () => true
         | Err _ => false)

(* The fates of the next exchanges at register 0xF0: 0 whole, 1 not acknowledged, 3 a
   failure of the bus. *)
fun fated (part, first : u8, second : u8, third : u8) =
  sent (part, Bytes.buildHeap <<0xF0:u8, first:u8, second:u8, third:u8, 0:u8>>)

(* A start gives the part a tenth of a second twice, behind its reset and its waking. *)
fun started part =
  let val settled = Time.deadline (Time.fromMilliseconds 200)
  in
    case Mpu6050.start part of
      Ok sensor => (holds (Time.reached settled); sensor)
    | Err _ => General.unreachable ()
  end
fun fails (outcome, wanted : Mpu6050.error) =
  holds (case outcome of Ok _ => false | Err error => error = wanted)

fun reads (sensor, (right, front, up)) =
  holds (case Mpu6050.acceleration sensor of
           Ok {x, y, z} => x = right andalso y = front andalso z = up
         | Err _ => false)

fun main ({part : I2c.device}, _) =
  let
    (* A range of 16 g. *)
    val () = put (part, 0wx1C, 0wx18)
    val sensor = started part
    val () = List.app (fn pull => reads (sensor, pull))
      [ (0, 0, 1000), (500, 0, 866), (~1000, 0, 0), (0, ~250, 968)
      , (63, ~63, 62)              (* 62.5 of 1024 counts, and 62.4 of 1023 *)
      , (2000, ~2000, ~62) ]       (* the most and the least that it counts *)

    (* Nothing pulls at a sensor that falls. *)
    val () = sent (part, Bytes.buildHeap <<0x3B:u8, 0:u32be, 0:u16be>>)
    val () = reads (sensor, (0, 0, 0))

    (* One whose power was lost sleeps, at its defaults, and answers zeros. *)
    val () = put (part, 0wx6B, 0wx80)
    val () = fails (Mpu6050.acceleration sensor, Registers.Unexpected)
    val () = fails (Mpu6050.acceleration sensor, Registers.Unexpected)

    (* Another part of this address is not told to reset. *)
    val _ = started part
    val () = put (part, 0wx75, 0wx34)
    val () = fails (Mpu6050.start part, Registers.Unexpected)
    val () = has (part, 0wx6B, 0wx01)

    (* A relative serves as the part itself. *)
    fun relative who = (put (part, 0wx75, who); ignore (started part))
    val () = (relative 0wx70; relative 0wx71; relative 0wx73; relative 0wx74; relative 0wx98)
    val () = put (part, 0wx75, 0wx68)

    val () = fated (part, 0w1, 0w0, 0w0)
    val () = fails (Mpu6050.start part, Registers.NoAnswer)
    val () = fated (part, 0w0, 0w3, 0w0)
    val () = fails (Mpu6050.start part, Registers.Bus)
    val () = fated (part, 0w0, 0w0, 0w1)
    val () = fails (Mpu6050.start part, Registers.NoAnswer)

    val sensor = started part
    val () = fated (part, 0w1, 0w0, 0w0)
    val () = fails (Mpu6050.acceleration sensor, Registers.NoAnswer)
  in
    reads (started part, (0, 0, 1000))
  end
