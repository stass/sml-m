(* What a program says to the person who develops it.

   `line text` says one line: a call is a line, so the text needs no newline, and a
   newline in it is shown as the escape that it is written as.  A line shows a
   hundred bytes of its text at most; a longer one ends with a whole character and
   is shown as cut.  The lines of an app are shown in the order in which it said
   them, each under the name of the process that said it.  The call returns at
   once: a program neither waits for whoever reads nor learns whether anybody
   does, and a line that finds no room is counted as missing. *)

structure Log = struct
  val line = Primitive.logLine
end
