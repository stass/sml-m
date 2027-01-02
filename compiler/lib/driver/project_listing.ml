(* Project_listing: see project_listing.mli. *)

(* A line of the table [table]: the key, its value as the format spells it, and
   where the value is from. *)
let line table key value =
  Printf.sprintf "%-32s # %s\n" (key ^ " = " ^ value)
    (if Toml_table.states table key then "stated" else "default")

let number table key value = line table key (string_of_int value)
let bytes table key value = line table key (Int64.to_string value)
let word table key value = line table key ("\"" ^ value ^ "\"")
let unused key reason = Printf.sprintf "# %s: none, since %s\n" key reason

let memory : Image.process_memory -> string = function Normal -> "normal" | Fast -> "fast"

let on_fault : Image.fault_policy -> string = function
  | Fault_policy_stop -> "stop"
  | Fault_policy_restart -> "restart"
  | Fault_policy_restart_app -> "restart-app"

let on_exit : Image.exit_policy -> string = function
  | Exit_policy_stop -> "stop"
  | Exit_policy_restart -> "restart"

let ring table ({ mailbox; mailbox_bytes; _ } : Container.process_class) =
  let reason = "no operation of the program uses a mailbox of the class" in
  [ (if mailbox_bytes > 0L then bytes table "mailbox_bytes" mailbox_bytes
     else unused "mailbox_bytes" reason);
    (match mailbox with
    | Some { registrations; descriptor = _ } -> number table "registrations" registrations
    | None -> unused "registrations" reason) ]

let ends table : Container.restart option -> string list = function
  | Some restart ->
      [ word table "on_fault" (on_fault restart.on_fault);
        word table "on_exit" (on_exit restart.on_exit);
        number table "restart_limit" restart.limit;
        line table "restart_window_ms" (Int64.to_string restart.window_ms) ]
  | None ->
      [ word table "on_fault" (on_fault Fault_policy_stop);
        word table "on_exit" (on_exit Exit_policy_stop);
        unused "restart_limit, restart_window_ms" "the class never restarts" ]

(* The most functions of a chain that a line names at each of its ends. *)
let shown_at_ends = 4

let chain (depth : Call_depth.depth) =
  let names = List.map Core_name.func_text depth.frames in
  let count = List.length names in
  let left_out = count - (2 * shown_at_ends) in
  let shown =
    if left_out <= 1 then names
    else
      List.filteri (fun at _ -> at < shown_at_ends) names
      @ [ Printf.sprintf "(%d more)" left_out ]
      @ List.filteri (fun at _ -> at >= count - shown_at_ends) names
  in
  String.concat " > " shown

(* Why a stack that the file does not state has its size. *)
let stack_origin ({ unbounded; _ } as depth : Call_depth.depth) bytes =
  match unbounded with
  | None -> "derived: " ^ chain depth
  | Some { caller; place; through_value } ->
      let at = Span.describe (Place.span place) and caller = Core_name.func_text caller in
      Printf.sprintf "%s, since nothing bounds the calls: %s"
        (if Int64.equal bytes (Int64.of_int Budget.default_stack_bytes) then "default"
         else "more than the default, for " ^ chain depth)
        (if through_value then
           Printf.sprintf
             "the function value that %s calls at %s may run a function again that has not returned"
             caller at
         else Printf.sprintf "the call at %s runs %s again before it returns" at caller)

let stack table depth size =
  let key = "stack_bytes" in
  if Toml_table.states table key then bytes table key size
  else Printf.sprintf "%-32s # %s\n" (Printf.sprintf "%s = %Ld" key size) (stack_origin depth size)

(* A heap that the file does not state is an equal share or the least heap, for
   each of [sharing] slots: a share is what a board with room gives, and the
   least heap the least that any gives. *)
let heap table ~sharing ~shared_heap (built : Container.process_class) =
  let key = "heap_space_bytes" in
  match (built.heap_space_bytes, (shared_heap : Container.shared_heap option)) with
  | None, Some { share; least } ->
    let shared = share > least in
    Printf.sprintf "%-32s # default, %s %d slot%s%s\n"
      (Printf.sprintf "%s = %Ld" key share)
      (if shared then
         Printf.sprintf "%d bytes shared among" Budget.default_memory_bytes
       else "the least heap, for")
      sharing
      (if sharing = 1 then "" else "s")
      (if shared then Printf.sprintf ", or down to %Ld on a board with less room" least
       else "")
  | Some _, _ | None, None -> bytes table key (Shared_heap.most shared_heap built)

let class_table ~sharing ~shared_heap (stated : Manifest.process_class) ((built : Container.process_class), depth) =
  let table = stated.table in
  String.concat ""
    ([ "\n[[process]]\n";
       word table "name" stated.name;
       word table "entry" (Process_entry.spelled stated.entry);
       number table "start" built.start;
       number table "slots" built.slots;
       word table "memory" (memory built.memory);
       stack table depth built.stack_bytes;
       heap table ~sharing ~shared_heap built;
       bytes table "scratch_bytes" built.scratch_bytes ]
    @ ring table built @ ends table built.restart)

let text_queue = function
  | None -> ""
  | Some bytes -> Printf.sprintf "# text queue: %d bytes, for what `Log.line` says\n" bytes

let text (manifest : Manifest.t) ~libraries ~text_ring_bytes ~shared_heap classes =
  "project file\n" ^ Libraries.listing libraries ^ "[app]\n"
  ^ number manifest.app "max_message_bytes" manifest.max_message_bytes
  ^ text_queue text_ring_bytes
  ^ String.concat ""
      (List.map2
         (class_table ~sharing:(Shared_heap.slots manifest.classes) ~shared_heap)
         manifest.classes classes)
  ^ Bluetooth_needs.listing manifest.bluetooth
  ^ Store_needs.listing manifest.store
  ^ "\n"
