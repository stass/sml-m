(** The table [store] of a project file: the values that a board keeps without power
    (spec/store), a line for each. *)

(** A number: its name, and its value until the program sets it. *)
type number = { name : string; first : int64 }

type t = {
  top : Toml_table.t;  (** the top level of the file *)
  table : Toml_table.t option;  (** where the file has it *)
  numbers : number list;  (** in the file's order *)
}

val key : string
val header : string

(** What a line's value may be, as a refusal shows it. *)
val example : string

(** [of_top top] is the table of the file [top].  A line that states no number, and more
    of them than a board keeps for one program, are refused, which ends the
    [Toml_table.read] around it. *)
val of_top : Toml_table.t -> t
