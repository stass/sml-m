(* Dht: what a DHT22 and a DHT11 have in common, a pulse and the sensor's answer of 40
   bits on one wire.  The libraries of the two sensors stand on this one, and a program
   names one of those. *)
structure Dht :> sig
  (* NoAnswer: the wire carried the board's own pulse and nothing more.
     Unexpected: something was on the wire, and no whole answer of such a sensor. *)
  datatype error = NoAnswer | Unexpected

  (* The two numbers of 16 bits, humidity and temperature, in a reply to a pulse of so
     many microseconds.  Each time of the reply is held to what the makers' sheets say,
     and the bits to the sum that ends them. *)
  val decode : int * local bytes -> (int * int, error) result

  (* Sends a pulse of so many microseconds, waits for the answer, and gives what the
     function makes of its two numbers.  Where it makes nothing of them, they are
     Unexpected. *)
  val read : Pulse.line * int * local (int * int -> 'a option) -> ('a, error) result

  (* wait (line, read, explain) asks by read until there is a whole reading, without end,
     and gives that.  It leaves the sensor two seconds before each time.  Where more than
     one was needed it has said with Log.line what explain makes of the first failure, and
     nothing of the later ones. *)
  val wait :
    Pulse.line * local (Pulse.line -> ('a, error) result) * local (error -> string) -> 'a

  (* The nearest whole number to so many thousandths, a half away from zero. *)
  val whole : int -> int

  (* Degrees Fahrenheit, rounded so, from thousandths of a degree Celsius. *)
  val fahrenheit : int -> int
end = struct
  datatype error = NoAnswer | Unexpected

  (* How far, in microseconds, a time may lie outside what the sheets say: 4 that the
     recorder may be off, and 6 for a slow edge of the wire.  A 0 is then 12 to 40 long
     and a 1 is 58 to 85, and nothing between the two is a bit. *)
  val slack = 10
  val longer = 4                 (* by which the pulse may be longer than asked *)

  val bits = 40
  val times = 4 + 2 * bits       (* the pulse, the sensor's three, and two for each bit *)

  fun within (time, least, most) =
    let val time = U16.toInt time
    in time >= least - slack andalso time <= most + slack end

  fun bit high =
    if within (high, 22, 30) then SOME 0w0
    else if within (high, 68, 75) then SOME 0w1
    else NONE

  (* The halves of the first 32 bits, where the four bytes of those add up to the last 8. *)
  fun checked (data, sum) =
    let
      fun from place = U32.shiftRight (data, place)
      val total = from 0w24 + from 0w16 + from 0w8 + data
    in
      if U32.andb (total, 0wxFF) = sum
      then Ok (U32.toInt (from 0w16), U32.toInt (U32.andb (data, 0wxFFFF)))
      else Err Unexpected
    end

  (* The bits that are left, each a low and a high, behind those that were read. *)
  fun collect (reply : local bytes, left, data, sum) =
    case reply of
      <<low:u16le, high:u16le, rest:bytes>> =>
        ( case (within (low, 48, 58), bit high) of
            (true, SOME value) =>
              if left > 8 then collect (rest, left - 1, U32.shiftLeft (data, 0w1) + value, sum)
              else collect (rest, left - 1, data, U32.shiftLeft (sum, 0w1) + value)
          | _ => Err Unexpected )
    | <<>> => if left = 0 then checked (data, sum) else Err Unexpected
    | _ => Err Unexpected

  fun decode (pulse, reply : local bytes) =
    case reply of
      <<own:u16le>> =>
        if within (own, pulse, pulse + longer)
        then Err NoAnswer
        else Err Unexpected
    | <<own:u16le, wait:u16le, low:u16le, high:u16le, rest:bytes>> =>
        if within (own, pulse, pulse + longer) andalso within (wait, 10, 200)
          andalso within (low, 75, 88) andalso within (high, 75, 92)
        then collect (rest, bits, 0w0, 0w0)
        else Err Unexpected
    | _ => Err Unexpected

  fun pause () = Process.sleep (Time.fromMilliseconds 1)

  (* Sends the pulse.  The line is busy while an exchange of the program's own is under
     way, and until the outcome of that is taken, which is dropped here. *)
  fun send (line, pulse) =
    case Pulse.exchange (line, pulse, times) of
      Ok () => ()
    | Err Pulse.Exchange.Busy =>
        ( ignore (Pulse.answer (line, fn _ => ()))
        ; pause ()
        ; send (line, pulse) )
    | Err Pulse.Exchange.Range => General.unreachable ()

  (* Takes the outcome of the pulse that was sent. *)
  fun finish (line, take) =
    case Pulse.answer (line, take) of
      Ok answer => answer
    | Err Pulse.Answer.Empty => (pause (); finish (line, take))
    | Err Pulse.Answer.Lost => Err Unexpected

  fun read (line, pulse, reading) =
    ( send (line, pulse)
    ; case finish (line, fn reply => decode (pulse, reply)) of
        Ok numbers => (case reading numbers of SOME value => Ok value | NONE => Err Unexpected)
      | Err error => Err error )

  val rest = 2                   (* seconds, that every sheet but one is content with *)

  fun wait (line, read, explain) =
    let
      fun ask said =
        ( Process.sleep (Time.fromSeconds rest)
        ; case read line of
            Ok reading => reading
          | Err error => (if said then () else Log.line (explain error); ask true) )
    in
      ask false
    end

  fun nearest (number, parts) =
    let val half = parts div 2
    in Int.quot (if number < 0 then number - half else number + half, parts) end

  fun whole thousandths = nearest (thousandths, 1000)

  (* 9 fifths of the thousandths and 32 degrees, all of it times 5. *)
  fun fahrenheit thousandths = nearest (thousandths * 9 + 160000, 5000)
end
