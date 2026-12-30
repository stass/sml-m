(** Draws: the row of numbers that one process draws by chance.  A row follows
    from the start of chance of the engine and the name of the process alone, so
    no other process changes it and no order of their acts does. *)

type t

(** The row of the process at [address] of the app numbered [app], from its first
    number on, where the engine was handed [start]. *)
val row : start:int64 -> app:int -> Value.address -> t

(** The next number, 0 to 2^32 - 1. *)
val next : t -> int64

(** The number behind [count] others of a row. *)
val number : start:int64 -> app:int -> Value.address -> count:int -> int64
