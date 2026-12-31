(** Library_names: the list [libraries] of a project file, a program's or a
    library's own: the names of the libraries that its source sees.  A name is
    judged by its form, so none is a path: it holds no separator and no parent. *)

type t

(** The list that a source without a project file has.  [file] is what a person has
    to write to state one: "a project file", or a library's by its name. *)
val none : file:string -> t

(** [of_top top] is the list that the project file [top] states, or none, each name
    once and in the order written.  It refuses the key in a table, where a line that
    stands too low in the file has it; a value that is no list of strings; a name of
    another form; and more names than one build may have libraries. *)
val of_top : Toml_table.t -> t

(** [of_library name ~path text] is the list of [text], the project file of the
    library [name] at [path], which holds nothing else, or why it is refused. *)
val of_library : string -> path:string -> string -> (t, Toml_table.refused) result

val names : t -> string list

(** [refusal t text] is [text] said of the list of a file that states it, at its
    place there. *)
val refusal : t -> string -> Toml_table.refused

(** [adding t name] tells a person how to add [name] to the list: the whole line,
    and where it stands or goes. *)
val adding : t -> string -> string

(** [line t] is the line that states the list, or none for an empty list. *)
val line : t -> string option

(** [structure name] is the structure that the library [name] gives: [servo] gives
    [Servo].  [of_structure s] is the name of the library that would give [s], if
    a library can. *)
val structure : string -> string

val of_structure : string -> string option
