datatype message = Tick | Answered

(* An MCP3008 that is sent 0x18 converts its first input and answers in ten bits. *)
fun ask knob = Spi.exchange (knob, 2, fn w => Buffer.buildInto (w, <<0x18:u8>>))

fun level (reply : bytes) =
  case reply of <<_:u1, 0:u1, value:u10, _:u4>> => SOME (U16.toInt value) | _ => NONE

fun follow (knob, led, inbox) =
  ( case Process.receive inbox of
      Tick => ignore (ask knob)
    | Answered =>
        ( case Spi.answer (knob, level) of
            Ok (SOME value) => ignore (Pwm.set (led, 1023000, value * 1000))
          | _ => () )
  ; follow (knob, led, inbox) )

fun main ({knob : Spi.device, led : Pwm.output}, inbox) =
  ( Process.watch (knob, inbox, Answered)
  ; Process.sendEvery (inbox, Time.fromMilliseconds 20, Tick)
  ; follow (knob, led, inbox) )
