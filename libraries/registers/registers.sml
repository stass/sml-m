(* Registers: the numbered bytes of a part on an I2C bus.  A library that knows such a
   part stands on this one.

   All its functions wait by sleeping, so a message to the process that calls stays in its
   mailbox meanwhile.  They wait for the end of an exchange, which the bus bounds, and
   before it for a bus that still has another one, for as long as it has. *)
structure Registers :> sig
  (* NoAnswer: the part did not acknowledge: the wiring, or the address.
     Bus: the bus failed, or did not end the exchange in its time.
     Unexpected: something answers, and not as this part does.
     Of a write that failed the part may have taken some bytes, so after each of the
     three the part is started again. *)
  datatype error = NoAnswer | Bus | Unexpected

  (* Reads so many bytes from a register on, in one exchange, and gives what the
     function makes of them.  Where it makes nothing of them, they are Unexpected.  A
     board has room for 32. *)
  val read : I2c.device * u8 * int * local (local bytes -> 'a option) -> ('a, error) result

  (* Writes a byte into a register.  Once it returns Ok, the part has acknowledged it. *)
  val write : I2c.device * u8 * u8 -> (unit, error) result

  (* Writes so many bytes from a register on, in one exchange, each the function's for its
     place from 0.  Once it returns Ok, the part has acknowledged them all.  A board has
     room for 31. *)
  val writeBytes : I2c.device * u8 * int * local (int -> u8) -> (unit, error) result
end = struct
  datatype error = NoAnswer | Bus | Unexpected

  fun pause () = Process.sleep (Time.fromMilliseconds 1)

  (* Starts an exchange.  A bus is busy until it has let go of the last one, and until
     the outcome of that is taken: one that the program left is dropped here. *)
  fun begin (part, count, send) =
    case I2c.exchange (part, count, send) of
      Ok () => Ok ()
    | Err I2c.Exchange.Busy =>
        ( ignore (I2c.answer (part, fn _ => ()))
        ; pause ()
        ; begin (part, count, send) )
    | Err I2c.Exchange.Unavailable => Err Bus
    | Err I2c.Exchange.TooLarge => General.unreachable ()
    | Err (I2c.Exchange.Callback _) => General.unreachable ()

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

  fun writeBytes (part, first, count, byteAt : local (int -> u8)) =
    let
      fun behind (room : local Buffer.writer, i) =
        if i = count then Ok ()
        else
          case Buffer.buildInto (room, <<(byteAt i):u8>>) of
            Ok () => behind (room, i + 1)
          | full => full
      fun send (room : local Buffer.writer) =
        case Buffer.buildInto (room, <<first:u8>>) of Ok () => behind (room, 0) | full => full
    in
      region r limit 64 in
        case begin (part, 0, (fn room => send room) at r) of
          Ok () => finish (part, fn _ => SOME ())
        | Err error => Err error
      end
    end
end
