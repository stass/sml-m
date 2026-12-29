(** The [devices] table of an app's project file, which says which device of the
    board each device of the program is.  The text is untrusted.

    A key is a field of the record of devices that the entry of a process class
    takes.  Its value is the name that the board prints beside the device, or a
    table of that name under [Kind.name_key], the parameters of the device's kind
    under their own names, and under [Kind.end_key] what the device does when the
    app ends, one of the end policies that the kind has.  A parameter with a
    default may be left out, and so may the end policy.  A line that no entry
    takes, a device without a line, and two lines of one device are refused, each
    with what to write instead.  Whether the board has the name, and what of a
    line it admits, is not known here: the image asks, and the board's firmware
    answers when it loads the app. *)

type t

(** The key of the table in a project file. *)
val key : string

(** The table of the top level of a project file, for a judge of
    [Toml_table.read]: refused where the key holds no table. *)
val of_top : Toml_table.t -> t

(** [line table field] is the line of the device of [field], where the file
    states it. *)
val line : t -> string -> int option

(** The fields that the table has a line for, in the file's order. *)
val fields : t -> string list

(** Whether the file states a line for the device of that field. *)
val states : t -> string -> bool

(** [refuse_misplaced table field ~kind ~header ~line] refuses a line for the device
    of [field], if there is one: a device of its [kind] is stated by [line] under
    [header]. *)
val refuse_misplaced : t -> string -> kind:string -> header:string -> line:string -> unit

(** [requests table taken] is what the image asks for each device of [taken], by the
    name of its field.  A refusal ends the [Toml_table.judged] around it. *)
val requests : t -> Taken_device.t list -> (string * Container.request) list
