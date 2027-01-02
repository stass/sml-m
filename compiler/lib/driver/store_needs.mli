(** What an image asks for of the lines of [store] (Store_lines): a device of the
    board's entry STORE for each value. *)

(** Whether the device is of a kind that these lines state. *)
val is_stated_here : Taken_device.t -> bool

(** The line that states the device, one of a kind that is stated here, behind the header
    of the table that it stands in. *)
val least_line : Taken_device.t -> string * string

(** [key ~project value] are the bytes under which a board keeps the value of this name
    for the project of that one. *)
val key : project:string -> string -> string

(** [requests lines ~taken ~others] is what the image asks for each of [taken], the
    devices of the program whose kinds these lines state, by the name of its field;
    [others] are those of other kinds.  A value is kept under the name of the project,
    which is its file's without the directory and [.toml], and its own.  A line that no
    entry takes and a device without a line are refused, which ends the
    [Toml_table.judged] around it. *)
val requests :
  Store_lines.t ->
  taken:Taken_device.t list ->
  others:Taken_device.t list ->
  (string * Container.request) list

(** [line_of_field lines field] is the line of the project file that states the value of
    [field]; [None] where no line here does. *)
val line_of_field : Store_lines.t -> string -> int option

(** The part of a listing that shows each value and the names that it is kept under, or
    "" for a file without one. *)
val listing : Store_lines.t -> string
