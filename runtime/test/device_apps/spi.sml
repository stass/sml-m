(* A thermocouple's chip on an SPI bus, asked every 20 ms for its two bytes: a zero,
   the temperature in quarters of a degree, and a bit that is one where the probe has
   come off.  A line that a part is missing from reads as all ones, and a reading of one
   byte is none. *)

datatype msg = Tick | Answered

fun ask chip = Spi.exchange (chip, 2, fn w => Buffer.buildInto (w, <<>>))

fun quarters (reply : bytes) =
  case reply of <<0:u1, value:u12, 0:u1, _:u2>> => SOME (U16.toInt value) | _ => NONE

fun light (led, warm) = Pin.set (led, warm)

fun reading (chip, led) =
  case Spi.answer (chip, quarters) of
    Ok (SOME value) => light (led, value > 40)
  | Ok NONE => light (led, false)
  | Err Spi.Answer.Empty => ()
  | Err Spi.Answer.Unavailable => light (led, false)

fun follow (_, _, _, 0) = ()
  | follow (chip, led, self : msg Process.mailbox, left) =
      ( case Process.receive self of
          Tick =>
            ( case ask chip of
                Err Spi.Exchange.TooLarge => light (led, false)
              | Ok () => ()
              | Err Spi.Exchange.Busy => ()
              | Err (Spi.Exchange.Callback _) => () )
        | Answered => reading (chip, led)
      ; follow (chip, led, self, left - 1) )

fun main ({chip : Spi.device, led : Pin.output}, self) =
  ( ignore (Process.sendEvery (self, Time.fromMilliseconds 20, Tick))
  ; Process.watch (chip, self, Answered)
  ; follow (chip, led, self, 12) )
