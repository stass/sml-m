(** Libraries: the libraries of one build: those that the program's project file
    names, and those that they name.  A library [servo] is the project's file
    servo/servo.sml, with servo/servo.toml where it names other libraries; and where
    the project has no such source, the library of that name that ships inside the
    compiler.  Each comes whole from one place and is read once, however many name
    it. *)

(** A library that ships: the texts of its two files. *)
type shipped = { name : string; source : string; project_file : string option }

(** What a path of the project holds.  A file that is there and that cannot be read
    is [Refused] with the reason, and never [Absent]. *)
type file = Contents of string | Absent | Refused of string

(** How a build reads a file of the project: [path] is relative to the directory of
    the program's project file, and a file of more than [limit] bytes is [Refused].
    No path asked for leaves that directory by its spelling: it is a library's of a
    judged name, or one that {!Sound_table} judged. *)
type reader = path:string -> limit:int -> file

type t

(** The libraries of a build that names none.  A library that it could name is one
    of [shipped]. *)
val none : shipped list -> t

(** [read reader ~shipped names] is the libraries that [names] leads to, or why they
    are refused: one that neither place has, one that cannot be read or whose project
    file is refused, one that names itself through others, or more than a build may
    have. *)
val read : reader -> shipped:shipped list -> Library_names.t -> (t, Toml_table.refused) result

(** Whether the program itself names the library [name]. *)
val names_library : t -> string -> bool

(** Whether [t] is what [names] was read to. *)
val is_of : t -> Library_names.t -> bool

(** The declarations of the libraries, for whoever elaborates the program, or the
    first error in one's text. *)
val declarations : t -> (Infer.libraries, Parse.error) result

(** [source_of t file] is the text of the library's source that [file] names, if it
    is one of [t]. *)
val source_of : t -> Source_text.path -> string option

(** [adding t name] tells a person how the program comes to name the library [name],
    where one of the two places has it and the program does not name it. *)
val adding : t -> string -> string option

(** [line_for_program t structure] says that [structure] is a library's and how the
    program comes to see it, where a library that is in one of the two places gives
    it. *)
val line_for_program : t -> string -> string option

(** [line_for t file structure] is the same for the source [file], the program's or a
    library's.  A library is told of no line that would lead back to it, and of its
    own structure that its body does not see it. *)
val line_for : t -> Source_text.path -> string -> string option

(** The files of the project that the libraries come from, relative as a {!reader}
    takes them. *)
val project_files : t -> string list

(** The line of a project file that names the program's libraries, and a comment for
    each library of the build that says where it lies; nothing where there is none. *)
val listing : t -> string
