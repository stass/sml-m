(* Spawns: see spawns.mli. *)

(* A count of slots for an author to start from. *)
let suggested_slots = 8

let process_header = "[[process]]"

(* [lines] as a diagnostic has them, each on a line of its own. *)
let lines_of lines =
  String.concat "" (List.map (fun line -> if line = "" then "\n" else "\n  " ^ line) lines)

(* How a program comes to a class for the function [entry]: the lines for its
   project file.  A file without a table of a process stands for one that starts at
   main, which the first table written ends, so main's is written too. *)
let class_to_add (manifest : Manifest.t) entry =
  let table entry rest = process_header :: Printf.sprintf "entry = \"%s\"" entry :: rest in
  let spawned = table entry [ "start = 0"; Printf.sprintf "slots = %d" suggested_slots ] in
  let is_stated (stated : Manifest.process_class) =
    Option.is_some (Toml_table.line stated.table)
  in
  let implied = List.filter (fun stated -> not (is_stated stated)) manifest.classes in
  let added =
    List.concat_map
      (fun (stated : Manifest.process_class) ->
        table (Process_entry.spelled stated.entry) [] @ [ "" ])
      implied
    @ spawned
  in
  (match Toml_table.path manifest.app with
  | Some path -> Printf.sprintf "Add it to %s:" path
  | None -> "The build has no project file: write one, such as app.toml, with")
  ^ lines_of added

(* Why a class with [start] above 0 is not one to spawn, and how its processes are
   reached. *)
let started name (stated : Manifest.process_class) =
  let how_stated =
    if Toml_table.states stated.table "start" then Printf.sprintf "start = %d" stated.start
    else Toml_table.without stated.table "start"
  in
  let place =
    match (Toml_table.path stated.table, Toml_table.line stated.table) with
    | Some path, Some line -> Printf.sprintf "%s:%d: %s" path line how_stated
    | (Some _ | None), _ -> how_stated
  in
  Printf.sprintf
    "%s starts with the app (%s), so the program does not start it.  For a process that it \
     starts, write start = 0 and a count of slots, such as slots = %d; %s"
    name place suggested_slots
    (if stated.start = 1 then
       Printf.sprintf "to send to the one that runs, write Service.send (Services.%s, message)"
         stated.name
     else "one that runs is reached by the address that it sends")

let several name classes =
  Printf.sprintf
    "%s is the entry of the process classes %s, all with start = 0, and a spawn does not say \
     which: give each a function of its own, as in fun another (x, inbox) = %s (x, inbox)"
    name
    (Toml_table.listed (List.map (fun (stated : Manifest.process_class) -> stated.name) classes))
    name

let hidden name (entry : Value_var.t) =
  Printf.sprintf
    "%s, declared at %s, has no name where the program ends, so no process class can start \
     at it: a later declaration of the name, a local or a signature hides it"
    name
    (Span.describe (Value_var.span entry))

let another name entry class_name meant =
  Printf.sprintf
    "%s is here the one declared at %s, and the process class %s starts at the one declared \
     at %s: give one of the two another name"
    name
    (Span.describe (Value_var.span entry))
    class_name
    (Span.describe (Value_var.span meant))

let no_function name =
  Printf.sprintf
    "%s is not a function that a top-level fun declares, and a process starts only at one: \
     write the plain name of that function"
    name

(* Why the messages [shown] of a process that starts at [entry] are not those that
   the function's declaration gives it.  Only a type that the declaration leaves
   free, which is unit, can be shown as another. *)
let other_messages (closed : Infer.closed) name entry shown =
  let is_free =
    match Process_entry.declaration closed.typed entry with
    | Some (Ok { free_messages }) -> free_messages
    | Some (Error _) | None -> false
  in
  (* An abstract type that is unit inside is another: its structure gave out no
     value of it. *)
  if (not is_free) || Process_entry.is_plain_unit shown then None
  else
    Some
      (Printf.sprintf
         "a signature gives the messages of %s the type %s, and its declaration at %s leaves \
          their type free, which is then unit: annotate the mailbox there, as in \
          `mailbox : t Process.mailbox`"
         name
         (String.concat "" (Types.describe [ shown ]))
         (Span.describe (Value_var.span entry)))

let entry (closed : Infer.closed) found : (Process_entry.t, Process_entry.refusal) result =
  match found with
  | Error _ -> found
  | Ok ({ var; _ } : Process_entry.t) -> (
      match Process_entry.declaration closed.typed var with
      | Some (Error ty) -> Error (Polymorphic { var; ty })
      | Some (Ok _) | None -> found)

(* The class of a [Manifest.t] with the function that its entry names. *)
type bound = { stated : Manifest.process_class; starts_at : Value_var.t option }

let refusal manifest (closed : Infer.closed) ({ entry; name; span; messages } : Infer.spawn) =
  let spelled = Process_entry.spelled name in
  let bound =
    List.map
      (fun (stated : Manifest.process_class) ->
        { stated; starts_at = Process_entry.binder closed.environment stated.entry })
      manifest.Manifest.classes
  in
  let spawned, started_ones = List.partition (fun { stated; _ } -> stated.start = 0) bound in
  let of_entry classes =
    List.filter
      (fun { starts_at; stated = _ } ->
        Option.fold ~none:false ~some:(Value_var.equal entry) starts_at)
      classes
  in
  let namesake { stated; starts_at } =
    if String.equal (Process_entry.spelled stated.entry) spelled then
      Option.map (fun meant -> another spelled entry stated.name meant) starts_at
    else None
  in
  let why =
    match (of_entry spawned, of_entry started_ones) with
    | [ _ ], _ -> other_messages closed spelled entry messages
    | (_ :: _ :: _ as classes), _ ->
        Some (several spelled (List.map (fun { stated; _ } -> stated) classes))
    | [], { stated; _ } :: _ -> Some (started spelled stated)
    | [], [] -> (
        match List.find_map namesake spawned with
        | Some _ as why -> why
        | None -> (
            match
              ( Process_entry.declaration closed.typed entry,
                Process_entry.path closed.environment entry )
            with
            | None, _ -> Some (no_function spelled)
            | Some _, None -> Some (hidden spelled entry)
            | Some _, Some path ->
                Some
                  (Printf.sprintf "%s is not a process that this program can start.  %s"
                     spelled
                     (class_to_add manifest (Process_entry.spelled path)))))
  in
  Option.map (fun why -> Span.describe span ^ ": " ^ why) why

(* A class whose entry's name shows other messages than its declaration gives. *)
let class_refusal (closed : Infer.closed) (stated : Manifest.process_class) =
  if stated.start > 0 then None
  else
    match Process_entry.declared closed.environment stated.entry with
    | None -> None
    | Some found ->
        Option.bind (Process_entry.messages found.ty) (fun shown ->
            Option.map
              (fun why ->
                Printf.sprintf "%s: process class %s: %s"
                  (Span.describe (Value_var.span found.var))
                  stated.name why)
              (other_messages closed (Process_entry.spelled stated.entry) found.var shown))

let refusals manifest (closed : Infer.closed) =
  List.filter_map (class_refusal closed) manifest.Manifest.classes
  @ List.filter_map (refusal manifest closed) closed.spawns
