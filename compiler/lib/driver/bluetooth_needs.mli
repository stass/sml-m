(** What an image asks for of the lines of [bluetooth] (Bluetooth_lines): a
    device for each characteristic and for the line of data, which a process takes,
    or a setting for a name and a list that stand without data. *)

(** Whether the device is of a kind that these lines state. *)
val is_stated_here : Taken_device.t -> bool

(** The least line that states the device, one of a kind that is stated here,
    behind the header of the table that it stands in. *)
val least_line : Taken_device.t -> string * string

(** [requests lines ~taken ~others] is what the image asks for each of [taken], the
    devices of the program whose kinds these lines state, by the name of its
    field; [others] are those of other kinds.  A line that no entry takes and a
    device without a line are refused, which ends the [Toml_table.judged]
    around it. *)
val requests :
  Bluetooth_lines.t ->
  taken:Taken_device.t list ->
  others:Taken_device.t list ->
  (string * Container.request) list

(** [settings lines ~kinds] are the settings that they make, whose kinds are among
    [kinds]. *)
val settings : Bluetooth_lines.t -> kinds:Device_kind.structure list -> Container.need list

(** [line_of_field lines field] is the line of the project file that states the
    device of [field]; [None] where no line here does. *)
val line_of_field : Bluetooth_lines.t -> string -> int option

(** The line at which the file opens what the settings are made from. *)
val line_of_settings : Bluetooth_lines.t -> int option

(** The part of a listing that shows the name, the services, each identifier and
    whether the file states it, or "" for a file that states nothing of it. *)
val listing : Bluetooth_lines.t -> string
