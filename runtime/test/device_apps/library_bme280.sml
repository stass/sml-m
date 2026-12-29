(* The sensor of the air that the app runners play, by the library that ships: what is read
   of each of its airs, whatever an earlier program left in the part, a part that is
   another, one that fails or loses its power at each step, and the plain readings.  A
   wrong answer is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

fun put (part, register, value) = holds (Result.isOk (Registers.write (part, register, value)))

fun has (part, register, value : u8) =
  holds (case Registers.read (part, register, 1, fn reply =>
           case reply of <<byte:u8>> => SOME byte | _ => NONE) of
           Ok byte => byte = value
         | Err _ => false)

(* What becomes of the exchange behind so many whole ones: 1 not acknowledged, 3 a failure
   of the bus, 6 a reply of ones, as of a part that gives none, 7 a loss of power behind
   it. *)
fun fated (part, whole, fate : u8) =
  let val wholes = U8.fromInt (128 + whole)
  in holds (Result.isOk (I2c.exchange (part, 0, fn room =>
       Buffer.buildInto (room, <<0xF0:u8, wholes:u8, fate:u8, 0:u8>>)))) end

(* The maker's formula in real numbers gives the numbers wanted, and the library may be two
   thousandths off. *)
fun near (found, wanted) = Int.abs (found - wanted) <= 2

fun reads (part, (degrees, percents, air)) =
  holds (case Bme280.read part of
           Ok {temperature, humidity, pressure} =>
             near (temperature, degrees) andalso near (humidity, percents) andalso near (pressure, air)
         | Err _ => false)

fun fails (part, wanted : Bme280.error) =
  holds (case Bme280.read part of Ok _ => false | Err error => error = wanted)

fun is (found : int, wanted) = holds (found = wanted)

fun main ({climate : Bme280.sensor}, _) =
  let
    (* A filter, sixteen measurements for one, and no rest between two. *)
    val () = put (climate, 0wxF5, 0wx1C)
    val () = put (climate, 0wxF2, 0wx05)
    val () = put (climate, 0wxF4, 0wxB7)
    val () = List.app (fn air => reads (climate, air))
      [ (25082, 56528, 1006533), (~39589, 25746, 909321), (84854, 100000, 1099353)
      , (25082, 0, 307664), (~5381, 56072, 1083624) ]
    val () = fails (climate, Registers.Unexpected)      (* ~40.6 degrees *)
    val () = fails (climate, Registers.Unexpected)      (* 1153.9 hectopascals *)

    (* A BMP280, which is not told to reset. *)
    val () = put (climate, 0wxD0, 0wx58)
    val () = put (climate, 0wxF4, 0wxFF)
    val () = fails (climate, Registers.Unexpected)
    val () = has (climate, 0wxF4, 0wxFF)
    val () = put (climate, 0wxD0, 0wx60)

    (* The power lost behind the setting for humidity and at each step after it, and no
       reply.  What fails behind the measurement leaves an air behind. *)
    val () = List.app (fn whole => (fated (climate, whole, 0w7); fails (climate, Registers.Unexpected)))
      [2, 3, 4, 5]
    val () = List.app (fn whole => (fated (climate, whole, 0w6); fails (climate, Registers.Unexpected)))
      [0, 6, 4, 5]
    val () = List.app (fn whole => (fated (climate, whole, 0w1); fails (climate, Registers.NoAnswer)))
      [0, 1, 2, 3, 4, 5, 6]
    val () = fated (climate, 0, 0w3)
    val () = fails (climate, Registers.Bus)

    val () = is (Bme280.hectopascals climate, 308)
    val () = is (Bme280.celsius climate, ~5)
    val two = Time.deadline (Time.fromSeconds 2)
    val () = is (Bme280.celsius climate, 25)            (* behind two that are none *)
    val () = holds (Time.reached two)
    val () = is (Bme280.fahrenheit climate, ~39)
    val () = is (Bme280.percent climate, 100)
    val () = fated (climate, 0, 0w1)
    val () = is (Bme280.percent climate, 0)
    val () = fated (climate, 4, 0w3)                    (* and then two that are none *)
  in
    is (Bme280.hectopascals climate, 1007)
  end
