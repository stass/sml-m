(* Ds3231: the clock of that name, on an I2C bus, which goes on by a battery of its own
   while the board has no power.  Its address is 0x68. *)
structure Ds3231 :> sig
  (* The clock on its bus, as main takes it. *)
  type clock = I2c.device

  (* A date and a time: the year from 2000 to 2099, the month and the day from 1, and the
     hour from 0 to 23.  Of which place it is the time, whoever sets the clock knows. *)
  type time = {year : int, month : int, day : int, hour : int, minute : int, second : int}

  (* NoAnswer, Bus: as those of Registers.
     Unexpected: something answers, and not with a time of a DS3231.
     NotSet: the clock was never set, or it stopped since, as it does without its
     battery, or another program set it in a form that set does not write. *)
  datatype error = NoAnswer | Bus | Unexpected | NotSet

  (* Sets the clock, whatever was left in it.  Once it returns Ok, the clock goes from that
     time on, its alarms are off, and its two outputs are as its first power leaves them.
     After a failure it is set again: until then it can hold a part of the new time beside
     the rest of the old.  A date or a time that there is not ends the process. *)
  val set : clock * time -> (unit, error) result

  (* The time that it is. *)
  val read : clock -> (time, error) result

  (* The same for a program with nothing else to do.  A clock that fails, or that was not
     set, is asked again each second, without end, and the call says the first failure with
     Log.line. *)
  val time : clock -> time

  (* What to look at, as a line for a person. *)
  val explain : error -> string
end = struct
  type clock = I2c.device
  type time = {year : int, month : int, day : int, hour : int, minute : int, second : int}
  datatype error = NoAnswer | Bus | Unexpected | NotSet

  fun ours Registers.NoAnswer = NoAnswer
    | ours Registers.Bus = Bus
    | ours Registers.Unexpected = Unexpected

  (* The clock keeps two decimal digits in a byte. *)
  fun number digits = let val digits = U8.toInt digits in digits div 16 * 10 + digits mod 16 end
  fun digits number = U8.fromInt (number div 10 * 16 + number mod 10)

  fun days (year, month) =
    case month of
      2 => if year mod 4 = 0 then 29 else 28
    | 4 => 30 | 6 => 30 | 9 => 30 | 11 => 30
    | _ => 31

  fun exists ({year, month, day, hour, minute, second} : time) =
    year >= 2000 andalso year <= 2099 andalso month >= 1 andalso month <= 12
    andalso day >= 1 andalso day <= days (year, month) andalso hour >= 0 andalso hour <= 23
    andalso minute >= 0 andalso minute <= 59 andalso second >= 0 andalso second <= 59

  (* The seven bytes of the time from register 0 on go out together, so that none turns
     over behind another.  The day of the week, which the clock only counts, is not used.
     Then its control, and the status, where a 0 says that it did not stop. *)
  fun set (clock, time) =
    if not (exists time) then General.unreachable ()
    else
      let
        val {year, month, day, hour, minute, second} = time
        fun send write = Registers.exchange (clock, 0, write, fn _ => SOME ())
        val told =
          let
            val* () = send (fn room => Buffer.buildInto (room,
              << 0x00:u8, (digits second):u8, (digits minute):u8, (digits hour):u8, 1:u8,
                 (digits day):u8, (digits month):u8, (digits (year - 2000)):u8 >>))
          in
            send (fn room => Buffer.buildInto (room, <<0x0E:u8, 0x1C:u8, 0x08:u8>>))
          end
      in
        Result.mapErr ours told
      end

  (* A time whose digits are no numbers, or that there is not, is no clock's. *)
  fun understood (year, month, day, hour, minute, second) =
    let
      val time =
        { year = 2000 + number year, month = number month, day = number day
        , hour = number hour, minute = number minute, second = number second }
      fun whole byte = digits (number byte) = byte
    in
      if exists time andalso whole year andalso whole month andalso whole day
        andalso whole hour andalso whole minute andalso whole second
      then SOME (Ok time)
      else NONE
    end

  (* The time, the alarms, the control and the status, in one exchange, for which the clock
     holds its time still.  The bit in front of the status says that the clock stopped.
     The bits in front of the hour and the month are of forms that set does not write: an
     hour from 1 to 12, and another century. *)
  fun read clock =
    case Registers.read (clock, 0w0, 16, fn reply =>
      case reply of
        << second:u8, minute:u8, 0:u1, twelve:u1, hour:u6, 0:u5, weekday:u3, day:u8,
           century:u1, month:u7, year:u8, _:u64, stopped:u1, 0:u3, _:u4 >> =>
          if weekday = 0w0 then NONE
          else if stopped = 0w1 orelse twelve = 0w1 orelse century = 0w1 then SOME (Err NotSet)
          else understood (year, month, day, hour, minute, second)
      | _ => NONE) of
      Ok outcome => outcome
    | Err error => Err (ours error)

  fun explain NoAnswer = "no clock answers: look at its four wires"
    | explain Bus = "the clock's wires fail: one is loose or touches another"
    | explain Unexpected =
        "the part that answers is no DS3231: a motion sensor can have the same address"
    | explain NotSet = "the clock does not know the time: set it, and look at its battery"

  fun time clock = Registers.wait (clock, read, explain)
end
