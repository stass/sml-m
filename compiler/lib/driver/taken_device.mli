(** The devices that the entries of a program's process classes take, each of
    which has a line of the project file under the name of its field. *)

(** [process_class] and [process] are the name and the table of the class. *)
type t = {
  field : string;
  kind : Device_kind.t;
  process_class : string;
  process : Toml_table.t;
}

(** [of_classes classes ~kinds] are those of [classes], the process classes in the
    file's order, each its name, its table and the devices that its entry takes,
    whose kinds [kinds] declare.  Two devices of one name are refused, which
    ends the [Toml_table.judged] around it. *)
val of_classes :
  (string * Toml_table.t * Process_entry.device list) list ->
  kinds:Device_kind.structure list ->
  t list

(** [each_with_earlier judge items] applies [judge] to each item and those before
    it, the nearest first. *)
val each_with_earlier : ('a list -> 'a -> unit) -> 'a list -> unit
