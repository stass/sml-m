(** An untrusted TOML text as the tables a reader judges key by key.

    Every file that smlmc takes in TOML is read through here, so all are
    bounded alike and refused alike: one line of printable ASCII, which opens
    with the file's path, the line and the column at fault, and shows text of
    the file escaped.  The place is the header of a table, or the key of a value;
    a value of several lines is placed at its last.  A text that is not TOML and
    has a string of three quotes is refused without a place. *)

(** The most bytes of a text: a caller reads no more. *)
val max_bytes : int

(** A table of the text, which knows where it stands and what a refusal calls
    it. *)
type t

(** Why a text is refused: one line, and the place that it opens with, where it opens
    with one, from the column at fault to the end of its line. *)
type refused = { text : string; place : Span.t option }

(** [read judge ~path text] is what [judge] makes of the top level of [text], the
    file at [path], or why the text is refused: it is not TOML, or [judge]
    refused it.  The reason has no line where the whole text is at fault or is
    too tangled to find the place soon. *)
val read : (t -> 'a) -> path:string -> string -> ('a, refused) result

(** The top level where there is no file: it states nothing, and a refusal of it
    names no place and says that there is no project file. *)
val none : t

(** [judged judge] is what [judge] makes of tables that a [read] kept, or its
    refusal of them, as [read] words it. *)
val judged : (unit -> 'a) -> ('a, refused) result

(** {1 Places} *)

(** The path of the file of [table], as a refusal shows it; [None] where there is
    no file. *)
val path : t -> string option

(** The name of that file, without its directory and [.toml], with whatever bytes the
    system gave: for a digest, and through [shown] for a person. *)
val name_untrusted : t -> string option

(** [line table] is the line of the header of [table], where the file has it. *)
val line : t -> int option

(** [line_of_key table key] is the line of the value of [key], where the table
    states it. *)
val line_of_key : t -> string -> int option

(** {1 Refusals}

    They end the [read] or [judged] they are raised in. *)

(** [refuse table format] refuses [table], which the text calls by its header
    first.  The top level has no header and no line. *)
val refuse : t -> ('a, unit, string, 'b) format4 -> 'a

(** [refuse_key table key format] refuses the value of [key], or the key; the
    text follows the key's name at once. *)
val refuse_key : t -> string -> ('a, unit, string, 'b) format4 -> 'a

(** [shown text] is [text] as a refusal shows it. *)
val shown : string -> string

(** [listed items] is [items] as a refusal lists them: a, b and c. *)
val listed : string list -> string

(** {1 Keys} *)

(** [spelled_text text] is the string of TOML that is [text], in its quotes and in
    printable ASCII whatever [text] holds; a byte that is no UTF-8 is spelled as
    U+FFFD. *)
val spelled_text : string -> string

(** [spelled_key key] is [key] as a file spells it: one that is more than letters,
    digits, underscores and dashes stands in quotes. *)
val spelled_key : string -> string

(** The keys of a table, as they are spelled. *)
val keys : t -> string list

val states : t -> string -> bool

(** Whether the file has no such table, or there is no file. *)
val is_absent : t -> bool

(** [takes_only table keys ~file ~idle] refuses a key outside [keys], which
    [file], such as "the project file", does not have, with the one that is near
    (Near_name), or all of [keys] and what [elsewhere] says of the key; one of [idle], which the
    format has and nothing in this smlmc acts on, is refused as that. *)
val takes_only :
  ?elsewhere:(string -> string) ->
  t ->
  string list ->
  file:string ->
  idle:string list ->
  unit

(** {1 Values}

    Each refuses the key that the table lacks and a value of another type. *)

val text : t -> string -> string

(** [None] for a value that is no string. *)
val text_or_none : t -> string -> string option

val number : t -> string -> int64

(** [None] for a value that is no integer. *)
val integer_or_none : t -> string -> int64 option

val flag : t -> string -> bool
val between : t -> string -> least:int -> most:int -> int

(** [between] of numbers that an [int] may not hold. *)
val wide_between : t -> string -> least:int64 -> most:int64 -> int64

(** An array of strings. *)
val texts : t -> string -> string list

(** An array of integers; [None] for another value. *)
val numbers_or_none : t -> string -> int64 list option

(** {1 What a table leaves out} *)

(** The table [header] of a file that has none: it states no key, and what it
    is refused for is said of the file as a whole. *)
val absent : t -> header:string -> t

(** [without table key] says that the file does not state [key], in the words
    of [table], of a file without it or of a build without a file. *)
val without : t -> string -> string

(** [adding table line] says how to state it: [line] in the table, or under a
    new one, or in a project file to write. *)
val adding : t -> string -> string

(** [refuse_without table key ~line format] refuses what follows from a key
    that [table] leaves out: [without], the text of [format], and [adding] of
    [line], at the table's place. *)
val refuse_without : t -> string -> line:string -> ('a, unit, string, 'b) format4 -> 'a

(** [table t key ~header] and [tables t key ~header] are the table and the
    array of tables at [key], which a refusal calls [header]; [None] where the
    value is no such thing. *)
val table : t -> string -> header:string -> t option

val tables : t -> string -> header:string -> t list option

(** [inner_table_with key top] is the first table beneath the top level, at any
    depth and in arrays and braces too, that states [key].  A refusal calls it by
    the header that a file would give it. *)
val inner_table_with : string -> t -> t option
