(** App_fixture: the app of a source text as the evaluator runs it. *)

(** The kinds of device of a release, and two that the tests declare: a
    [Probe.device], whose calls have every sort of answer, and an [I2c.device],
    with a long operation: a fill that starts it and a take of its outcome. *)
val kinds : Device_kind.structure list

(** [libraries_of manifest] is the libraries that [manifest] names, in a project of
    the files [files], each a path and its text, with the libraries [shipped]
    beside them: no file, and those of a release, where none are given. *)
val libraries_of :
  ?files:(string * string) list ->
  ?shipped:Libraries.shipped list ->
  Manifest.t ->
  (Libraries.t, string) result

(** [app ?kinds ?basis ?libraries ?number ?chance ?sounds ~step_bound manifest
    text] is the app of the program [text] with the process classes of [manifest], under
    its message limit, over the kinds [kinds] of device, those above where none
    are given, after [libraries], which are [libraries_of manifest] where none
    are given, after [basis], the Basis where none is given, and with [sounds]; its messages
    name the app by [number] and what it draws follows from [chance], both 0
    where they are not given.  [Failure] where the program has an error.  That
    its messages can be sent is not checked here: a build checks it
    (Driver.app). *)
val app :
  ?kinds:Device_kind.structure list ->
  ?basis:(unit -> Infer.basis) ->
  ?libraries:Libraries.t ->
  ?number:int ->
  ?chance:int64 ->
  ?sounds:Sound_table.sound list ->
  step_bound:int ->
  Manifest.t ->
  string ->
  App_run.t

(** The project file [text], or [Failure] with why it is refused. *)
val manifest : string -> Manifest.t

(** The same of the file at a path. *)
val manifest_at : string -> string -> Manifest.t

(** The class of a file of one [[process]] table with the lines [lines]. *)
val process_class : string -> Manifest.process_class

(** The devices table, the list of libraries and the [app] table of an empty project file. *)
val no_devices : Device_table.t
val no_bluetooth : Bluetooth_lines.t
val no_store : Store_lines.t
val no_sounds : Sound_table.t
val no_libraries : Library_names.t

(** The devices table that gives each field the value beside it, in TOML: the name
    of a board's entry, or a table with it. *)
val devices : (string * string) list -> Device_table.t

val no_table : Toml_table.t

(** How a run ended, in a few words that name the slots of its processes. *)
val ending_text : App_run.ending -> string

(** The run of the choices, and behind them the cleanups that its ended processes
    owe. *)
val run_out : App_run.t -> App_run.choice list -> App_run.run

(** The events of a run in words, and behind them how it ended.  A cleanup that
    no restart follows is left out. *)
val text_of : App_run.run -> string list
