(** Two moves in one step. *)

(** [together instructions] is [instructions], which run one after another
    with nothing jumping between them, each with what the caller keeps of it,
    where each two MOV side by side, from the first on, are one MOV2, which
    does the first and then the second.  Both leave the same words in the same
    slots for the same fuel, and neither faults.  The step keeps what the
    caller gave with the first move. *)
val together : ('a * Instruction.t) list -> ('a * Instruction.t) list
