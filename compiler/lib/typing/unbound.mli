(** Unbound: a name that nothing in scope has, and the text that says so and
    names what was probably meant. *)

type t

(** [of_path ~scope space path] is the first name of [path] that nothing has:
    each name but the last is a structure of the one before it, the first of
    [scope], and the last a name of [space].  One of them must have no meaning. *)
val of_path : scope:Env.t -> Env.space -> string list -> t

(** [of_pattern ~scope name] is [name], which alone is a pattern and no constructor of
    [scope]: its text says how a name for a value is written where nothing tells what was
    meant. *)
val of_pattern : scope:Env.t -> string -> t

(** [or_declared t ~by ~below] is [t], and whether one of [below], the declarations after
    the declaration [by] that lacks the name, gives it. *)
val or_declared : t -> by:Ast.dec -> below:Ast.dec list -> t

(** One line, said from a report at [here]: what is missing, and how to write what was
    meant, where one name is
    near (Near_name), or a structure of the scope has the very name; or all the
    names of the structure asked, when they are few; or where it is declared further
    down.  Of a structure that the
    scope lacks it says what [line_to_add] answers for its name, if anything, in
    place of a near one.  Every name in it is an identifier, cut short. *)
val text : here:Span.t -> line_to_add:(string -> string option) -> t -> string
