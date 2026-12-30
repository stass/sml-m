(* Numbers by chance, for a die, a shuffled deck, a ball that starts anywhere.

   `below n` is one of the n numbers from 0 to n - 1, each as likely as any other:
   `below 6 + 1` is a throw of a die.  There is nothing to set up.  A count below 1
   faults with `Bounds`.

   Each process draws numbers of its own.  What it draws follows from one word that
   the engine was handed as it started, so another process changes nothing of it, and
   a recorded run draws the same numbers when it is played again.

   These numbers are not for passwords or keys: whoever sees enough of them can work
   out the ones that follow. *)

structure Random = struct
  local
    (* The 2^32 numbers that a draw can be are laid out in rows of n, and the
       last row may be cut short.  A draw is kept where its whole row is there,
       and gives its place in the row; otherwise the next one is tried.  At most a
       third of all draws lie in a row that is cut. *)
    fun place (n : u32) =
      let
        val number = Primitive.randomDraw ()
        val left = number mod n
      in
        if number - left > 0w0 - n then place n else left
      end
  in
    fun below n =
      if n < 1 then Primitive.boundsFault ()
      else Primitive.u32ToI32Truncate (place (Primitive.i32ToU32Truncate n))
  end
end
