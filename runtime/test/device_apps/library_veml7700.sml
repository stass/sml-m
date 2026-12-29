(* The sensor of light that the app runners play, by the library that ships: what is read
   of each of its lights, whatever an earlier program left in the part, a part that is
   another, one that fails or loses its power at each step, and the plain reading.  A
   wrong answer is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

fun put (part, register, value) =
  holds (Result.isOk (Registers.exchange (part, 0, fn room =>
    Buffer.buildInto (room, <<register:u8, value:u16le>>), fn _ => SOME ())))

fun has (part, register, value : u16) =
  holds (case Registers.read (part, register, 2, fn reply =>
           case reply of <<word:u16le>> => SOME word | _ => NONE) of
           Ok word => word = value
         | Err _ => false)

(* What becomes of the exchange behind so many whole ones: 1 not acknowledged, 3 a failure
   of the bus, 7 a loss of power behind it. *)
fun fated (part, whole, fate : u8) =
  let val wholes = U8.fromInt (128 + whole)
  in holds (Result.isOk (I2c.exchange (part, 0, fn room =>
       Buffer.buildInto (room, <<0xF0:u8, wholes:u8, fate:u8, 0:u8>>)))) end

fun reads (part, wanted) =
  holds (case Veml7700.read part of Ok lux => lux = wanted | Err _ => false)

fun fails (part, wanted : Veml7700.error) =
  holds (case Veml7700.read part of Ok _ => false | Err error => error = wanted)

fun main ({light : Veml7700.sensor}, _) =
  let
    (* On, with twice the gain, for one light, and saving power. *)
    val () = put (light, 0wx03, 0wx0007)
    val () = has (light, 0wx03, 0wx0007)
    val () = put (light, 0wx00, 0wx0800)

    (* Some 1500 by the count, which the maker's note makes 1658. *)
    val quarter = Time.deadline (Time.fromMilliseconds 200)
    val () = reads (light, 1658)
    val () = holds (Time.reached quarter)
    val () = has (light, 0wx03, 0w0)
    val () = List.app (fn lux => reads (light, lux)) [0, 1, 6251, 100385, 138989]
    val () = fails (light, Registers.Unexpected)        (* 144932 *)
    val () = fails (light, Registers.Unexpected)        (* all that it can count *)

    (* A part that is another is not told anything. *)
    val () = put (light, 0wx07, 0wxC482)
    val () = has (light, 0wx07, 0wxC482)
    val () = put (light, 0wx00, 0wx0801)
    val () = fails (light, Registers.Unexpected)
    val () = has (light, 0wx00, 0wx0801)
    val () = put (light, 0wx07, 0wxC481)

    (* The two behind the count leave two lights behind. *)
    val () = List.app (fn whole => (fated (light, whole, 0w1); fails (light, Registers.NoAnswer)))
      [0, 1, 2, 3, 4, 5]
    val () = fated (light, 0, 0w3)
    val () = fails (light, Registers.Bus)

    (* The power is lost behind the word to go on, and behind the count. *)
    val () = List.app (fn whole => (fated (light, whole, 0w7); fails (light, Registers.Unexpected))) [3, 4]

    val () = fated (light, 0, 0w1)
    val () = holds (Veml7700.lux light = 6251)
    val () = fated (light, 0, 0w3)
    val () = holds (Veml7700.lux light = 100385)
    val () = holds (Veml7700.lux light = 138989)
    val two = Time.deadline (Time.fromSeconds 2)
    val () = holds (Veml7700.lux light = 109)           (* behind two that are too much *)
  in
    holds (Time.reached two)
  end
