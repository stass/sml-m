(* A clock by the library that ships, over the part of the app runners that keeps what it
   is told: the bytes that a time is read of and set by, those that are no time, a clock
   that stopped or was set in another form, one that fails, and the plain reading.  A
   wrong answer is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

fun sent (part, bytes : bytes) =
  holds (Result.isOk (Registers.exchange (part, 0, fn room =>
    Buffer.buildInto (room, <<bytes:bytes>>), fn _ => SOME ())))

fun status (clock, value) = holds (Result.isOk (Registers.write (clock, 0wx0F, value)))

(* The seconds, the minutes, the hours, the day of the week, the day, the month, the year. *)
fun holding (clock, bytes : bytes) = sent (clock, Bytes.buildHeap <<0:u8, bytes:bytes>>)

fun reads (clock, (year, month, day), (hour, minute, second)) =
  holds (case Ds3231.read clock of
           Ok time =>
             #year time = year andalso #month time = month andalso #day time = day
             andalso #hour time = hour andalso #minute time = minute andalso #second time = second
         | Err _ => false)

fun fails (clock, wanted : Ds3231.error) =
  holds (case Ds3231.read clock of Ok _ => false | Err error => error = wanted)

(* Sets the clock and gives what came of it: NONE where it was set. *)
fun set (clock, (year, month, day), (hour, minute, second)) =
  case Ds3231.set
         (clock, {year = year, month = month, day = day, hour = hour, minute = minute, second = second}) of
    Ok () => NONE
  | Err error => SOME error

fun gives (outcome, wanted : Ds3231.error) =
  holds (case outcome of SOME error => error = wanted | NONE => false)

fun main ({clock : Ds3231.clock}, _) =
  let
    (* A part at this address with zeros in its first registers is no clock. *)
    val () = fails (clock, Ds3231.Unexpected)

    val () = holding (clock, Bytes.buildHeap <<0x59:u8, 0x07:u8, 0x23:u8, 0x07:u8, 0x31:u8, 0x12:u8, 0x99:u8>>)
    val () = reads (clock, (2099, 12, 31), (23, 7, 59))
    val () = holding (clock, Bytes.buildHeap <<0x00:u8, 0x00:u8, 0x00:u8, 0x01:u8, 0x01:u8, 0x01:u8, 0x00:u8>>)
    val () = reads (clock, (2000, 1, 1), (0, 0, 0))

    (* A digit past 9, a day that its month has not, and bits that are always 0. *)
    val () = List.app
      (fn bytes => (holding (clock, bytes); fails (clock, Ds3231.Unexpected)))
      [ Bytes.buildHeap <<0x4A:u8, 0x00:u8, 0x00:u8, 0x01:u8, 0x01:u8, 0x01:u8, 0x26:u8>>
      , Bytes.buildHeap <<0x00:u8, 0x60:u8, 0x00:u8, 0x01:u8, 0x01:u8, 0x01:u8, 0x26:u8>>
      , Bytes.buildHeap <<0x00:u8, 0x00:u8, 0x24:u8, 0x01:u8, 0x01:u8, 0x01:u8, 0x26:u8>>
      , Bytes.buildHeap <<0x00:u8, 0x00:u8, 0x00:u8, 0x00:u8, 0x01:u8, 0x01:u8, 0x26:u8>>
      , Bytes.buildHeap <<0x00:u8, 0x00:u8, 0x00:u8, 0x09:u8, 0x01:u8, 0x01:u8, 0x26:u8>>
      , Bytes.buildHeap <<0x00:u8, 0x00:u8, 0x00:u8, 0x01:u8, 0x29:u8, 0x02:u8, 0x26:u8>>
      , Bytes.buildHeap <<0x00:u8, 0x00:u8, 0x00:u8, 0x01:u8, 0x31:u8, 0x04:u8, 0x26:u8>>
      , Bytes.buildHeap <<0x00:u8, 0x00:u8, 0x00:u8, 0x01:u8, 0x00:u8, 0x01:u8, 0x26:u8>>
      , Bytes.buildHeap <<0x00:u8, 0x00:u8, 0x00:u8, 0x01:u8, 0x01:u8, 0x13:u8, 0x26:u8>>
      , Bytes.buildHeap <<0x00:u8, 0x00:u8, 0x00:u8, 0x01:u8, 0x01:u8, 0x01:u8, 0xA6:u8>> ]

    (* Eight in the evening by a clock of twelve hours, and a year of another century. *)
    val () = List.app
      (fn bytes => (holding (clock, bytes); fails (clock, Ds3231.NotSet)))
      [ Bytes.buildHeap <<0x00:u8, 0x00:u8, 0x68:u8, 0x01:u8, 0x01:u8, 0x01:u8, 0x26:u8>>
      , Bytes.buildHeap <<0x00:u8, 0x00:u8, 0x00:u8, 0x01:u8, 0x01:u8, 0x81:u8, 0x26:u8>> ]

    (* A clock that just got its first power, and the time that it is then given. *)
    val () = status (clock, 0wx88)
    val () = holding (clock, Bytes.buildHeap <<0x00:u8, 0x00:u8, 0x00:u8, 0x01:u8, 0x01:u8, 0x01:u8, 0x00:u8>>)
    val () = fails (clock, Ds3231.NotSet)
    val () = holds (not (Option.isSome (set (clock, (2028, 2, 29), (18, 5, 9)))))
    val () = reads (clock, (2028, 2, 29), (18, 5, 9))

    (* Bits that are always 0 in front of the status. *)
    val () = status (clock, 0wx18)
    val () = fails (clock, Ds3231.Unexpected)
    val () = status (clock, 0wx0F)
    val () = reads (clock, (2028, 2, 29), (18, 5, 9))

    (* A setting that fails behind its first exchange has not said that the clock goes. *)
    val () = status (clock, 0wx88)
    val () = sent (clock, Bytes.buildHeap <<0xF0:u8, 1:u8, 0:u8, 3:u8, 1:u8, 3:u8, 0:u8>>)
    val () = gives (set (clock, (2026, 12, 29), (7, 30, 0)), Ds3231.NoAnswer)
    val () = gives (set (clock, (2026, 12, 29), (7, 30, 0)), Ds3231.Bus)
    val () = fails (clock, Ds3231.NoAnswer)
    val () = fails (clock, Ds3231.Bus)
    val () = fails (clock, Ds3231.NotSet)

    (* The plain reading waits for a clock that somebody sets, here for none. *)
    val () = holds (not (Option.isSome (set (clock, (2026, 12, 29), (7, 30, 0)))))
    val () = sent (clock, Bytes.buildHeap <<0xF0:u8, 1:u8, 3:u8, 0:u8>>)
    val {hour, minute, ...} = Ds3231.time clock
  in
    holds (hour = 7 andalso minute = 30)
  end
