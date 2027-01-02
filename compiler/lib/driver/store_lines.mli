(** The table [store] of a project file: the values that a board keeps without power
    (spec/store), a line for each. *)

(** What a line states of its value. *)
type stated =
  | Number of int64  (** a number, and what it is until the program sets it *)
  | Bytes of int  (** bytes, and the most of them; until the program writes some, none *)

type line = { name : string; stated : stated }

type t = {
  top : Toml_table.t;  (** the top level of the file *)
  table : Toml_table.t option;  (** where the file has it *)
  lines : line list;  (** in the file's order *)
}

val key : string
val header : string

(** [number_line name] and [bytes_line name] are lines that state a value of this name, as a
    refusal shows them. *)
val number_line : string -> string

val bytes_line : string -> string

(** [of_top top] is the table of the file [top].  A line that states neither, and values
    that a board has no room for beside each other, are refused, which ends the
    [Toml_table.read] around it. *)
val of_top : Toml_table.t -> t
