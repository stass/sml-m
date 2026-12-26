(** The table [bluetooth] of an app's project file: the board's name, the services
    with their characteristics, and what is advertised.  The text is untrusted.

    Every line is held to what the board's own check asks of it (spec/bluetooth),
    so that a fault is told with its line, and what states no identifier has the
    one that its names give.  Which lines the program takes is not known
    here. *)

(** A characteristic, whose [name] is the field that a program takes it by.
    [line] is its own table, [identifier] its own identifier, [bytes] the
    greatest length of its value, [first] the value until somebody writes, and
    [place] counts the characteristics of its service that stand before it. *)
type characteristic = {
  name : string;
  line : Toml_table.t;
  identifier : Bluetooth_identifier.t;
  bytes : int;
  first : string;
  phone : Bluetooth.right list;
  place : int;
}

type service = {
  service_name : string;
  table : Toml_table.t;
  service_identifier : Bluetooth_identifier.t;
  characteristics : characteristic list;  (** in the order of their lines *)
}

(** The line of data: the field that a program takes it by, its own table, what it
    goes out under and its greatest length. *)
type data = {
  data_name : string;
  data_line : Toml_table.t;
  key : Bluetooth_advertisement.key;
  data_bytes : int;
}

type t = {
  top : Toml_table.t;  (** of the file *)
  board_name : string option;  (** [None] for the board's own *)
  services : service list;  (** in the order of their tables *)
  listed : service list;  (** in the order of the list *)
  advertisement : Toml_table.t option;  (** the table that has the list and the data *)
  data : data option;
}

(** The key of the table in a project file. *)
val key : string

(** What the table of a service of that name is called, and that of what is
    advertised. *)
val service_header : string -> string

val advertisement_header : string

(** The least lines of a characteristic and of the data, behind their names. *)
val example : string

val data_example : string

(** [of_top top ~is_device] is what the top level [top] of a project file states of
    it, for a judge of [Toml_table.read].  [is_device name] says whether another table
    of the file has a line for a device of that name, which no
    line here then has. *)
val of_top : Toml_table.t -> is_device:(string -> bool) -> t
