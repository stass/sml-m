(** Clash: what to write where a value of one type stands in the place of
    another. *)

(** The two types without arguments, such as [int] and [Time.duration], that keep
    one type from the other. *)
type t

(** [between ~expected ~found] is the clash of two types that do not unify, looking
    into the parts of two tuples of one length; [None] where a type with arguments,
    a function or an open type is in the way. *)
val between : expected:Types.t -> found:Types.t -> t option

(** [conversions env clash] is the functions in the structures of [env] that make
    the type expected of the type found and whose names say so, as
    [Time.fromSeconds] does; none where there are more than a text names. *)
val conversions : Env.t -> t -> string list

(** [advice clash ~conversions] is what follows a type mismatch, opening with a
    semicolon, or nothing: how a value of the type expected is written, and the
    names of [conversions]. *)
val advice : t -> conversions:string list -> string

type number = Integer_number | Float_number | Not_a_number

(** What kind of number the type is. *)
val number : Types.tycon -> number
