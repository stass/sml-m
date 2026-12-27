(** Near_name: the names that a misspelled name may have been meant to be. *)

(** The near names, all of them one distance away, and whether nothing but
    capitals tells them from the name asked for. *)
type t = { names : string list; only_capitals : bool }

(** [nearest ~name candidates] is those of [candidates] that are nearest to
    [name], in their order: none where none is near, by the strict rule that the
    implementation states, or where too many are as near as each other.  The work
    for a candidate is bounded, whatever the names' lengths. *)
val nearest : name:string -> string list -> t

val is_digit : char -> bool
