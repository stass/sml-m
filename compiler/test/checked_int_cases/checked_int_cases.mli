(** Checked_int_cases: Checked_int's operations at the ends of 31 bits, each held to
    the result that 64 bits give.  The same cases answer for both builds, which find
    out in two ways whether a result fits. *)

(** How many operations were asked, and each that answered wrongly, in words. *)
val run : unit -> int * string list
