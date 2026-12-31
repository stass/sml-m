(* The motion sensor of a micro:bit that the app runners play, by the library that ships:
   what is read of each of its pulls, whatever an earlier program left in the part, a part
   that is another, one that fails at each step and comes back, and one that lost its
   power.  A wrong answer is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

fun put (part, register, value) = holds (Result.isOk (Registers.write (part, register, value)))

fun has (part, register, value : u8) =
  holds (case Registers.read (part, register, 1, fn reply =>
           case reply of <<byte:u8>> => SOME byte | _ => NONE) of
           Ok byte => byte = value
         | Err _ => false)

(* The fates of the next exchanges, which the last one has for all that follow: 0 whole,
   1 not acknowledged, 3 a failure of the bus, 7 whole, and then a loss of power. *)
fun fated (part, fates : bytes) =
  holds (Result.isOk (I2c.exchange (part, 0, fn room =>
    Buffer.buildInto (room, <<0xF0:u8, fates:bytes>>))))

(* A start gives the part a fiftieth of a second behind its settings. *)
fun started part =
  let val settled = Time.deadline (Time.fromMilliseconds 20)
  in
    case Lsm303agr.start part of
      Ok sensor => (holds (Time.reached settled); sensor)
    | Err _ => General.unreachable ()
  end
fun fails (outcome, wanted : Lsm303agr.error) =
  holds (case outcome of Ok _ => false | Err error => error = wanted)

fun reads (sensor, (right, front, up)) =
  holds (case Lsm303agr.read sensor of
           Ok {x, y, z} => x = right andalso y = front andalso z = up
         | Err _ => false)

(* The start itself reads one pull and drops it, so the five behind the first come first. *)
val onItsSide = (500, 0, 866)
val pulls =
  [ onItsSide, (~1000, 0, 0), (0, ~250, 968)
  , (63, ~63, 62)              (* 62.5 of 1024 counts, and 61.5 of 1008 *)
  , (1999, ~2000, ~62)         (* the most and the least that it counts *)
  , (0, 0, 1000) ]

fun main ({part : Lsm303agr.sensor}, _) =
  let
    (* A range of 16 g, the high byte first, with the earth's pull filtered away, a queue,
       two axes left out, and a slower pace at rest. *)
    val () = put (part, 0wx20, 0wx51)
    val () = put (part, 0wx21, 0wx08)
    val () = put (part, 0wx23, 0wx78)
    val () = put (part, 0wx24, 0wx40)
    val () = put (part, 0wx3E, 0wx10)
    val sensor = started part
    val () = has (part, 0wx24, 0w0)
    val () = has (part, 0wx3E, 0w0)
    val () = List.app (fn pull => reads (sensor, pull)) pulls

    (* A reading that was cut off behind the low byte of x, which was 500 then. *)
    val () = holds (Result.isOk (Registers.read (part, 0wx28, 1, fn _ => SOME ())))
    val sensor = started part
    val () = reads (sensor, (0, ~250, 968))

    (* A loss of power between two readings, which only a start ends. *)
    val () = fated (part, Bytes.buildHeap <<7:u8, 0:u8>>)
    val () = reads (sensor, (63, ~63, 62))
    val () = fails (Lsm303agr.read sensor, Registers.Unexpected)
    val () = fails (Lsm303agr.read sensor, Registers.Unexpected)
    val sensor = started part
    val () = reads (sensor, (0, 0, 1000))

    (* Another program's range is not taken for this one's. *)
    val () = put (part, 0wx23, 0wx98)
    val () = fails (Lsm303agr.read sensor, Registers.Unexpected)

    (* Another part of this address is told nothing. *)
    val () = put (part, 0wx0F, 0wx32)
    val () = fails (Lsm303agr.start part, Registers.Unexpected)
    val () = has (part, 0wx23, 0wx98)
    val () = put (part, 0wx0F, 0wx33)

    val () = fated (part, Bytes.buildHeap <<1:u8, 0:u8>>)
    val () = fails (Lsm303agr.start part, Registers.NoAnswer)
    val () = fated (part, Bytes.buildHeap <<0:u8, 3:u8, 0:u8>>)
    val () = fails (Lsm303agr.start part, Registers.Bus)
    val () = fated (part, Bytes.buildHeap <<0:u8, 0:u8, 1:u8, 0:u8>>)
    val () = fails (Lsm303agr.start part, Registers.NoAnswer)
    val () = fated (part, Bytes.buildHeap <<0:u8, 0:u8, 0:u8, 1:u8, 0:u8>>)
    val () = fails (Lsm303agr.start part, Registers.NoAnswer)

    val sensor = started part
    val () = fated (part, Bytes.buildHeap <<1:u8, 0:u8>>)
    val () = fails (Lsm303agr.read sensor, Registers.NoAnswer)
  in
    holds (Result.isOk (Lsm303agr.read sensor))
  end
