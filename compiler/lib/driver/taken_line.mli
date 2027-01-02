(** The lines of a project file that a program takes each by its name, in a table other
    than [devices]: one for each device of the kinds that the table states. *)

(** A line: the table that it stands in, its name, the name of its kind, and what it
    states. *)
type 'a t = { table : Toml_table.t; name : string; kind : string; stated : 'a }

(** [matched lines ~taken ~others ~unstated] is, for each of [taken], the devices of the
    program of these kinds, the line of its name and kind; [others] are those of other
    kinds.  A line that no entry takes is refused, and for a device without a line
    [unstated] refuses it.  A refusal ends the [Toml_table.judged] around it. *)
val matched :
  'a t list ->
  taken:Taken_device.t list ->
  others:Taken_device.t list ->
  unstated:(Taken_device.t -> 'a t) ->
  (Taken_device.t * 'a t) list

(** [refuse_unstated top device ~table ~header ~line] refuses a device without a line:
    [line], which states it, is to stand under [header], in [table] where the file [top]
    has such a table. *)
val refuse_unstated :
  Toml_table.t -> Taken_device.t -> table:Toml_table.t option -> header:string -> line:string -> 'a

(** [line_of_field lines field] is the line of the file at which [field] is stated. *)
val line_of_field : 'a t list -> string -> int option

(** [request kind ~entry value_of] asks for the board's [entry] with the default end and,
    for each parameter of [kind], the value that [value_of] has for its name. *)
val request :
  Device_kind.t -> entry:string -> (string -> Container.value) -> Container.request
