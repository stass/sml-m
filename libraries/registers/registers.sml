(* Registers: a part on an I2C bus, and its numbered bytes.  A library that knows such a
   part stands on this one.

   All its functions wait by sleeping, so a message to the process that calls stays in its
   mailbox meanwhile.  They wait for the end of an exchange, which the bus bounds, and
   before it for a bus that still has another one, for as long as it has. *)
structure Registers :> sig
  (* NoAnswer: the part did not acknowledge: the wiring, or the address.
     Bus: the bus failed, or did not end the exchange in its time.
     Unexpected: something answers, and not as this part does.
     Of a write that failed the part may have taken the byte, so after each of the
     three the part is started again. *)
  datatype error = NoAnswer | Bus | Unexpected

  (* Reads so many bytes from a register on, in one exchange, and gives what the
     function makes of them.  Where it makes nothing of them, they are Unexpected.  More
     than the bus has room for end the process: that is 32, and 8 on a T-Deck. *)
  val read : I2c.device * u8 * int * local (local bytes -> 'a option) -> ('a, error) result

  (* Writes a byte into a register.  Once it returns Ok, the part has acknowledged it. *)
  val write : I2c.device * u8 * u8 -> (unit, error) result

  (* exchange (part, count, send, take) sends the bytes that send puts together and reads
     so many back, in one exchange, and gives what take makes of them, as read does: for
     a part that is not told a register and one byte.  The room is that of read, each way. *)
  val exchange :
    I2c.device * int * local (local Buffer.writer -> (unit, Buffer.buildError) result)
      * local (local bytes -> 'a option) -> ('a, error) result

  (* wait (part, read, explain) asks by read until there is a reading, without end, and
     gives that: a plain reading.  It asks again a second after each failure.  Of the
     first it says with Log.line what explain makes of it, and nothing of the later
     ones. *)
  val wait : I2c.device * local (I2c.device -> ('a, 'e) result) * local ('e -> string) -> 'a
end = struct
  datatype error = NoAnswer | Bus | Unexpected

  fun pause () = Process.sleep (Time.fromMilliseconds 1)

  (* Takes the outcome of the exchange that was begun.  To give it up instead would leave
     the bus busy for every later call. *)
  fun finish (part, take) =
    case I2c.answer (part, take) of
      Ok (SOME value) => Ok value
    | Ok NONE => Err Unexpected
    | Err I2c.Answer.Empty => (pause (); finish (part, take))
    | Err I2c.Answer.NoAnswer => Err NoAnswer
    | Err I2c.Answer.Timeout => Err Bus
    | Err I2c.Answer.Unavailable => Err Bus

  (* Starts an exchange.  A bus is busy until it has let go of the last one, and until
     the outcome of that is taken: one that the program left is dropped here. *)
  fun begin (part, count, send : local (local Buffer.writer -> (unit, Buffer.buildError) result)) =
    case I2c.exchange (part, count, send) of
      Ok () => Ok ()
    | Err I2c.Exchange.Busy =>
        ( ignore (I2c.answer (part, fn _ => ()))
        ; pause ()
        ; begin (part, count, send) )
    | Err I2c.Exchange.Unavailable => Err Bus
    | Err I2c.Exchange.TooLarge => General.unreachable ()
    | Err (I2c.Exchange.Callback _) => General.unreachable ()

  fun exchange (part, count, send, take) =
    case begin (part, count, send) of
      Ok () => finish (part, take)
    | Err error => Err error

  fun read (part, first, count, take) =
    region r limit 32 in
      case begin (part, count, (fn room => Buffer.buildInto (room, <<first:u8>>)) at r) of
        Ok () => finish (part, take)
      | Err error => Err error
    end

  fun write (part, register, value) =
    region r limit 32 in
      case begin (part, 0, (fn room => Buffer.buildInto (room, <<register:u8, value:u8>>)) at r) of
        Ok () => finish (part, fn _ => SOME ())
      | Err error => Err error
    end

  fun wait (part, read, explain) =
    let
      fun ask said =
        case read part of
          Ok reading => reading
        | Err error =>
            ( if said then () else Log.line (explain error)
            ; Process.sleep (Time.fromSeconds 1)
            ; ask true )
    in
      ask false
    end
end
