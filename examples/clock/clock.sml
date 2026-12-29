(* The date and the time, each second.  A clock that does not know the time is given the
   one below, and the program says so: write there the time at which it will start. *)
val start = {year = 2027, month = 1, day = 1, hour = 12, minute = 0, second = 0}

fun two number = (if number < 10 then "0" else "") ^ Int.toString number

fun show {year, month, day, hour, minute, second} =
  Log.line
    ( Int.toString year ^ "-" ^ two month ^ "-" ^ two day ^ " "
    ^ two hour ^ ":" ^ two minute ^ ":" ^ two second )

fun run clock =
  ( case Ds3231.read clock of
      Ok time => show time
    | Err Ds3231.NotSet =>
        ( case Ds3231.set (clock, start) of
            Ok () => Log.line "the clock did not know the time: it is set to the one in this program"
          | Err error => Log.line (Ds3231.explain error) )
    | Err error => Log.line (Ds3231.explain error)
  ; Process.sleep (Time.fromSeconds 1)
  ; run clock )

fun main {clock : Ds3231.clock} = run clock
