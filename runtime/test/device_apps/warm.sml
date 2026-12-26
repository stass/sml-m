(* A light that is on while the chip is above half a degree.  The readings are in
   thousandths of a degree, and begin below zero. *)

datatype msg = Tick

fun measure (_, _, _, 0) = ()
  | measure (sensor, led, self : msg Process.mailbox, left) =
      case Process.receive self of
        Tick =>
          ( Pin.set (led, Temperature.read sensor > 500)
          ; measure (sensor, led, self, left - 1) )

fun main ({sensor : Temperature.sensor, led : Pin.output}, self) =
  ( ignore (Process.sendEvery (self, Time.fromMilliseconds 1, Tick))
  ; measure (sensor, led, self, 6) )
