(** Other_language: how SMLMicro writes what a person who knows C, Python or
    JavaScript spells otherwise. *)

(** One thing that those languages and SMLMicro spell apart. *)
type t =
  | Equality
  | Inequality
  | Both_conditions
  | Either_condition
  | Remainder
  | Changed_ref
  | Comment
  | Comment_or_quotient  (** `//`, a comment of C and a division of Python *)
  | Function_value  (** what `return` gives there *)
  | Negative_number
  | Negation  (** `!` of a bool *)
  | Joined_strings  (** `+` of two strings *)
  | Joined_conditions  (** `and`, which joins declarations here *)
  | Quotes
  | Block  (** a brace, which opens a record here *)
  | Declared_name  (** `let x = 1`, a declaration there *)

(** [of_name name] is what the operator or word [name] of those languages means,
    where all of them that have it agree, or the text can say each meaning. *)
val of_name : string -> t option

(** [names_of_count name] is the names of SMLMicro's libraries for the number of
    parts, `size` of a string and `length` of a list, where [name] is one of them or
    `len`; none otherwise. *)
val names_of_count : string -> string list

(** [opens_comment run] is whether the run of symbolic characters [run] opens a
    comment of C or JavaScript, as `//` and `/**` do. *)
val opens_comment : string -> bool

(** [text t] says how SMLMicro writes it, without a capital or a stop: a statement
    that is true whatever program it is told of. *)
val text : t -> string
