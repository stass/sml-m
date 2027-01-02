(** What an image asks for of a project file: a device of the board for each that
    the program's process classes take, stated in [devices], [bluetooth] or
    [store] as its kind has it, and the app's settings. *)

(** [requests manifest ~kinds devices] is what the image asks for each device of
    [devices], those that each of the manifest's classes takes, in the order of
    the classes, by the name of its field; or why the project file is refused, as
    [Toml_table.read] says it.  [kinds] declare the devices' kinds. *)
val requests :
  Manifest.t ->
  kinds:Device_kind.structure list ->
  Process_entry.device list list ->
  ((string * Container.request) list, Toml_table.refused) result

(** [settings manifest ~kinds] are the settings of the app, whose kinds are among
    [kinds]. *)
val settings : Manifest.t -> kinds:Device_kind.structure list -> Container.need list
