(** The telephone's law, G.711's mu-law: a sample as one byte, in steps that
    grow with its level, so a quiet voice is as clear as a loud one. *)

(** [encoded samples] is a byte for each of [samples], as the standard sends it.
    Full scale is 2^31, and what lies beyond the greatest level of the law, a
    little below that, is that level. *)
val encoded : int64 iarray -> string
