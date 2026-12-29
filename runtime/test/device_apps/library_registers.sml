(* The part with registers that the app runners play, by the library that ships: what
   each function answers for each fate of an exchange, and what a caller's mailbox holds
   after a reading.  A wrong answer is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

(* Register 0xF0 is told the fates of the exchanges behind it, of which the last one
   stays: 0 whole, 1 not acknowledged, 2 a timeout and a bus that is busy for some more
   starts, 3 a failure of the bus, 4 a reply that some looks do not find yet, 5 a timeout
   and a bus that is stuck for good. *)
fun fated (part, fate) =
  holds (case Registers.write (part, 0wxF0, fate) of Ok () => true | Err _ => false)

fun one (reply : bytes) = case reply of <<byte:u8>> => SOME byte | _ => NONE

(* The register 0x20, whose value the test writes. *)
fun value part = Registers.read (part, 0wx20, 1, one)

fun reads (part, wanted) =
  holds (case value part of Ok byte => byte = wanted | Err _ => false)
fun fails (outcome, wanted : Registers.error) =
  holds (case outcome of Ok _ => false | Err error => error = wanted)

(* An exchange of the program's own, whose outcome nobody takes. *)
fun left part =
  holds (case I2c.exchange (part, 1, fn room => Buffer.buildInto (room, <<0x75:u8>>)) of
           Ok () => true
         | Err _ => false)

(* As many bytes as a board has room for; those behind the first are of registers that
   nobody wrote. *)
fun longest part =
  holds (case Registers.read (part, 0wx20, 32, fn reply =>
           case reply of <<first:u8, _:bytes>> => SOME (first, Bytes.length reply) | _ => NONE) of
           Ok (first, count) => first = 0wx5A andalso count = 32
         | Err _ => false)

(* 31 bytes of 1, 2 and so on from the register 0x21 on.  The one before them and the one
   behind them are as they were. *)
fun counts reply = Bytes.foldli (fn (i, byte, same) => same andalso U8.toInt byte = i + 1) true reply
fun many part =
  ( holds (case Registers.writeBytes (part, 0wx21, 31, fn i => U8.fromInt (i + 1)) of Ok () => true | Err _ => false)
  ; reads (part, 0wx5A)
  ; holds (case Registers.read (part, 0wx21, 32, fn reply =>
             case reply of <<written:bytes(31), behind:u8>> => SOME (counts written andalso behind = 0w0) | _ => NONE) of
             Ok right => right
           | Err _ => false)
  ; holds (case Registers.writeBytes (part, 0wx22, 0, fn _ => 0w0) of Ok () => true | Err _ => false)
  ; holds (case Registers.read (part, 0wx22, 1, one) of Ok byte => byte = 0w2 | Err _ => false) )

fun outcomes part =
  ( holds (case Registers.write (part, 0wx20, 0wx5A) of Ok () => true | Err _ => false)
  ; reads (part, 0wx5A)
  ; fails (Registers.read (part, 0wx20, 1, fn reply => case reply of <<0:u8>> => SOME () | _ => NONE),
           Registers.Unexpected)
  ; fated (part, 0w1)
  ; fails (value part, Registers.NoAnswer)
  ; fails (Registers.write (part, 0wx20, 0w1), Registers.NoAnswer)
  ; fails (Registers.writeBytes (part, 0wx20, 1, fn _ => 0w1), Registers.NoAnswer)
  ; fated (part, 0w3)
  ; fails (value part, Registers.Bus)
  ; fated (part, 0w2)
  ; fails (value part, Registers.Bus)
  ; fails (value part, Registers.Bus)
  ; fated (part, 0w4)
  ; reads (part, 0wx5A)
  ; fated (part, 0w0)
  ; reads (part, 0wx5A) )

fun leftovers part =
  ( left part
  ; reads (part, 0wx5A)
  ; fated (part, 0w4)
  ; left part
  ; reads (part, 0wx5A)
  ; fated (part, 0w1)
  ; left part
  ; fails (value part, Registers.NoAnswer) )

(* Sends 1, 2 and so on until the ring is full, tells how many it took, and is done. *)
fun fill (receiver, n) =
  case Process.send (receiver, n) of
    Ok () => fill (receiver, n + 1)
  | Err _ =>
      ( Process.sleep (Time.fromMilliseconds 50)
      ; holds (case Process.send (receiver, ~n) of Ok () => true | Err _ => false) )

fun sends ((), _ : unit Process.mailbox) =
  case Service.whereis Services.main of
    SOME receiver => fill (receiver, 1)
  | NONE => General.unreachable ()

(* The messages that came during the reading are all there, in their order. *)
fun received (inbox, n) =
  let val next = Process.receive inbox
  in if next < 0 then holds (next = ~n andalso n > 2) else (holds (next = n); received (inbox, n + 1)) end

(* Two readings signal the one watch twice, and there is one message for both. *)
fun watched (part, inbox) =
  ( Process.watch (part, inbox, 1000)
  ; reads (part, 0wx5A)
  ; reads (part, 0wx5A)
  ; holds (case Service.send (Services.main, 1) of Ok () => true | Err _ => false)
  ; holds (Process.receive inbox = 1000)
  ; holds (Process.receive inbox = 1) )

fun main ({part : I2c.device}, inbox) =
  ( fated (part, 0w4)
  ; holds (case value part of Ok _ => true | Err _ => false)
  ; received (inbox, 1)
  ; fated (part, 0w0)
  ; outcomes part
  ; longest part
  ; many part
  ; watched (part, inbox)
  ; leftovers part
  ; fated (part, 0w5)
  ; fails (value part, Registers.Bus)
  ; fails (value part, Registers.Bus) )
