(* A text to a process that takes twenty pictures in the place of a screen: I and !
   with a gap between them are its first twelve, and a longer text is given up once the
   process has ended. *)

fun takes ((), inbox : Grid.picture Process.mailbox) =
  List.app (fn _ => ignore (Process.receive inbox)) (List.tabulate (20, fn i => i))

fun main ((), _) =
  case Grid.scroll (Services.screen, "i !") of
    Err _ => General.unreachable ()
  | Ok () =>
      case Grid.scroll (Services.screen, "Hello, world.") of
        Err Process.Closed => ()
      | _ => General.unreachable ()
