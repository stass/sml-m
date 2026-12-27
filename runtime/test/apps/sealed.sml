(* The messages of an entry are of a type that its structure hides, and only the
   structure sends them, by a service, by a timer and to itself: the program outside
   names no operation on them. *)

structure Counter :> sig
  type message
  val add : message Service.service * int -> bool
  val count : unit * message Process.mailbox -> unit
end = struct
  type message = int

  fun add (counter, n : message) = Result.isOk (Service.send (counter, n))

  fun wait (sum, inbox) =
    case Process.receive inbox of
      0 => if sum = 1011 then () else General.unreachable ()
    | n => wait (sum + n, inbox)

  fun count ((), inbox) =
    ( ignore (Process.send (Process.self inbox, 1))
    ; ignore (Process.sendAfter (inbox, Time.fromMilliseconds 20, 0))
    ; wait (0, inbox) )
end

fun main ((), _) =
  if Counter.add (Services.counter, 10) andalso Counter.add (Services.counter, 1000) then ()
  else General.unreachable ()
