(* The app of a source text and its process classes, as the evaluator runs it
   (App_run): the program parsed, typed with the services of its classes and
   its matches checked.  The check of its messages is a build's (Driver). *)

let or_fail describe = function Ok answer -> answer | Error error -> failwith (describe error)

let entry_of (closed : Infer.closed) ({ name; entry; _ } : Manifest.process_class) =
  match Process_entry.find closed.environment closed.typed entry with
  | Ok entry -> entry
  | Error (Unbound | Not_function | Polymorphic _) ->
      failwith ("the entry of class " ^ name ^ " starts no process")

let probe =
  "structure = \"Probe\"\n\
   [kind.device]\n\
   ends = [\"off\"]\n\
   default_end = \"off\"\n\
   [kind.device.operations]\n\
   read = { form = \"call\", arguments = [\"u8\", \"bool\"], results = [\"i8\"], price = 2, \
   errors = { Lost = [\"u8\"], Busy = [] } }\n\
   wide = { form = \"call\", arguments = [\"u64\"], results = [\"u64\"], price = 1 }\n\
   ready = { form = \"call\", results = [\"bool\", \"u16\"], price = 0 }\n\
   drop = { form = \"call\", price = 0 }\n\
   part = { form = \"take_prefix\", price = 1, errors = { Lost = [\"u32\"] } }\n\
   send = { form = \"fill\", arguments = [\"u8\"], price = 1, errors = { Busy = [] } }\n\
   stringEqual = { form = \"call\", price = 0 }\n\
   take = { form = \"take\", price = 1, errors = { Empty = [] } }\n"

(* A take whose refusal carries a word, which no kind of the release has. *)
let tag =
  "structure = \"Tag\"\n\
   [kind.device]\n\
   ends = [\"off\"]\n\
   default_end = \"off\"\n\
   [kind.device.operations]\n\
   identify = { form = \"take\", price = 1, errors = { Refused = [\"u32\"] } }\n"

let kinds =
  match Kinds.with_product [ ("probe.toml", probe); ("tag.toml", tag) ] with
  | Ok kinds -> kinds
  | Error reason -> failwith reason

let service_of ({ name; entry; start; _ } : Manifest.process_class) : Infer.service option =
  if start = 1 then Some { class_name = name; entry } else None

let libraries_of ?(files = []) ?(shipped = Shipped_libraries.all) (manifest : Manifest.t) =
  let reader ~path ~limit : Libraries.file =
    match List.assoc_opt path files with
    | None -> Absent
    | Some text when String.length text > limit -> Refused "it is larger than the limit"
    | Some text -> Contents text
  in
  Libraries.read reader ~shipped manifest.libraries
  |> Result.map_error (fun ({ text; place = _ } : Toml_table.refused) -> text)

let app ?(kinds = kinds) ?(basis = Basis.declarations) ?libraries ?(number = 0) ?(chance = 0L) ?(sounds = []) ~step_bound (manifest : Manifest.t) text =
  let libraries =
    match libraries with
    | Some libraries -> libraries
    | None -> or_fail Fun.id (libraries_of manifest)
  in
  let program = or_fail Parse.describe (Parse.program ~path:"p.sml" text) in
  let closed =
    or_fail Type_error.describe
      (Infer.app ~basis:(basis ()) ~kinds
         ~libraries:(or_fail Parse.describe (Libraries.declarations libraries)) ~services:(List.filter_map service_of manifest.classes)
         ~sounds
         program)
  in
  let closed =
    or_fail
      (fun errors -> String.concat "\n" (List.map Match_check.describe errors))
      (Match_check.closed closed)
    |> Match_check.closed_program
  in
  let restarts_of ({ on_fault; on_exit; limit; window_ms } : Container.restart) : Restart_rule.stated =
    {
      on_fault =
        (match on_fault with
        | Fault_policy_stop -> Stay_ended
        | Fault_policy_restart -> Restart
        | Fault_policy_restart_app -> Restart_app);
      on_return =
        (match on_exit with Exit_policy_stop -> Stay_ended | Exit_policy_restart -> Restart);
      limit;
      window_ms;
    }
  in
  let class_of (stated : Manifest.process_class) : App_run.process_class =
    {
      name = stated.name;
      entry = entry_of closed stated;
      start = stated.start;
      slots = stated.slots;
      registrations = Option.value stated.registrations ~default:0;
      restarts = Option.map restarts_of stated.restart;
    }
  in
  or_fail Eval.describe_stop
    (App_run.app closed.typed
       (List.map class_of manifest.classes)
       ~number ~message_limit:manifest.max_message_bytes ~tick_hz:1000 ~chance ~step_bound)

let manifest_at path text =
  match Manifest.read ~path text with
  | Ok manifest -> manifest
  | Error { Toml_table.text = text; _ } -> failwith text

let manifest = manifest_at "p.toml"

let process_class lines = List.hd (manifest ("[[process]]\n" ^ lines)).classes
let no_devices = (manifest "").devices
let no_bluetooth = (manifest "").bluetooth
let no_store = (manifest "").store
let no_sounds = (manifest "").sounds
let no_libraries = (manifest "").libraries

let devices bound =
  let line (field, entry) = Printf.sprintf "%s = %s\n" field entry in
  (manifest ("[devices]\n" ^ String.concat "" (List.map line bound))).devices

let no_table = (manifest "").app

let slots_text addresses =
  String.concat ", " (List.map (fun ({ slot; _ } : Value.address) -> string_of_int slot) addresses)

let owed_text : App_run.choice -> string = function
  | Start { slot; _ } -> Printf.sprintf "start %d" slot
  | Tell { process = { slot; _ }; token } -> Printf.sprintf "tell %d of %d" slot token
  | Clean { slot; _ } -> Printf.sprintf "clean %d" slot
  | Begin { slot; _ } -> Printf.sprintf "begin %d" slot
  | Halt { slot; _ } -> Printf.sprintf "halt %d" slot
  | Restart -> "restart"
  | Turn _ | Observe _ | Fire _ | Signal _ | Stop -> "no choice that is owed"

let ending_text : App_run.ending -> string = function
  | Quiet { waiting = [] } -> "quiet"
  | Quiet { waiting } -> "quiet, waiting: " ^ slots_text waiting
  | Sleeps { waiting; wake } -> Printf.sprintf "until %Ld, waiting: %s" wake (slots_text waiting)
  | Schedule_ended { ready; due; owed } ->
      let due = List.map (fun ({ token; _ } : App_run.timer) -> string_of_int token) due in
      let part name = function [] -> "" | words -> "; " ^ name ^ ": " ^ String.concat ", " words in
      "ready: " ^ slots_text ready ^ part "due" due ^ part "owed" (List.map owed_text owed)
  | Misfit { choice; misfit } ->
      Printf.sprintf "choice %d: %s" choice
        (match misfit with
        | No_process -> "no process"
        | Waits -> "waits"
        | Not_a_send -> "not a send"
        | Not_a_resource_fault -> "not a resource fault"
        | Not_due -> "not due"
        | Not_watched -> "not watched"
        | Not_a_call -> "not a call"
        | Already_lent -> "already lent"
        | Not_an_opening -> "not an opening"
        | Not_a_reading -> "not a reading"
        | Not_started -> "not started"
        | App_halted -> "app halted"
        | Not_owed -> "not owed")
  | Evaluation_stopped { process; stopped } ->
      Printf.sprintf "%s: %s" (slots_text [ process ]) (Eval.describe_stop stopped)

let rec run_out app choices =
  let run = App_run.run app choices in
  let is_cleanup = function
    | App_run.Clean _ | Tell _ -> true
    | Turn _ | Observe _ | Fire _ | Signal _ | Start _ | Begin _ | Halt _ | Restart | Stop -> false
  in
  match run.ending with
  | Schedule_ended { owed; _ } when List.exists is_cleanup owed ->
      run_out app (choices @ List.filter is_cleanup owed)
  | Schedule_ended _ | Quiet _ | Sleeps _ | Misfit _ | Evaluation_stopped _ -> run

let text_of ({ events; ending } : App_run.run) =
  let tells : App_run.event -> bool = function
    | Cleaned { begins_at = None; _ } -> false
    | Cleaned { begins_at = Some _; _ } | Acted _ | Observed _ | Fired _ | Signaled _ | Started _ | Told _ | Began _ | Halted _
    | Restarted _ | Stopped_by_host ->
        true
  in
  List.map App_run.describe_event (List.filter tells events) @ [ ending_text ending ]
