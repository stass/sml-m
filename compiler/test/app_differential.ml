(* Compiled apps of several processes against the evaluator: each program is
   built, run on the runtime by the app runners (runtime/test/app_runner.c)
   and evaluated under the schedule that each run took.  They must agree on
   every act of every process: the bytes of each message, the outcome of each
   send, what each look-up found, and each process's return or fault.

     app_differential RUNNERS_DIR APPS_DIR DEVICE_APPS_DIR NOTE WALKTHROUGH WORK_DIR CONVERTER_DIR SONAR_DIR
                      CLIMATE_DIR SCREEN_DIR STORE_DESIGN

   The apps of APPS_DIR (runtime/test/apps/), each a source and its manifest, are among
   them, and those of DEVICE_APPS_DIR (runtime/test/device_apps/), which take a device:
   the runners here have a driver for it, and the boards' test firmware, which holds
   each app of APPS_DIR, has none. So are the programs that NOTE, a note for
   programmers, shows (App_programs.of_note), and those of WALKTHROUGH that start
   processes (App_programs.of_walkthrough), and the programs of CONVERTER_DIR
   (examples/dial/), SONAR_DIR (examples/sonar/), CLIMATE_DIR (examples/climate/) and
   SCREEN_DIR (examples/screen/), which never return: the host stops them. The game of
   STORE_DESIGN, the first program of that file, and programs that keep numbers run one behind
   another over one memory. A program runs under each dispatch strategy,
   with a collection at every collection point, in large and small grants and in single
   steps, and built with choices of the compiler off. The schedules differ, so what does
   not depend on one is compared between the runs as well. Then each runner with a
   seeded fault must be caught. Prints one line per failure and exits 1 if there was
   any. *)

exception Failed of string

let fail fmt = Printf.ksprintf (fun text -> raise (Failed text)) fmt

(* ---- The record of a run ---- *)

(* The classes with a service, in the order of their numbers. *)
let services classes =
  List.filter (fun (stated : Manifest.process_class) -> stated.start = 1) classes

let bytes_of_hex text =
  if text = "-" then Some ""
  else if String.length text mod 2 <> 0 then None
  else
    let byte index = int_of_string_opt ("0x" ^ String.sub text (2 * index) 2) in
    let bytes = List.init (String.length text / 2) byte in
    if List.mem None bytes then None
    else Some (String.of_seq (Seq.map Char.chr (List.to_seq (List.filter_map Fun.id bytes))))

(* An act as the runner printed it, and of a send that found no room the bytes
   of its message, which no act holds. *)
type line = { event : App_run.event; found_no_room : int option }

let act_of_line classes line =
  let bad () = fail "the runner printed: %s" (String.escaped line) in
  let number text = match int_of_string_opt text with Some n -> n | None -> bad () in
  (* Up to the greatest u64. *)
  let unsigned text =
    match Int64.of_string_opt ("0u" ^ text) with
    | Some bits -> Exact.of_unsigned_int64 bits
    | None -> bad ()
  in
  (* A number of a signed type, or up to the greatest u64. *)
  let integer text =
    if String.starts_with ~prefix:"-" text then Exact.of_int (number text) else unsigned text
  in
  let address slot generation : Value.address =
    { slot = number slot; generation = number generation }
  in
  let service text =
    match List.nth_opt (services classes) (number text) with
    | Some (stated : Manifest.process_class) -> stated.name
    | None -> bad ()
  in
  let end_kind text =
    match Isa.end_kind_of_number (number text) with Some kind -> kind | None -> bad ()
  in
  let spawned : _ -> App_run.spawned = function
    | [ "no_slot" ] -> Began_none No_slot
    | [ "too_large" ] -> Began_none Argument_too_large
    | [ slot; generation; hex ] -> (
        match bytes_of_hex hex with
        | Some bytes -> Began_with { process = address slot generation; bytes }
        | None -> bad ())
    | _ -> bad ()
  in
  let sent : _ -> App_run.sent = function
    | [ "full"; _ ] -> Refused Full
    | [ "closed" ] -> Refused Closed
    | [ "too_large" ] -> Refused Too_large
    | [ hex ] -> (match bytes_of_hex hex with Some bytes -> Delivered bytes | None -> bad ())
    | _ -> bad ()
  in
  let sent_to destination answer = App_run.Sent { destination; sent = sent answer } in
  (* What crossed at an operation of a device, and what its driver answered. *)
  let split_at_equals crossed =
    let rec split arguments = function
      | "=" :: answers -> (List.rev arguments, answers)
      | argument :: rest -> split (argument :: arguments) rest
      | [] -> bad ()
    in
    split [] crossed
  in
  let no_room = function
    | "send" :: act -> (
        match List.rev act with bytes :: "full" :: _ -> Some (number bytes) | _ -> None)
    | _ -> None
  in
  match String.split_on_char ' ' line with
  | [ "stopped" ] -> { event = Stopped_by_host; found_no_room = None }
  | [ "clock"; value ] -> { event = Observed (Int64.of_int (number value)); found_no_room = None }
  | [ "fired"; slot; generation; token; count ] ->
      { event =
          Fired
            { process = address slot generation; token = number token; count = Int64.of_int (number count) };
        found_no_room = None }
  | [ "told"; slot; generation; token; kind ] ->
      { event =
          Told
            { process = address slot generation; token = number token; ended = end_kind kind };
        found_no_room = None }
  | [ "signaled"; slot; generation; device; token ] ->
      { event =
          Signaled
            { process = address slot generation; device = number device; token = number token };
        found_no_room = None }
  | slot :: generation :: (([ "started" ] | [ "begun" ] | [ "halted" ] | "cleaned" :: _) as what) ->
      let process = address slot generation in
      let event : App_run.event =
        match what with
        | [ "started" ] -> Started process
        | [ "begun" ] -> Began process
        | [ "halted" ] -> Halted process
        | [ "cleaned"; count ] -> Cleaned { process; discarded = number count; begins_at = None }
        | [ "cleaned"; count; ticks ] ->
            Cleaned { process; discarded = number count; begins_at = Some (Int64.of_int (number ticks)) }
        | _ -> bad ()
      in
      { event; found_no_room = None }
  | "restarted" :: due :: processes ->
      let rec addresses = function
        | slot :: generation :: rest -> address slot generation :: addresses rest
        | [] -> []
        | [ _ ] -> bad ()
      in
      { event = Restarted { due = Int64.of_int (number due); processes = addresses processes };
        found_no_room = None }
  | slot :: generation :: words ->
      let act =
        match words with
        | "send" :: "process" :: slot :: generation :: answer ->
            sent_to (To_process (address slot generation)) answer
        | "send" :: "service" :: named :: answer ->
            sent_to (To_service { class_name = service named }) answer
        | [ "receive"; hex ] -> (
            match bytes_of_hex hex with Some bytes -> App_run.Received bytes | None -> bad ())
        | [ "tick"; token; missed; hex ] -> (
            match bytes_of_hex hex with
            | Some bytes ->
                Received_from_timer { token = number token; missed = Int64.of_int (number missed); bytes }
            | None -> bad ())
        | [ "expected"; target; serial; token ] ->
            Expected
              { target = { target = number target; serial = number serial }; token = number token }
        | "reply" :: target :: serial :: answer ->
            Replied
              { target = { target = number target; serial = number serial }; sent = sent answer }
        | [ "answer"; token; hex ] -> (
            match bytes_of_hex hex with
            | Some bytes -> Received_answer { token = number token; bytes }
            | None -> bad ())
        | [ "signal"; token; hex ] -> (
            match bytes_of_hex hex with
            | Some bytes -> Received_signal { token = number token; bytes }
            | None -> bad ())
        | [ "takes"; slot ] -> Took_slot (number slot)
        | "spawned" :: class_number :: answer -> (
            match List.nth_opt classes (number class_number) with
            | Some (stated : Manifest.process_class) ->
                Spawned { class_name = stated.name; spawned = spawned answer }
            | None -> bad ())
        | [ "monitored"; slot; generation; token ] ->
            Monitored { watched = address slot generation; token = number token }
        | [ "ended"; token; kind; hex ] -> (
            match bytes_of_hex hex with
            | Some bytes ->
                Received_end { token = number token; ended = end_kind kind; bytes }
            | None -> bad ())
        | [ "removed" ] -> Removed_marker
        | [ "registered"; token; due ] ->
            Registered { token = number token; due = Int64.of_int (number due) }
        | [ "watched"; device; token ] ->
            Watched { device = number device; token = number token }
        | [ "canceled"; token ] -> Canceled (number token)
        | "said" :: hex :: cut -> (
            match (bytes_of_hex hex, cut) with
            | Some text, [] -> Said { text; cut = false }
            | Some text, [ "cut" ] -> Said { text; cut = true }
            | _ -> bad ())
        | [ "gave_up" ] -> Gave_up
        | [ "slept" ] -> Slept
        | "called" :: device :: operation :: crossed ->
            let arguments, answers = split_at_equals crossed in
            let numbers = List.map integer in
            Called
              { device = number device; operation = number operation;
                arguments = numbers arguments; answers = numbers answers }
        | "opened" :: device :: operation :: crossed ->
            let arguments, answers = split_at_equals crossed in
            let opening : Eval_types.opening =
              match answers with
              | [ "lent"; hex ] -> (
                  match bytes_of_hex hex with Some bytes -> Lent (Bytes bytes) | None -> bad ())
              | [ "room"; count ] -> Lent (Room (number count))
              | "declined" :: parts -> Declined (List.map integer parts)
              | _ -> bad ()
            in
            Opened
              { device = number device; operation = number operation;
                arguments = List.map integer arguments; opening }
        | "closed" :: device :: operation :: how ->
            let commit : Eval_types.commit =
              match how with
              | [ "whole" ] -> Took_whole
              | [ "prefix"; count ] -> Took_prefix (number count)
              | [ "sent"; hex ] -> (
                  match bytes_of_hex hex with Some bytes -> Sent_bytes bytes | None -> bad ())
              | [ "nothing" ] -> Sent_nothing
              | _ -> bad ()
            in
            Closed { device = number device; operation = number operation; commit }
        | [ "instant"; ticks ] -> Made_instant (Int64.of_int (number ticks))
        | [ "whereis"; named; "none" ] ->
            Looked_up { class_name = service named; found = None }
        | [ "whereis"; named; "1"; slot; generation ] ->
            Looked_up { class_name = service named; found = Some (address slot generation) }
        | [ "returned" ] -> Returned
        | [ "faulted"; name ] -> (
            match List.find_opt (fun f -> (Isa.fault_info f).name = name) Isa.fault_list with
            | Some fault -> Faulted fault
            | None -> bad ())
        | _ -> bad ()
      in
      { event = Acted { process = address slot generation; act }; found_no_room = no_room words }
  | _ -> bad ()

type record = { lines : line list; whole : bool }

let recording { lines; whole } : App_run.recording =
  { events = List.map (fun { event; _ } -> event) lines; whole }

(* An output that goes to its end is the driver's line, and no act of a process. *)
let tells_an_end line =
  match String.split_on_char ' ' line with [ _; _; "left"; _; _ ] -> true | _ -> false

let record_of classes output =
  let printed = List.filter (fun line -> not (tells_an_end line)) (String.split_on_char '\n' output) in
  match List.rev printed with
  | "" :: last :: lines when last = "quiet" || last = "cut" ->
      { lines = List.rev_map (act_of_line classes) lines; whole = last = "quiet" }
  | _ -> fail "the runner printed: %s" (String.escaped output)

(* ---- One run ---- *)

(* [pace] is the ticks that each reading of the clock moves it on by, [stop] the
   clock value from which the host stops the app, and [takes] the runs from one take
   of what the app said to the next, 0 for a host that takes nothing. *)
type run =
  { runner : string; fuel : int; options : int; pace : int; stop : int option; takes : int }

let a_run ?(options = 0) ?(pace = 0) ?stop ?(takes = 0) runner ~fuel =
  { runner; fuel; options; pace; stop; takes }

let arguments_of { fuel; options; pace; stop; takes; _ } =
  let stop = Option.fold ~none:"-" ~some:string_of_int stop in
  List.map string_of_int [ fuel; options; pace ] @ [ stop; string_of_int takes ]

let run_text run = String.concat " " (run.runner :: arguments_of run)
let single_step = 1
let whole_grant = 1_000_000

let runs =
  [
    a_run "app_runner_switch" ~fuel:whole_grant;
    a_run ~options:single_step "app_runner_switch" ~fuel:499;
    a_run "app_runner_goto" ~fuel:1009;
    a_run "app_runner_tail" ~fuel:211;
    a_run ~options:single_step "app_runner_tail" ~fuel:whole_grant;
    a_run "app_runner_collects" ~fuel:whole_grant;
    a_run "app_runner_collects" ~fuel:307;
  ]

(* What a program that reads the clock runs under too: the clock moves while the
   processes run, so that a deadline comes at each point of their work. *)
let paced_runs =
  List.concat_map
    (fun pace ->
      List.map
        (fun fuel -> a_run ~pace "app_runner_switch" ~fuel)
        [ 17; 29; 43; 67; 101; 151 ])
    [ 1; 2; 5 ]
  @ [
      a_run ~pace:1 "app_runner_goto" ~fuel:37;
      a_run ~options:single_step ~pace:1 "app_runner_tail" ~fuel:53;
      a_run ~pace:1 "app_runner_collects" ~fuel:41;
      a_run ~pace:3 "app_runner_collects" ~fuel:97;
    ]

(* The grants of which some end before each step of a short program: from the
   cost of its dearest step on. *)
let every_grant =
  List.init 64 (fun more ->
      a_run "app_runner_switch" ~fuel:(12 + more))

(* The host stops the app at one moment after another: while it runs, in the midst of
   a halt, while it waits to start again and once it has halted for good. *)
let stopped_runs =
  List.init 48 (fun ticks ->
      a_run ~pace:1 ~stop:ticks "app_runner_switch" ~fuel:43)

(* A program that asks a part of the runners for ever, stopped at a value of the clock
   that several of its replies come before. *)
let asking_runs ~stop =
  let pace = 1 in
  [
    a_run ~pace ~stop "app_runner_switch" ~fuel:43;
    a_run ~options:single_step ~pace ~stop "app_runner_switch" ~fuel:499;
    a_run ~pace ~stop "app_runner_goto" ~fuel:1009;
    a_run ~pace ~stop "app_runner_tail" ~fuel:211;
    a_run ~pace ~stop "app_runner_collects" ~fuel:307;
  ]

let image_file work_dir image =
  let path = Filename.concat work_dir "app.img" in
  Out_channel.with_open_bin path (fun channel -> Out_channel.output_string channel image);
  path

let output_limit = 16_000_000

let output_of ?(more = []) ~runners ~image run =
  match
    Spawn.run
      ~program:(Filename.concat runners run.runner)
      ~arguments:((image :: arguments_of run) @ more)
      ~environment:[] ~output_limit ~seconds:60.
  with
  | Ok { ending = Exited 0; output; truncated = false } -> output
  | Ok { ending = Timed_out; _ } -> fail "the runner did not end"
  | Ok { truncated = true; _ } -> fail "the runner said more than %d bytes" output_limit
  | Ok { ending = Exited _ | Signaled _; output; _ } ->
      fail "the runner failed: %s" (String.escaped output)
  | Error reason -> fail "the runner cannot start: %s" reason

let recorded ?more ~runners ~image classes run =
  record_of classes (output_of ?more ~runners ~image run)

(* ---- What must hold of a record ---- *)

(* Slots are numbered through the classes that start processes, in order, and then
   through those that a program spawns. *)
let in_slot_order classes =
  let started, spawned =
    List.partition (fun (stated : Manifest.process_class) -> stated.start > 0) classes
  in
  started @ spawned

(* The bytes of each slot's ring for messages, without those set aside for the
   markers of its registrations.  The classes state both figures (as_built). *)
let rings classes =
  List.concat_map
    (fun (stated : Manifest.process_class) ->
      let aside = Image.marker_bytes * Option.value stated.registrations ~default:0 in
      List.init stated.slots (fun _ -> Int64.to_int (Option.value stated.mailbox_bytes ~default:0L) - aside))
    (in_slot_order classes)

let record_bytes message = Image.record_framing_bytes + ((message + 3) / 4 * 4)

(* The evaluator takes a full mailbox as the runtime says it.  Here a message
   that entered had room, and one refused for want of room had none. *)
let mailboxes_hold ({ classes; _ } : Manifest.t) lines =
  let rings = Array.of_list (rings classes) in
  let queues = Array.map (fun _ -> Queue.create ()) rings in
  let slot_of : App_run.destination -> int = function
    | To_process { slot; _ } -> slot
    | To_service { class_name } ->
        let rec from slot = function
          | (stated : Manifest.process_class) :: rest ->
              if stated.name = class_name then slot else from (slot + stated.slots) rest
          | [] -> fail "no class %s" class_name
        in
        from 0 (in_slot_order classes)
  in
  let used slot = Queue.fold (fun sum bytes -> sum + bytes) 0 queues.(slot) in
  let enters index slot message =
    Queue.add (record_bytes (String.length message)) queues.(slot);
    if used slot > rings.(slot) then fail "event %d enters a mailbox with no room" index
  in
  let step index (process : Value.address) (act : App_run.act) found_no_room =
    match act with
    | Sent { destination; sent = Delivered message } -> enters index (slot_of destination) message
    | Spawned { spawned = Began_with { process; bytes }; _ } -> enters index process.slot bytes
    | Sent { destination; sent = Refused Full } ->
        let slot = slot_of destination in
        let bytes = record_bytes (Option.value found_no_room ~default:0) in
        if used slot + bytes <= rings.(slot) then
          fail "event %d is refused a mailbox with room" index
    | Received _ -> ignore (Queue.pop queues.(process.slot))
    | Returned | Faulted _ -> Queue.clear queues.(process.slot)
    | Sent { sent = Refused (Closed | Too_large); _ } | Looked_up _ | Gave_up | Slept | Called _
    | Opened _ | Closed _ | Made_instant _
    | Received_from_timer _ | Received_answer _ | Received_signal _ | Watched _ | Expected _ | Replied _ | Removed_marker
    | Took_slot _ | Spawned { spawned = Began_none _; _ } | Monitored _ | Received_end _
    | Registered _ | Canceled _ | Said _ ->
        ()
  in
  let started_slots =
    List.fold_left (fun sum (stated : Manifest.process_class) -> sum + stated.start) 0 classes
  in
  List.iteri
    (fun index { event; found_no_room } ->
      match event with
      | Acted { process; act } -> step index process act found_no_room
      | Halted process -> Queue.clear queues.(process.slot)
      (* A spawned process takes its argument, the first record of its ring. *)
      | Started { slot; _ } when slot >= started_slots -> ignore (Queue.pop queues.(slot))
      | Observed _ | Fired _ | Signaled _ | Told _ | Started _ | Cleaned _ | Began _ | Restarted _
      | Stopped_by_host ->
          ())
    lines

(* What the process of a slot does and is told, without the moments of what follows
   its end, which a schedule moves. *)
let acts_of slot (events : App_run.event list) =
  List.filter
    (function
      | App_run.Acted { process; _ } | Fired { process; _ } | Signaled { process; _ }
      | Told { process; _ } ->
          process.slot = slot
      | Observed _ | Started _ | Cleaned _ | Began _ | Halted _ | Restarted _ | Stopped_by_host ->
          false)
    events

(* What became of each answer that the process of slot 0 waited for with a
   deadline, in a program where other processes send it one answer at a time, to
   its address, and that makes the instant of each wait before it asks: the
   orders of the answer's arrival, the deadline and the turn that looks. *)
let orders (events : App_run.event list) =
  let acted (clock, limit, arrived, said) slot (act : App_run.act) =
    match act with
    | Made_instant limit when slot = 0 -> (clock, limit, arrived, said)
    | Sent { destination = To_process { slot = 0; _ }; sent = Delivered _ } ->
        (clock, limit, Some clock, said)
    | Gave_up when slot = 0 -> (clock, limit, arrived, "no answer by the deadline" :: said)
    | Received _ when slot = 0 ->
        let order arrived =
          if arrived >= limit then "an answer after the deadline, before the turn"
          else if clock >= limit then "an answer in time, taken after the deadline"
          else "an answer in time"
        in
        (clock, limit, None, Option.to_list (Option.map order arrived) @ said)
    | Called _ | Opened _ | Closed _ | Made_instant _ | Slept | Gave_up | Received _
    | Sent { destination = To_process _ | To_service _; sent = Delivered _ | Refused _ }
    | Received_from_timer _ | Received_answer _ | Received_signal _ | Watched _ | Expected _ | Replied _ | Removed_marker
    | Took_slot _ | Spawned _ | Monitored _ | Received_end _
    | Registered _ | Canceled _ | Said _ | Looked_up _ | Returned | Faulted _ ->
        (clock, limit, arrived, said)
  in
  let step ((_, limit, arrived, said) as state) (event : App_run.event) =
    match event with
    | Observed clock -> (clock, limit, arrived, said)
    | Acted { process; act } -> acted state process.slot act
    | Fired _ | Signaled _ | Told _ | Started _ | Cleaned _ | Began _ | Halted _ | Restarted _
    | Stopped_by_host ->
        state
  in
  let _, _, _, said = List.fold_left step (0L, 0L, None, []) events in
  said

(* Said of a run in which the host stops the app while nothing but its wait before it
   starts again is left: the last halt had ended every process, and time alone
   goes on. *)
let stopped_in_the_wait = "the host stops an app that waits to start again"

let at_the_stop app (events : App_run.event list) =
  let is_stop event = event = App_run.Stopped_by_host in
  let rec before = function
    | event :: rest when not (is_stop event) -> event :: before rest
    | _ :: _ | [] -> []
  in
  let has_halted halted : App_run.event -> bool = function
    | Halted _ -> true
    | Restarted _ -> false
    | Acted _ | Observed _ | Fired _ | Signaled _ | Told _ | Started _ | Cleaned _ | Began _
    | Stopped_by_host ->
        halted
  in
  let events_before = before events in
  let halted = List.fold_left has_halted false events_before in
  if not (halted && List.exists is_stop events) then []
  else
    match App_run.compare app { events = events_before; whole = true } with
    | Differs { evaluated = Wakes_at _; _ } -> [ stopped_in_the_wait ]
    | Differs { evaluated = Has _ | Cannot_act _ | Stops _ | Timer_due _ | Owes _; _ }
    | Agrees | Agrees_as_prefix | Undecided _ ->
        []

(* ---- One program ---- *)

(* The compiler's choice, and two builds without what moves or removes calls
   and closures around the messages. *)
let builds =
  [
    ("chosen", Driver.chosen);
    ("kept", { Driver.chosen with closures = Keep_closures; calls = Keep_calls; first_tests = Test_in_callee });
    ( "moves",
      { Driver.chosen with coalescing = Keep_moves; branches = Compare_then_branch;
        constructions = Build_each;
        sinking = Keep_places;
        loop_constants = Load_at_uses } );
  ]

(* For a program that reads the clock: the two other orders of a function's
   blocks, one of which has the arm of a message elsewhere. *)
let orders_of_blocks =
  [
    ("chained", { Driver.chosen with order = Chained });
    ("in SSA order", { Driver.chosen with order = Ssa_order; branches = Compare_then_branch });
  ]

type built = Image of string | Not_built of string

(* The compiled app and its image, or why the build refuses it.  What it is built with
   beside the project file is [project], the release's libraries where none is given. *)
let compiled ?project options (manifest : Manifest.t) text =
  let answer = function
    | Ok _ as made -> made
    | Error (Driver.Refused refused) -> Error (String.concat "; " (Driver.texts refused))
    | Error (Internal text) -> fail "internal error: %s" text
  in
  Result.bind
    (Result.bind
       (match project with
       | Some project -> Ok project
       | None -> Result.map (fun libraries -> (libraries, [])) (App_fixture.libraries_of manifest))
       (fun (libraries, sounds) ->
         answer
           (Driver.app ~sounds options ~kinds:App_fixture.kinds ~libraries ~manifest ~path:"p.sml" text)))
    (fun built -> Result.map (fun image -> (built, image)) (answer (Driver.image built)))

let build options (program : App_programs.t) =
  match compiled options program.manifest program.text with
  | Ok (_, image) -> Image image
  | Error text -> Not_built text

(* [program]'s manifest with, for each class, the figures of its mailbox: those
   that it states, and where it states none, those that the build derives from what
   the program does with the mailbox, which its image states. *)
let as_built (program : App_programs.t) : Manifest.t =
  match compiled Driver.chosen program.manifest program.text with
  | Error text -> fail "not built: %s" text
  | Ok (built, _) ->
      let with_mailbox (stated : Manifest.process_class) (made : Container.process_class) =
        let registrations =
          match made.mailbox with Some { registrations; _ } -> registrations | None -> 0
        in
        {
          stated with
          registrations = Some (Option.value stated.registrations ~default:registrations);
          mailbox_bytes = Some (Option.value stated.mailbox_bytes ~default:made.mailbox_bytes);
        }
      in
      { program.manifest with
        classes = List.map2 with_mailbox program.manifest.classes (Driver.process_classes built) }

(* What a run is judged by: the manifest as it was built, and the evaluator's app
   of it. *)
let evaluated program =
  let manifest = as_built program in
  (manifest, App_fixture.app ~step_bound:Eval.step_bound manifest program.App_programs.text)

(* Fails unless the evaluator agrees with the whole record and the mailboxes
   had room as it says. *)
(* [faults] says that a process may run out of its memory, which the evaluator does not see:
   it then agrees as far as the record goes. *)
let judged ?(faults = false) (manifest, app) record =
  (match App_run.compare app (recording record) with
  | Agrees -> ()
  | Agrees_as_prefix when faults && record.whole -> ()
  | (Agrees_as_prefix | Differs _ | Undecided _) as verdict ->
      fail "%s" (App_run.describe_verdict verdict));
  mailboxes_hold manifest record.lines

let contains ~part text =
  let length = String.length part in
  let rec from at =
    at + length <= String.length text && (String.sub text at length = part || from (at + 1))
  in
  from 0

(* What a program did over all its runs. *)
type tally = { mutable runs : int; mutable events : int; mutable said : string list }

let reads_the_clock (program : App_programs.t) = contains ~part:"Time." program.text

let run_program ?runs:stated ~runners ~work_dir ~builds tally (program : App_programs.t) =
  let runs =
    match stated with
    | Some runs -> runs
    | None -> if reads_the_clock program then runs @ paced_runs else runs
  in
  let evaluation = lazy (evaluated program) in
  let first = ref None in
  let check image run =
    let record = recorded ~runners ~image program.manifest.classes run in
    let events = (recording record).events in
    judged (Lazy.force evaluation) record;
    let settled = List.map (fun slot -> acts_of slot events) program.settled in
    (match !first with
    | None -> first := Some settled
    | Some others -> if others <> settled then fail "a settled process acts otherwise");
    tally.runs <- tally.runs + 1;
    tally.events <- tally.events + List.length events;
    tally.said <-
      List.map App_run.describe_event events
      @ (if reads_the_clock program then orders events else [])
      @ at_the_stop (snd (Lazy.force evaluation)) events
      @ tally.said
  in
  List.iter
    (fun (name, options) ->
      match build options program with
      | Not_built text -> fail "%s: not built: %s" name text
      | Image bytes ->
          let image = image_file work_dir bytes in
          List.iter
            (fun run ->
              try check image run
              with Failed text -> fail "%s, %s: %s" name (run_text run) text)
            runs)
    builds

let says tally part = List.exists (contains ~part) tally.said

(* ---- What calls cost ---- *)

(* What a program starts at each call: allocations in the heap, those in a region,
   copies of a value of bytes, and what reaches another process or a mailbox. *)
type cost = { heap : int; region : int; copies : int; messages : int }

let nothing = { heap = 0; region = 0; copies = 0; messages = 0 }

let in_the_heap : Isa.opcode list = [ Opcode_build; Opcode_reserve; Opcode_alloc; Opcode_allocn ]
let in_a_region : Isa.opcode list = [ Opcode_buildr; Opcode_allocr; Opcode_allocrn; Opcode_tryallocrn ]

let as_messages : Isa.opcode list =
  [ Opcode_send; Opcode_sends; Opcode_reply; Opcode_spawn; Opcode_timer; Opcode_watch ]

(* The project file of the programs that call Bluetooth, and that of those that call
   a library. *)
let peer =
  "[bluetooth.advertisement]\ndata = { bytes = 3 }\n\
   [bluetooth.service.peer]\nvalue = { bytes = 3, phone = [\"read\"], first = [7, 8] }\n\
   [app]\nmax_message_bytes = 48\n\
   [[process]]\nname = \"main\"\nentry = \"main\"\nstart = 1\nstack_bytes = 2048\n\
   heap_space_bytes = 4096\nscratch_bytes = 1024\nmailbox_bytes = 64\n"

let outputs =
  "libraries = [\"servo\", \"motor\", \"robot\"]\n\
   [devices]\nd2 = \"D2\"\nd4 = \"D4\"\nd6 = \"D6\"\nd8 = \"D8\"\n\
   [[process]]\nentry = \"main\"\nheap_space_bytes = 4096\nregistrations = 32\n"

let a_stepper =
  "libraries = [\"stepper\"]\n\
   [devices]\nin1 = \"D2\"\nin2 = \"D4\"\nin3 = \"D6\"\nin4 = \"D8\"\n\
   [[process]]\nentry = \"main\"\nheap_space_bytes = 1024\n"

(* The process that the pictures go to here sleeps until all are sent and ends at the
   first: what Grid.scan does would be counted with the calls. *)
let screen =
  "libraries = [\"grid\"]\n\
   [[process]]\nentry = \"main\"\nheap_space_bytes = 4096\n\
   [[process]]\nname = \"screen\"\nentry = \"takes\"\nheap_space_bytes = 1024\nmailbox_bytes = 4096\n"

(* The part with registers of the runners, which plays a motion sensor. *)
let a_part =
  "libraries = [\"mpu6050\", \"registers\"]\n\
   [devices]\npart = { at = \"I2C\", address = 0x68 }\n\
   [[process]]\nentry = \"main\"\nheap_space_bytes = 4096\n"

(* The part of the runners that plays the motion sensor of a micro:bit. *)
let a_microbit_part =
  "libraries = [\"lsm303agr\", \"registers\"]\n\
   [devices]\npart = { at = \"I2C\", address = 0x19 }\n\
   [[process]]\nentry = \"main\"\nheap_space_bytes = 4096\n"

(* Both sensors of its compass, which lies still. *)
let a_compass =
  "libraries = [\"compass\"]\n\
   [devices]\nmagnet = { at = \"I2C\", address = 0x1E }\nmotion = { at = \"I2C\", address = 0x19 }\n\
   [[process]]\nentry = \"main\"\nheap_space_bytes = 4096\n"

(* The same part as a keyboard, which answers what its register 0 holds. *)
let a_keyboard =
  "libraries = [\"keyboard\", \"registers\"]\n\
   [devices]\npart = { at = \"I2C\", address = 0x68 }\n\
   [[process]]\nentry = \"main\"\nheap_space_bytes = 4096\n"

let a_loudspeaker =
  "libraries = [\"sound\"]\n\
   [devices]\nspeaker = \"SPEAKER\"\n\
   [[process]]\nentry = \"main\"\nheap_space_bytes = 4096\n"

let a_recorder =
  "libraries = [\"microphone\", \"sound\"]\n\
   [devices]\nmicrophone = \"MICROPHONE\"\nspeaker = \"SPEAKER\"\n\
   [[process]]\nentry = \"main\"\nheap_space_bytes = 65536\n"

(* What the compiler built of [text] with the project file [project], and the lines
   that the counting runner prints of its image. *)
let counted_run ~runners ~work_dir ~project options text =
  let manifest =
    match Manifest.read ~path:"p.toml" project with Ok manifest -> manifest | Error { Toml_table.text = text; _ } -> fail "%s" text
  in
  match compiled options manifest text with
  | Error text -> fail "not built: %s" text
  | Ok (built, image) ->
      let image = image_file work_dir image in
      let output = output_of ~runners ~image (a_run "app_runner_counts" ~fuel:whole_grant) in
      (built, String.split_on_char '\n' output)

(* What the instructions of the image do that a process started, in a run of
   [text] with the project file [project]. *)
let started ~runners ~work_dir ~project options text =
  let built, lines = counted_run ~runners ~work_dir ~project options text in
  let code = (Driver.sections built).code_section in
  let count cost line =
    match String.split_on_char ' ' line with
    | [ "started"; pc; times ] -> (
        let times = int_of_string times in
        match Instruction.decode code ~pc:(int_of_string pc) with
        | Error _ -> fail "an instruction that was started does not decode, at %s" pc
        | Ok { opcode; _ } ->
            let of_these opcodes = if List.mem opcode opcodes then times else 0 in
            { heap = cost.heap + of_these in_the_heap;
              region = cost.region + of_these in_a_region;
              copies = cost.copies + of_these [ Opcode_putv ];
              messages = cost.messages + of_these as_messages })
    | [ "0"; "0"; "faulted"; fault ] -> fail "it faulted: %s" fault
    | _ -> cost
  in
  List.fold_left count nothing lines

(* The cost of one call, from the difference between more and fewer in a run of
   [program], which makes as many as it is told. *)
let cost_of ~runners ~work_dir ~project ~program options call =
  let calls times = started ~runners ~work_dir ~project options (program call times) in
  let fewer = calls 10 and more = calls 20 in
  let each more fewer =
    if (more - fewer) mod 10 <> 0 then fail "calls of %s cost different amounts" call;
    (more - fewer) / 10
  in
  { heap = each more.heap fewer.heap;
    region = each more.region fewer.region;
    copies = each more.copies fewer.copies;
    messages = each more.messages fewer.messages }

let calling_bluetooth call times =
  Printf.sprintf
    "fun go (_, _, _, 0) = ()\n\
    \  | go (value, data, bytes, left) = (ignore (%s); go (value, data, bytes, left - 1))\n\
     fun main ({value, data} : {value : Bluetooth.characteristic, data : Bluetooth.advertisement},\n\
    \  _ : unit Process.mailbox) =\n\
    \  go (value, data, Bytes.buildHeap <<1:u8, 2:u8, 3:u8>>, %d)\n"
    call times

(* The numbers of a call follow from what is left, so that no build computes them. *)
let calling_a_library call times =
  Printf.sprintf
    "fun go (_, _, _, _, 0) = ()\n\
    \  | go (servo, motor, robot, inbox, left) = (%s; go (servo, motor, robot, inbox, left - 1))\n\
     fun main ({d2 : Pwm.output, d4 : Pwm.output, d6 : Pwm.output, d8 : Pwm.output}, inbox : unit Process.mailbox) =\n\
    \  let val motor = {forward = d2, back = d4} in\n\
    \    go (d2, motor, {left = motor, right = {forward = d6, back = d8}}, inbox, %d)\n\
    \  end\n"
    call times

let calling_a_stepper call times =
  Printf.sprintf
    "fun go (_, 0) = ()\n\
    \  | go (motor, left) = (%s; go (motor, left - 1))\n\
     fun main (wires : Stepper.wires, _ : unit Process.mailbox) = go (Stepper.create wires, %d)\n"
    call times

let calling_the_grid call times =
  Printf.sprintf
    "val picture = Grid.picture [\"01010\", \"11111\", \"11111\", \"01110\", \"00100\"]\n\
     fun takes ((), inbox : Grid.picture Process.mailbox) =\n\
    \  (Process.sleep (Time.fromSeconds 60); ignore (Process.receive inbox))\n\
     fun go 0 = ()\n\
    \  | go left = (%s; go (left - 1))\n\
     fun main ((), _) = go %d\n"
    call times

(* [fate] is what becomes of every exchange of the calls (runtime/test/runner_sensor.h).
   A call gives the list of what is kept. *)
let calling_a_part fate call times =
  Printf.sprintf
    "fun pair (reply : bytes) =\n\
    \  case reply of <<high:u8, low:u8>> => SOME {high = high, low = low} | _ => NONE\n\
     fun highs [] = 0\n\
    \  | highs (Ok {high, low = _} :: rest) = U8.toInt high + highs rest\n\
    \  | highs (Err _ :: rest) = 1 + highs rest\n\
     fun go (_, kept, 0) = Process.sleep (Time.fromMilliseconds (highs kept))\n\
    \  | go (part, kept, left) = go (part, %s, left - 1)\n\
     fun main ({part : I2c.device}, _) =\n\
    \  (ignore (Registers.write (part, 0wxF0, %d)); go (part, [], %d))\n"
    call fate times

(* The same of a sensor that the library [of_it] started, behind the write of a value into a
   register. *)
let calling_a_sensor of_it (register, value) call times =
  Printf.sprintf
    "fun pulls [] = 0\n\
    \  | pulls (Ok {x, y, z} :: rest) = Int.abs (x + y + z) + pulls rest\n\
    \  | pulls (Err _ :: rest) = 1 + pulls rest\n\
     fun go (_, kept, 0) = Process.sleep (Time.fromMilliseconds (pulls kept))\n\
    \  | go (sensor, kept, left) = go (sensor, %s, left - 1)\n\
     fun main ({part : I2c.device}, _) =\n\
    \  case %s.start part of\n\
    \    Ok sensor => (ignore (Registers.write (part, 0wx%X, 0wx%X)); go (sensor, [], %d))\n\
    \  | Err _ => General.unreachable ()\n"
    call of_it register value times

(* The same of a compass whose sensors were started. *)
let calling_a_compass call times =
  Printf.sprintf
    "fun go (_, 0) = ()\n\
    \  | go (compass, left) = (ignore (%s); go (compass, left - 1))\n\
     fun main ({magnet : I2c.device, motion : I2c.device}, _) =\n\
    \  let val compass = Compass.start (motion, magnet)\n\
    \  in ignore (Compass.heading compass); go (compass, %d) end\n"
    call times

(* The same of a keyboard that was started, which then answers [key] each time. *)
let calling_a_keyboard key call times =
  Printf.sprintf
    "fun go (_, _, 0) = ()\n\
    \  | go (part, keyboard, left) = (ignore (%s); go (part, keyboard, left - 1))\n\
     fun main ({part : I2c.device}, _) =\n\
    \  case Keyboard.start part of\n\
    \    Ok keyboard => (ignore (Registers.write (part, 0w0, 0wx%X)); go (part, keyboard, %d))\n\
    \  | Err _ => General.unreachable ()\n"
    call key times

(* A read is one allocation and one copy into it; a write and an advertise copy the
   caller's bytes once into the driver's room and allocate their closure in a
   region; a count does neither.  The compiler's choices change nothing of it. *)
let bluetooth_costs =
  let filled = { nothing with region = 1; copies = 1 } in
  [ ("Bluetooth.read value", { nothing with heap = 1; copies = 1 });
    ("Bluetooth.write (value, bytes)", filled);
    ("Bluetooth.advertise (data, bytes)", filled);
    ("Bluetooth.count value", nothing) ]

(* A library's call that sets outputs is the calls of the outputs and arithmetic. *)
let library_costs =
  [ ("Servo.set (servo, left * 9)", nothing); ("Motor.set (motor, left * 11 - 110)", nothing);
    ("Robot.drive (robot, left * 11 - 110, 100 - left)", nothing); ("Robot.stop robot", nothing) ]

(* Nor does a move allocate, however many steps it has. *)
let stepper_costs =
  [ ("Stepper.turn (motor, 3 - left)", nothing) ]

(* A picture shown is one message; an I that moves through is one for each of its three
   columns and of the five that make the screen dark again. *)
let grid_costs =
  [ ("ignore (Grid.show (Services.screen, picture))", { nothing with messages = 1 });
    ("ignore (Grid.scroll (Services.screen, \"I\"))", { nothing with messages = 8 }) ]

(* The bytes to send are a closure in a region.  The heap has what the program keeps
   and no more: here a reserve and an alloc for the cell of its list, with the result
   and what was made of the reply inside. *)
let register_costs =
  [ ("Registers.read (part, 0wx20, 2, pair) :: kept", { nothing with heap = 2; region = 1 });
    ("(ignore (Registers.read (part, 0wx20, 2, pair)); kept)", { nothing with region = 1 });
    ("(ignore (Registers.write (part, 0wx20, 0w5)); kept)", { nothing with region = 1 }) ]

(* The three numbers of an acceleration are one object of the heap, a reserve and an
   alloc more, and where nothing answers it is not built.  A reply that is Unexpected costs
   the same, for the result that the reply is handed on in. *)
let acceleration_costs ?(exchanges = 1) ~heap_of_the_axes of_it =
  [ (of_it ^ ".read sensor :: kept",
      { nothing with heap = heap_of_the_axes + 2; region = exchanges });
    ("(ignore (" ^ of_it ^ ".read sensor); kept)",
      { nothing with heap = heap_of_the_axes; region = exchanges }) ]

(* Of a heading the heap has four objects, a reserve and an alloc each, for what was learned
   and what was read, and the region the bytes of two exchanges. *)
let compass_costs =
  [ ("Compass.heading compass", { nothing with heap = 8; region = 2 }) ]

let kept_values =
  "[store]\nbest = 0\nsaved = { bytes = 3 }\n[[process]]\nentry = \"main\"\nheap_space_bytes = 1024\n"

let calling_the_store call times =
  Printf.sprintf
    "fun go (_, sum, 0) = Process.sleep (Time.fromMilliseconds sum)\n\
    \  | go (best, sum, left) = go (best, %s, left - 1)\n\
     fun main ({best : Store.number, saved = _ : Store.bytes}, _) = go (best, 0, %d)\n"
    call times

(* A get and a set of a kept number are a call of the board's each. *)
let number_costs =
  [ ("sum + Store.get best", nothing); ("(Store.set (best, left); sum)", nothing) ]

let calling_kept_bytes call times =
  Printf.sprintf
    "fun go (_, _, 0) = ()\n\
    \  | go (saved, bytes, left) = (ignore (%s); go (saved, bytes, left - 1))\n\
     fun main ({best = _ : Store.number, saved : Store.bytes}, _) =\n\
    \  go (saved, Bytes.buildHeap <<1:u8, 2:u8, 3:u8>>, %d)\n"
    call times

(* Kept bytes cost what a characteristic's do; the driver copies what is written once more. *)
let kept_bytes_costs =
  [ ("Store.read saved", { nothing with heap = 1; copies = 1 });
    ("Store.write (saved, bytes)", { nothing with region = 1; copies = 1 }) ]

let calling_a_loudspeaker call times =
  Printf.sprintf
    "val hit = Sound.tone (880, 40)\n\
     val longer = Sound.tone (4000, 40)\n\
     fun go (_, 0) = ()\n\
    \  | go (speaker, left) = (%s; go (speaker, left - 1))\n\
     fun main ({speaker : Sound.speaker}, _) = go (speaker, %d)\n"
    call times

(* A sound is a reserve and two allocs for each of its two blocks, whatever its pitch, and a copy for
   each half wave and one more where a block ends in one. *)
let sound_costs =
  [ ("Sound.start (speaker, hit)", { nothing with heap = 6; copies = 72 });
    ("Sound.start (speaker, longer)", { nothing with heap = 6; copies = 320 }) ]

let calling_a_recorder call times =
  Printf.sprintf
    "fun go (_, _, _, 0) = ()\n\
    \  | go (microphone, speaker, said, left) = (%s; go (microphone, speaker, said, left - 1))\n\
     fun main ({microphone : Microphone.microphone, speaker : Sound.speaker}, _) =\n\
    \  go (microphone, speaker, Microphone.record (microphone, 1000), %d)\n"
    call times

(* A second of speech is 34 blocks, each copied once on its way to the heap and once out of it.
   What is allocated beside the copies is the list, and the answers and functions of each look. *)
let recording_costs =
  [ ("ignore (Microphone.record (microphone, 1000))", { nothing with heap = 241; copies = 34 });
    ("Sound.play (speaker, said)", { nothing with heap = 80; copies = 34 }) ]

(* A look at a keyboard allocates nothing, whether it finds a key or none. *)
let keyboard_costs =
  [ ("Keyboard.read keyboard", nothing) ]

(* Nor does the wait for the next key: what it sends to start the keyboard is a constant. *)
let next_key_costs =
  [ ("Keyboard.key part", nothing) ]

let builds_that_cost =
  (("as chosen", Driver.chosen) :: Off_switches.alone) @ Off_switches.also_alone @ [ Off_switches.together ]

(* Without those that build each [Err] of a constant in the heap where it is used: a reading
   has some of them. *)
let builds_with_constants =
  List.filter (fun (_, options) -> options.Driver.constructions <> Build_each) builds_that_cost

let costs_hold ?(builds = builds_that_cost) ~runners ~work_dir ~project ~program costs =
  let held (name, options) (call, stated) =
    let found = cost_of ~runners ~work_dir ~project ~program options call in
    if found <> stated then
      fail
        "%s, %s: %d allocations in the heap, %d in a region, %d copies, %d messages; stated are %d, %d, \
         %d and %d"
        call name found.heap found.region found.copies found.messages stated.heap stated.region stated.copies
        stated.messages
  in
  List.iter (fun build -> List.iter (held build) costs) builds;
  Printf.printf "app_differential: the costs of %d calls, %s among them, hold in %d builds\n" (List.length costs)
    (fst (List.hd costs)) (List.length builds)

(* ---- What a picture costs ---- *)

let a_glass ?(sizes = "heap_space_bytes = 65536\n") () =
  "libraries = [\"screen\"]\n\
   [devices]\npart = { at = \"I2C\", address = 0x3C }\n\
   [[process]]\nentry = \"main\"\n" ^ sizes

(* The words, the numbers and the picture are the program's to find out when it runs. *)
let on_a_glass call times =
  Printf.sprintf
    "val white = Color.rgb (255, 255, 255)\n\
     val black = Color.rgb (0, 0, 0)\n\
     val eight = [\"12345678\", \"22.6 \\u00B0C\"]\n\
     val greatest = 2147483647\n\
     fun line (font, words) = Screen.left (128, Screen.text (font, words))\n\
     fun column level = Screen.above [Screen.box (2, 40 - level, black), Screen.box (2, level, white)]\n\
     fun bar level = Screen.beside [Screen.box (level, 8, white), Screen.box (128 - level, 8, black)]\n\
     fun graph levels = Screen.above [Screen.right (128, Screen.beside (List.map column levels)), bar 77]\n\
     fun go (_, _, _, _, 0) = ()\n\
    \  | go (screen, words, picture, long, left) =\n\
    \      ( case %s of Ok () => () | Err _ => General.unreachable ()\n\
    \      ; go (screen, words, picture, long, left - 1) )\n\
     fun main {part : I2c.device} =\n\
    \  case Screen.start (Screen.create part) of\n\
    \    Err _ => General.unreachable ()\n\
    \  | Ok screen =>\n\
    \      let\n\
    \        val words = List.nth (eight, Screen.width screen - 128)\n\
    \        val long = Screen.text (Screen.small, String.concat (List.tabulate (1000, fn _ => \"ten of it.\")))\n\
    \      in\n\
    \        go (screen, words, Screen.right (64, Screen.text (Screen.medium, words)), long, %d)\n\
    \      end\n"
    call times

(* A show allocates in regions alone: what an exchange sends is a closure, here five of
   the dots and one of the window, whose bytes are the other object.  A piece of a picture
   is copied once, from the image into the driver's room. *)
let glass_costs =
  [ ("Screen.show (screen, 32, 40, picture)", { nothing with region = 7; copies = 21 }) ]

(* About how many steps a call is, with the picture that it makes, in the build as chosen:
   it takes no more, and at the least nine tenths of them, or the figure is out of date.
   Of the long text, 10,000 characters that begin far left of the glass, the show passes
   those before it at once. *)
let steps_of_pictures =
  let lines font count words =
    String.concat ", " (List.init count (fun _ -> Printf.sprintf "line (Screen.%s, %s)" font words))
  in
  let show x y picture = Printf.sprintf "Screen.show (screen, %s, %s, %s)" x y picture in
  [ ("Screen.clear screen", 4_400);
    (show "32" "40" "picture", 1_700);
    (show "32" "40" "Screen.right (64, Screen.text (Screen.medium, words))", 1_800);
    (show "0" "0" "line (Screen.large, words)", 4_400);
    (show "0" "0" ("Screen.above [" ^ lines "medium" 4 "words" ^ "]"), 10_200);
    (show "0" "0" ("Screen.above [" ^ lines "small" 8 "words ^ words ^ words" ^ "]"), 19_200);
    (show "0" "0" "graph (List.tabulate (64, fn i => i mod 41))", 41_000);
    (show "0" "0"
       ("Screen.above [Screen.box (128, 5, white), " ^ lines "medium" 3 "words" ^ ", Screen.box (128, 11, white)]"),
      81_500);
    (show "~49872" "0" "long", 2_100);
    (show "greatest" "0" "picture", 54);
    (show "~greatest - 1" "0" "picture", 58);
    ("(case Screen.show (screen, 0, 1, picture) of Err Screen.RowsOfEight => Ok () | _ => Err Screen.Bus)", 23) ]

(* Pictures of lines, each made while the last one is kept: a road that bends to the
   horizon, a line for each of its 32 rows at each side. *)
let making_lines call times =
  Printf.sprintf
    "fun middle (bend, row) = 64 + bend * (31 - row) * (31 - row) div 80\n\
     fun half row = 3 + 2 * row\n\
     fun road bend =\n\
    \  let fun edge side = List.tabulate (32, fn row => (middle (bend, row) + side * half row, row))\n\
    \  in Screen.lines (128, 32, [edge ~1, edge 1]) end\n\
     fun go (kept, 0) = Process.sleep (Time.fromMilliseconds (#1 (Screen.size kept)))\n\
    \  | go (_, left) = go (%s, left - 1)\n\
     fun main (_ : {part : I2c.device}) = go (Screen.box (0, 0, 0w0), %d)\n"
    call times

let sizes_of_lines = "heap_space_bytes = 4096\nstack_bytes = 512\n"

(* The road, the ship and the rock of games, a line that is mostly outside its picture, and
   the dearest kind: each upright line of the grid passes the level ones at every row. *)
let steps_of_lines =
  [ ("road 2", 15_900);
    ("Screen.lines (9, 9, [[(4, 0), (7, 8), (4, 6), (1, 8), (4, 0)]])", 1_950);
    ("Screen.lines (17, 17, [[(5, 0), (12, 1), (16, 6), (15, 12), (10, 16), (4, 15), (0, 10), (1, 4), (5, 0)]])", 3_900);
    ("Screen.lines (8, 8, [[(~20000, ~20000), (20000, 20000)]])", 650) ]

let steps_of_a_grid =
  [ ("Screen.lines (128, 64, List.tabulate (8, fn i => [(0, 8 * i), (127, 8 * i)])\n\
      @ List.tabulate (10, fn i => [(14 * i, 0), (14 * i, 63)]))", 325_000) ]

(* A thousand pictures of a graph of the last readings, each made and shown, in a process
   that has room for little more than one: its sizes bound the most that is live, the
   stack and the region. *)
let a_thousand_graphs ~kept =
  Printf.sprintf
    "val white = Color.rgb (255, 255, 255)\n\
     val black = Color.rgb (0, 0, 0)\n\
     fun column level = Screen.above [Screen.box (2, 40 - level, black), Screen.box (2, level, white)]\n\
     fun bar level = Screen.beside [Screen.box (level, 8, white), Screen.box (128 - level, 8, black)]\n\
     fun follow (_, _, _, 0) = ()\n\
    \  | follow (screen, levels, kept, left) =\n\
    \      let\n\
    \        val newest = left * 7919 mod 65536\n\
    \        val levels = newest * 40 div 65535 :: (if List.length levels < 64 then levels else List.take (levels, 63))\n\
    \        val graph = Screen.right (128, Screen.beside (List.map column (List.rev levels)))\n\
    \        val picture = Screen.above [graph, bar (newest * 128 div 65535)]\n\
    \      in\n\
    \        case Screen.show (screen, 0, 0, picture) of\n\
    \          Ok () => follow (screen, levels, %s, left - 1)\n\
    \        | Err _ => General.unreachable ()\n\
    \      end\n\
     fun main {part : I2c.device} =\n\
    \  case Screen.start (Screen.create part) of\n\
    \    Ok screen => follow (screen, [], [], 1000)\n\
    \  | Err _ => General.unreachable ()\n"
    (if kept then "picture :: List.take (kept, Int.min (2, List.length kept))" else "kept")

let sizes_of_a_graph = "heap_space_bytes = 6144\nstack_bytes = 512\nscratch_bytes = 128\n"

(* What those thousand allocate, and the most that they may. *)
let bytes_of_a_thousand = 12_000_000

(* Prints on a glass that the first of them starts. *)
let printing ?(long = "\"\"") call times =
  Printf.sprintf
    "fun go (_, _, 0) = ()\n\
    \  | go (screen, long, left) = (%s; go (screen, long, left - 1))\n\
     fun main {part : I2c.device} =\n\
    \  go (Screen.create part, %s, %d)\n"
    call long times

(* A count, and a text of 10,000 characters, of which a glass has room for 64. *)
let ten_thousand = "String.concat (List.tabulate (1000, fn _ => \"ten of it.\"))"
let steps_of_prints =
  [ ("Screen.print (screen, Int.toString left)", 6_300); ("Screen.print (screen, long)", 15_200) ]

(* A glass full of the sign that takes the longest to find behind the font's ASCII. *)
let degrees = "String.concat (List.tabulate (64, fn _ => \"\\u00B0\"))"
let steps_of_signs = [ ("Screen.print (screen, long)", 46_500) ]

(* A thousand prints of a count, in a process that has room for one: nothing of a print
   stays. *)
let sizes_of_a_print = "heap_space_bytes = 640\nstack_bytes = 640\nscratch_bytes = 64\n"
let bytes_of_a_thousand_prints = 540_000

let steps_in lines =
  List.fold_left
    (fun sum line ->
      match String.split_on_char ' ' line with
      | [ "started"; _; times ] -> sum + int_of_string times
      | [ "0"; "0"; "faulted"; fault ] -> fail "it faulted: %s" fault
      | _ -> sum)
    0 lines

(* The bytes that a run allocated in the heap by objects of static sizes: each reserve says
   its words. *)
let bytes_reserved (built, lines) =
  let code = (Driver.sections built).code_section in
  List.fold_left
    (fun sum line ->
      match String.split_on_char ' ' line with
      | [ "started"; pc; times ] -> (
          match Instruction.decode code ~pc:(int_of_string pc) with
          | Ok { opcode; values } when opcode = Opcode_reserve -> sum + (int_of_string times * 4 * List.hd values)
          | Ok _ | Error _ -> sum)
      | _ -> sum)
    0 lines

(* ---- The same in color ---- *)

let a_color_glass ?(sizes = "") () =
  "libraries = [\"screen\"]\n\
   [devices]\nlcd = { at = \"SPI\", select = \"SCREEN_CS\" }\ncommand = { at = \"SCREEN_DC\", end = \"hold\" }\n\
   [[process]]\nentry = \"main\"\nheap_space_bytes = 65536\n" ^ sizes

let on_a_color_glass call times =
  Printf.sprintf
    "val white = Color.rgb (255, 255, 255)\n\
     val black = Color.rgb (0, 0, 0)\n\
     val eight = [\"12345678\", \"22.6 \\u00B0C\"]\n\
     val glass = {width = 240, height = 320, left = 0, top = 0, turn = 1, inverted = true, blueFirst = false}\n\
     fun line words = Screen.left (320, Screen.text (Screen.medium, words))\n\
     fun go (_, _, _, 0) = ()\n\
    \  | go (screen, picture, long, left) =\n\
    \      ( case %s of Ok () => () | Err _ => General.unreachable ()\n\
    \      ; go (screen, picture, long, left - 1) )\n\
     fun main {lcd : Spi.device, command : Pin.output} =\n\
    \  case Screen.start (Screen.createColor (glass, {bus = lcd, command = command})) of\n\
    \    Err _ => General.unreachable ()\n\
    \  | Ok screen =>\n\
    \      let\n\
    \        val words = List.nth (eight, Screen.width screen - 320)\n\
    \        val long = Screen.text (Screen.small, String.concat (List.tabulate (1000, fn _ => \"ten of it.\")))\n\
    \      in\n\
    \        go (screen, Screen.text (Screen.medium, words), long, %d)\n\
    \      end\n"
    call times

(* What each of the 13 exchanges sends is a closure in a region, the setting of the line
   before it is another, and the bytes of the two spans of the window are two objects
   more.  A column of the text is four copies of four dots from the image into the driver's
   room, and there are 64.  Two colors for a text are its object, and the sixteen runs of
   four dots from a list of 32 pieces. *)
let color_costs =
  [ ("Screen.show (screen, 32, 40, picture)", { nothing with region = 28; copies = 258 });
    ("Ok (ignore (Screen.colors (Color.rgb (200, 30, 90), white, picture)))", { nothing with heap = 52; copies = 32 }) ]

(* A glass of black, one of a color of the program's and one of fifteen lines of text; a
   text of eight characters, and the same in two colors; what is on the glass of a text of
   10,000 characters that begins far left of it; and a text that is not on it. *)
let steps_of_colors =
  [ ("Screen.clear screen", 57_000);
    ("Screen.show (screen, 0, 0, Screen.box (320, 240, Color.rgb (200, 30, 90)))", 146_000);
    ("Screen.show (screen, 0, 0, Screen.above (List.tabulate (15, fn _ => line \"The quick brown fox jumps over the lazy\")))", 980_000);
    ("Screen.show (screen, 32, 40, picture)", 8_900);
    ("Screen.show (screen, 32, 40, Screen.colors (Color.rgb (200, 30, 90), white, picture))", 10_000);
    ("Screen.show (screen, ~49680, 0, long)", 28_600);
    ("Screen.show (screen, 320, 0, picture)", 44) ]

(* Each call takes as many steps as are stated, and no less than nine tenths of them. *)
let steps_hold ~run ~program =
  List.iter (fun (call, stated) ->
      let steps times = steps_in (snd (run (program call times))) in
      let each = (steps 6 - steps 4) / 2 in
      if each > stated || each < stated * 9 / 10 then
        fail "%s takes %d steps, where %d are stated" call each stated)

(* ---- What a screen keeps ---- *)

(* A program that makes a screen of [make] for each step of its loop and keeps them all, each
   in a cell of a list. *)
let keeping_screens (devices, make) times =
  Printf.sprintf
    "fun started screen = case Screen.start screen of Ok screen => screen | Err _ => General.unreachable ()\n\
     fun made %s = %s\n\
     fun go (_, kept, 0) = List.app (fn screen => Process.sleep (Time.fromMilliseconds (Screen.width screen))) kept\n\
    \  | go (devices, kept, left) = go (devices, made devices :: kept, left - 1)\n\
     fun main devices = go (devices, [], %d)\n"
    devices make times

let of_one_part = "{part : I2c.device}"
let of_two_lines = "{lcd : Spi.device, command : Pin.output}"

let of_a_small_glass =
  "Screen.createColor ({width = 8, height = 8, left = 0, top = 0, turn = 0, inverted = true, blueFirst = false}, \
   {bus = lcd, command = command})"

(* The objects and the bytes that one takes: the cell, the screen, and what its chip
   does to draw and to begin.  What is known of it is two words of the screen.  A start adds
   the answer that it gives and, in color, the black picture that it shows, which nothing
   keeps.  Where refs are objects of their own, that is one more, of three words, and a
   word leads to it. *)
let kept_of_a_screen =
  [ (a_glass (), (of_one_part, "Screen.create part"), (4, 72));
    (a_glass (), (of_one_part, "started (Screen.create part)"), (5, 80));
    (a_color_glass (), (of_two_lines, of_a_small_glass), (4, 108));
    (a_color_glass (), (of_two_lines, "started (" ^ of_a_small_glass ^ ")"), (6, 132)) ]

(* The builds, and what each adds. *)
let builds_of_refs =
  [ ("as chosen", Driver.chosen, (0, 0));
    ("with no flat ref", { Driver.chosen with flat_refs = Keep_objects }, (1, 8));
    ("with every ref an object", { Driver.chosen with refs = Keep_refs; flat_refs = Keep_objects }, (1, 8)) ]

let that_make_an_object : Isa.opcode list = [ Opcode_alloc; Opcode_allocn ]

(* The objects and the bytes of the heap that a run took. *)
let taken_from_the_heap (built, lines) =
  let code = (Driver.sections built).code_section in
  let objects_of line =
    match String.split_on_char ' ' line with
    | [ "started"; pc; times ] -> (
        match Instruction.decode code ~pc:(int_of_string pc) with
        | Ok { opcode; _ } when List.mem opcode that_make_an_object -> int_of_string times
        | Ok _ | Error _ -> 0)
    | _ -> 0
  in
  (List.fold_left (fun sum line -> sum + objects_of line) 0 lines, bytes_reserved (built, lines))

let screens_keep_two_words ~runners ~work_dir =
  let held (name, options, (more_objects, more_bytes)) (project, chip, (objects, bytes)) =
    let of_run times = taken_from_the_heap (counted_run ~runners ~work_dir ~project options (keeping_screens chip times)) in
    let few_objects, few_bytes = of_run 10 and all_objects, all_bytes = of_run 20 in
    let found = ((all_objects - few_objects) / 10, (all_bytes - few_bytes) / 10) in
    if found <> (objects + more_objects, bytes + more_bytes) then
      fail "%s, %s: a screen takes %d objects of %d bytes, where %d of %d are stated" (snd chip) name (fst found)
        (snd found) (objects + more_objects) (bytes + more_bytes)
  in
  List.iter (fun build -> List.iter (held build) kept_of_a_screen) builds_of_refs

(* ---- What a frame costs ---- *)

(* Games that play themselves for so many frames: each a loop over what it keeps. *)
let on_the_small_screen = ("{oled : I2c.device}", "Screen.create oled")
let on_the_t_deck =
  ( "{lcd : Spi.device, command : Pin.output}",
    "Screen.createColor (Screen.tdeck, {bus = lcd, command = command})" )

let a_game (devices, screen) (clauses, start) frames =
  Printf.sprintf
    "val white = Color.rgb (255, 255, 255)\nval red = Color.rgb (255, 0, 0)\n%sfun main %s = play (%s, %s%d)\n" clauses
    devices screen (if start = "" then "" else start ^ ", ") frames

let that_stands =
  ( "fun play (_, 0) = ()\n\
    \  | play (screen, left) =\n\
    \      ( Screen.frame (screen, [(0, 0, Screen.box (8, 8, white)), (9, 60, Screen.box (24, 3, white)), \
     (50, 30, Screen.box (4, 4, white))])\n\
    \      ; play (screen, left - 1) )\n",
    "" )

let with_a_ball =
  ( "val round = Screen.picture [\"0110\", \"1111\", \"1111\", \"0110\"]\n\
     val flat = Screen.box (24, 3, white)\n\
     fun play (_, _, _, _, 0) = ()\n\
    \  | play (screen, (place, score), (x, y), (dx, dy), left) =\n\
    \      let\n\
    \        val place = if x > place + 12 then Int.min (place + 3, 104) else Int.max (place - 3, 0)\n\
    \        val ball = (x, y, round)\n\
    \        val bat = (place, 60, flat)\n\
    \        val hit = dy > 0 andalso Screen.overlap (ball, bat)\n\
    \        val dx = if x <= 0 then 2 else if x >= 124 then ~2 else dx\n\
    \        val dy = if y <= 0 then 1 else if hit then ~1 else dy\n\
    \        val score = if hit then score + 1 else score\n\
    \      in\n\
    \        Screen.frame (screen, [(0, 0, Screen.text (Screen.small, Int.toString score)), bat, ball]);\n\
    \        play (screen, (place, score), (x + dx, y + dy), (dx, dy), left - 1)\n\
    \      end\n",
    "(52, 0), (60, 0), (2, 1)" )

let with_a_snake =
  ( "val cell = Screen.box (7, 7, white)\n\
     fun thing (x, y) = (8 * x, 8 * y, cell)\n\
     fun next (x, y) =\n\
    \  if y mod 2 = 0 then (if x = 15 then (x, y + 1) else (x + 1, y))\n\
    \  else if x = 0 then (x, (y + 1) mod 8) else (x - 1, y)\n\
     fun play (_, _, _, 0) = ()\n\
    \  | play (screen, body, food, left) =\n\
    \      let val body = next (List.hd body) :: List.take (body, List.length body - 1) in\n\
    \        Screen.frame (screen, thing food :: List.map thing body);\n\
    \        play (screen, body, food, left - 1)\n\
    \      end\n\
     fun grow (0, body) = body | grow (n, body) = grow (n - 1, next (List.hd body) :: body)\n",
    "grow (19, [(0, 0)]), (5, 7)" )

let that_runs =
  ( "val man = Screen.picture [\"00111000\", \"00111000\", \"00010000\", \"01111100\", \"10111010\", \
     \"10111010\", \"00111000\", \"00101000\", \"00101000\", \"01101100\"]\n\
     val cactus = Screen.picture [\"0011000\", \"1011010\", \"1011010\", \"1111110\", \"0011000\", \
     \"0011000\", \"0011000\", \"0011000\"]\n\
     val ground = Screen.box (128, 1, white)\n\
     fun play (_, _, _, _, 0) = ()\n\
    \  | play (screen, (y, dy), first, score, left) =\n\
    \      let\n\
    \        val dy = if y = 46 then ~6 else dy + 1\n\
    \        val y = Int.min (46, y + dy)\n\
    \        val first = if first < ~8 then 128 else first - 2\n\
    \      in\n\
    \        Screen.frame (screen, [(0, 56, ground), (100, 0, Screen.text (Screen.small, Int.toString (score div 30))), \
     (first, 48, cactus), (first + 64, 48, cactus), (12, y, man)]);\n\
    \        play (screen, (y, dy), first, score + 1, left - 1)\n\
    \      end\n",
    "(46, 0), 60, 0" )

(* A wall of four rows, of so many bricks each, of such a size and so far apart; the ball, the
   bat and how high the glass is.  Before each frame can stand a call, and other
   things under all of these and over them. *)
let a_wall ~bricks:(columns, wide, high, gap, color) ~ball:(ball, size) ~bat ~glass:(across, down) start ~before ~under ~over =
  ( Printf.sprintf
      "val round = Screen.picture [%s]\n\
       val flat = Screen.box (%s, white)\n\
       val bricks = List.concat (List.tabulate (4, fn row => List.tabulate (%d, fn column =>\n\
      \  (column * %d, 8 + row * %d, Screen.box (%d - %d, %d, %s)))))\n\
       fun play (_, _, _, _, _, 0) = ()\n\
      \  | play (screen, wall, place, (x, y), (dx, dy), left) =\n\
      \      let\n\
      \        val ball = (x, y, round)\n\
      \        val struck = List.exists (fn brick => Screen.overlap (ball, brick)) wall\n\
      \        val wall = if struck then List.filter (fn brick => not (Screen.overlap (ball, brick))) wall else wall\n\
      \        val place = if x > place then place + 2 else place - 2\n\
      \        val dx = if x <= 0 then 2 else if x >= %d then ~2 else dx\n\
      \        val dy = if y <= 0 orelse struck then 1 else if y >= %d then ~1 else dy\n\
      \      in\n\
      \        %sScreen.frame (screen, %swall @ [(place, %d, flat), ball%s]);\n\
      \        play (screen, wall, place, (x + dx, y + dy), (dx, dy), left - 1)\n\
      \      end\n"
      ball bat columns wide (high + gap) wide gap high color (across - size) (down - (2 * size)) before under
      (down - 4 - (if across > 128 then 6 else 0)) over,
    start )

let small_wall =
  a_wall ~bricks:(8, 16, 4, 1, "white") ~ball:("\"0110\", \"1111\", \"1111\", \"0110\"", 4) ~bat:"24, 3"
    ~glass:(128, 64) "bricks, 60, (60, 40), (2, ~1)"

let color_wall =
  a_wall ~bricks:(10, 32, 8, 2, "red")
    ~ball:
      ( "\"00111100\", \"01111110\", \"11111111\", \"11111111\", \"11111111\", \"11111111\", \"01111110\", \
         \"00111100\"",
        8 )
    ~bat:"48, 6" ~glass:(320, 240) "bricks, 160, (160, 100), (2, ~1)"

(* Sixteen dots by sixteen of two colors over as many of a third, which move by a dot each time. *)
let with_colors_over_one_another =
  ( "fun play (_, _, 0) = ()\n\
    \  | play (screen, x, left) =\n\
    \      ( Screen.frame (screen, [(x, 50, Screen.box (16, 16, red)), (x, 50, Screen.colors (Color.rgb (0, 200, 90), 0w0, \
     Screen.text (Screen.medium, \"oo\")))])\n\
    \      ; play (screen, if x > 200 then 0 else x + 1, left - 1) )\n",
    "10" )

(* A frame behind a show, which draws the whole glass, with that small show. *)
let a_small_show = "ignore (Screen.show (screen, 0, 0, Screen.box (8, 8, white)))"
let behind_a_show =
  ( "fun play (_, 0) = ()\n\
    \  | play (screen, left) =\n\
    \      ( " ^ a_small_show ^ "\n\
    \      ; Screen.frame (screen, [(0, 0, Screen.box (8, 8, white)), (9, 60, Screen.box (24, 3, white)), \
     (50, 30, Screen.box (4, 4, white))])\n\
    \      ; play (screen, left - 1) )\n",
    "" )

(* LEDs as screens: 25 whose pictures go to a process that takes none until all are sent, and
   a panel. *)
let on_25_leds = ("((), _)", "Screen.grid Services.screen")
let on_a_panel = ("{panel : ColorLed.strip}", "Screen.panel (panel, 64)")

let a_loop_of things =
  "fun play (_, 0) = ()\n\
  \  | play (screen, left) = (" ^ things ^ "; play (screen, left - 1))\n"

let taking clauses =
  "fun takes ((), inbox : Grid.picture Process.mailbox) =\n\
  \  (Process.sleep (Time.fromSeconds 60); ignore (Process.receive inbox))\n" ^ clauses

let still_leds = "Screen.frame (screen, [(0, 0, Screen.box (2, 1, white)), (1, 4, Screen.box (3, 1, white)), (3, 2, Screen.box (1, 1, white))])"
let that_stands_on_25 = (taking (a_loop_of still_leds), "")
let with_a_ball_on_25 =
  (taking (a_loop_of "Screen.frame (screen, [(left mod 5, left mod 4, Screen.box (1, 1, white)), (left mod 3, 4, Screen.box (3, 1, white))])"), "")
let behind_a_show_on_25 = (taking (a_loop_of ("ignore (Screen.show (screen, 0, 0, Screen.box (1, 1, white))); " ^ still_leds)), "")

let with_a_ball_on_a_panel =
  ( "val round = Screen.picture [\"0110\", \"1111\", \"1111\", \"0110\"]\n"
    ^ a_loop_of
        "Screen.frame (screen, [(0, 0, Screen.text (Screen.small, Int.toString (left div 30))), (left mod 60, left mod 26, round), \
         (left mod 52, 30, Screen.box (12, 2, red))])",
    "" )

(* What one frame takes, as the mean of so many behind the first of them: the steps with those of
   the program's own turn, the bytes that are sent and the exchanges, both for ten frames.  Of
   LEDs the bytes are the dots that a panel is given, and the exchanges the pictures that are
   handed over. *)
type frame_cost = { steps : int; bytes_of_ten : int; exchanges_of_ten : int }

let cost_of_frames ~behind ~count ~run ~part devices game =
  let of_run frames =
    let lines = snd (run (a_game devices game frames)) in
    let sent =
      List.filter_map
        (fun line ->
          match String.split_on_char ' ' line with
          | [ "0"; "0"; "closed"; device; "1"; "sent"; bytes ] when device = part ->
              Some (String.fold_left (fun digits c -> if c = '-' then digits else digits + 1) 0 bytes / 2, 1)
          | [ "0"; "0"; "called"; "0"; "1"; _; _; "="; "0" ] when devices == on_a_panel -> Some (1, 0)
          | [ "0"; "0"; "called"; "0"; "2"; "="; "0" ] when devices == on_a_panel -> Some (0, 1)
          | [ "0"; "0"; "send"; "service"; _; picture ] when devices == on_25_leds && String.length picture = 10 -> Some (0, 1)
          | _ -> None)
        lines
    in
    let sum of_one = List.fold_left (fun sum one -> sum + of_one one) 0 sent in
    (steps_in lines, sum fst, sum snd)
  in
  let few_steps, few_bytes, few = of_run behind and steps, bytes, all = of_run (behind + count) in
  { steps = (steps - few_steps) / count; bytes_of_ten = (bytes - few_bytes) * 10 / count; exchanges_of_ten = (all - few) * 10 / count }

(* Each game with its frame's cost, of the steps the most, and the heap that it runs in. *)
let costs_of_frames =
  [ ("three things that stand still", on_the_small_screen, that_stands, 2_048, { steps = 214; bytes_of_ten = 0; exchanges_of_ten = 0 });
    ("a ball, a bat and a score", on_the_small_screen, with_a_ball, 2_048, { steps = 4_174; bytes_of_ten = 549; exchanges_of_ten = 50 });
    ("a snake of 20", on_the_small_screen, with_a_snake, 2_048, { steps = 4_342; bytes_of_ten = 360; exchanges_of_ten = 60 });
    ("a runner", on_the_small_screen, that_runs, 2_048, { steps = 4_840; bytes_of_ten = 598; exchanges_of_ten = 73 });
    ("a wall of 32 bricks", on_the_small_screen, small_wall ~before:"" ~under:"" ~over:"", 3_072, { steps = 8_746; bytes_of_ten = 599; exchanges_of_ten = 52 });
    ("the whole glass", on_the_small_screen, behind_a_show, 2_048, { steps = 12_290; bytes_of_ten = 11_190; exchanges_of_ten = 470 });
    ("a wall in color", on_the_t_deck, color_wall ~before:"" ~under:"" ~over:"", 4_096, { steps = 15_880; bytes_of_ten = 7_186; exchanges_of_ten = 136 });
    ("two colors over one another", on_the_t_deck, with_colors_over_one_another, 4_096, { steps = 58_045; bytes_of_ten = 5_550; exchanges_of_ten = 80 });
    ("25 LEDs that stand still", on_25_leds, that_stands_on_25, 512, { steps = 237; bytes_of_ten = 0; exchanges_of_ten = 10 });
    ("a ball and a bat on 25 LEDs", on_25_leds, with_a_ball_on_25, 768, { steps = 3_696; bytes_of_ten = 0; exchanges_of_ten = 10 });
    ("the whole of 25 LEDs", on_25_leds, behind_a_show_on_25, 512, { steps = 2_411; bytes_of_ten = 0; exchanges_of_ten = 20 });
    ("a panel that stands still", on_a_panel, that_stands, 512, { steps = 216; bytes_of_ten = 0; exchanges_of_ten = 0 });
    ("a ball, a bat and a score on a panel", on_a_panel, with_a_ball_on_a_panel, 1_024, { steps = 5_171; bytes_of_ten = 530; exchanges_of_ten = 10 });
    ("the whole panel", on_a_panel, behind_a_show, 512, { steps = 43_091; bytes_of_ten = 21_120; exchanges_of_ten = 20 }) ]

(* Frames of the whole glass with many things, each behind a show, and what one takes, as the
   mean of two.  A run of dots asks the things of its strip alone, whether what is as wide as the
   glass lies under the others or over them. *)
let costs_of_first_frames =
  let before = a_small_show ^ ";\n        " in
  let border = ", (0, 0, Screen.box (320, 3, white)), (0, 0, Screen.box (3, 240, white)), (317, 0, Screen.box (3, 240, white))"
  and ground = "(0, 0, Screen.box (320, 240, Color.rgb (0, 0, 60))) :: "
  and line = "Screen.text (Screen.medium, \"0123456789012345678901234567890123456789\")" in
  let words = ", (0, 0, Screen.above (List.tabulate (15, fn _ => " ^ line ^ ")))"
  and lines = "Screen.frame (screen, List.tabulate (15, fn i => (0, 16 * i, " ^ line ^ ")))" in
  let of_color what ~under ~over stated = (what, on_the_t_deck, color_wall ~before ~under ~over, 4_096, stated) in
  [ ("the whole glass with a wall of 32 bricks", on_the_small_screen, small_wall ~before ~under:"" ~over:"", 3_072, { steps = 76_319; bytes_of_ten = 11_190; exchanges_of_ten = 470 });
    of_color "the whole glass with a wall in color" ~under:"" ~over:"" { steps = 705_826; bytes_of_ten = 1_538_490; exchanges_of_ten = 6_560 };
    of_color "such a wall within a border" ~under:"" ~over:border { steps = 862_512; bytes_of_ten = 1_538_490; exchanges_of_ten = 6_560 };
    of_color "such a wall on a ground" ~under:ground ~over:"" { steps = 992_854; bytes_of_ten = 1_538_490; exchanges_of_ten = 6_560 };
    of_color "such a wall under a page of words" ~under:"" ~over:words { steps = 4_292_184; bytes_of_ten = 1_538_490; exchanges_of_ten = 6_560 };
    ("the whole glass with 15 lines of words, a thing each", on_the_t_deck, (a_loop_of (before ^ lines), ""), 4_096,
      { steps = 2_716_009; bytes_of_ten = 1_538_490; exchanges_of_ten = 6_560 }) ]

let a_screen_with ~heap_space devices =
  (if devices == on_the_small_screen then
     "libraries = [\"screen\"]\n[devices]\noled = { at = \"I2C\", address = 0x3C }\n"
   else if devices == on_a_panel then
     "libraries = [\"screen\"]\n[devices]\npanel = { at = \"HUB75\", pixels = 2048 }\n"
   else if devices == on_25_leds then
     "libraries = [\"grid\", \"screen\"]\n"
   else
     "libraries = [\"screen\"]\n[devices]\nlcd = { at = \"SPI\", select = \"SCREEN_CS\" }\n\
      command = { at = \"SCREEN_DC\", end = \"hold\" }\n")
  ^ Printf.sprintf "[[process]]\nentry = \"main\"\nheap_space_bytes = %d\n" heap_space
  ^ if devices == on_25_leds then "[[process]]\nname = \"screen\"\nentry = \"takes\"\nmailbox_bytes = 8192\n" else ""

(* A frame of a text of 1,500 letters, made anew each time, a thousand times; of which the
   program itself keeps the last so many. *)
let a_thousand_texts ~kept =
  ( Printf.sprintf
      "fun long n = Screen.text (Screen.small, String.concat (List.tabulate (n, fn _ => \"0123456789\")))\n\
       fun play (_, _, 0) = ()\n\
      \  | play (screen, kept, left) =\n\
      \      let val text = long 150 in\n\
      \        ( Screen.frame (screen, [(left mod 9, 0, text)])\n\
      \        ; play (screen, List.take (text :: kept, Int.min (%d, List.length kept + 1)), left - 1) )\n\
      \      end\n"
      kept,
    "[]" )

(* A frame of a long text, then a call, and then a frame of as long a text again. *)
let a_text_behind call =
  ( "fun long n =\n\
    \  let val part = String.concat (List.tabulate (n, fn _ => \"0123456789\"))\n\
    \  in Screen.text (Screen.small, String.concat (List.tabulate (10, fn _ => part))) end\n\
     fun play (screen, oled, n) =\n\
    \  ( Screen.frame (screen, [(0, 0, long n)])\n\
    \  ; " ^ call
    ^ "\n\
      \  ; Screen.frame (screen, [(1, 0, long n)]) )\n",
    "oled" )

let calls_that_free =
  [ "Screen.print (screen, \"a\")"; "Screen.frame (screen, [])"; "ignore (Screen.show (screen, 0, 0, Screen.box (8, 8, white)))";
    "ignore (Screen.start screen)";
    (* A show of which an exchange fails, by the bytes that the runners' screen alone has. *)
    "ignore (I2c.exchange (oled, 0, fn room => Buffer.buildInto (room, <<0xF0:u8, 130:u8, 3:u8, 0:u8>>)));\n\
    \  (case Screen.show (screen, 0, 0, Screen.box (8, 8, white)) of Err Screen.Bus => () | _ => General.unreachable ())" ]

let frames_are_cheap ~runners ~work_dir =
  let run_on devices ~heap_space text =
    counted_run ~runners ~work_dir ~project:(a_screen_with ~heap_space devices) Driver.chosen text
  in
  let ends what lines =
    if not (List.mem "0 0 returned" lines) then
      fail "%s: it does not end in its process: %s" what (String.concat "; " (List.filter (contains ~part:"faulted") lines))
  in
  let held ~behind ~count ~frames (what, devices, game, heap_space, stated) =
    (* The number of the device that takes the dots, by the order of the names. *)
    let part = if devices == on_the_small_screen then "0" else "1" in
    let found = cost_of_frames ~behind ~count ~run:(run_on devices ~heap_space:65_536) ~part devices game in
    if found.steps > stated.steps || found.steps < stated.steps * 9 / 10
       || { found with steps = stated.steps } <> stated
    then
      fail "a frame of %s takes %d steps, and ten send %d bytes in %d exchanges, where %d, %d and %d are stated" what
        found.steps found.bytes_of_ten found.exchanges_of_ten stated.steps stated.bytes_of_ten stated.exchanges_of_ten;
    ends what (snd (run_on devices ~heap_space (a_game devices game (frames devices))))
  in
  (* Three hundred times a whole panel is more than a runner does, as many pictures of 25 LEDs
     more than the mailbox holds, and a hundred times the T-Deck's glass more than it writes. *)
  List.iter (held ~behind:10 ~count:100 ~frames:(fun devices -> if devices == on_a_panel || devices == on_25_leds then 100 else 300))
    costs_of_frames;
  List.iter (held ~behind:1 ~count:2 ~frames:(fun _ -> 5)) costs_of_first_frames;
  let on_small ~heap_space game times = snd (run_on on_the_small_screen ~heap_space (a_game on_the_small_screen game times)) in
  let outgrows what lines =
    if not (List.mem "0 0 faulted heap_limit" lines) then fail "%s is not found out" what
  in
  ends "a thousand frames of a text" (on_small ~heap_space:8_192 (a_thousand_texts ~kept:0) 1000);
  outgrows "a program that keeps its last three texts" (on_small ~heap_space:8_192 (a_thousand_texts ~kept:3) 1000);
  List.iter (fun call -> ends ("a frame behind " ^ call) (on_small ~heap_space:5_120 (a_text_behind call) 30)) calls_that_free;
  outgrows "a list that a frame keeps" (on_small ~heap_space:5_120 (a_text_behind "()") 30);
  Printf.printf "app_differential: the frames of %d games take the steps, bytes and exchanges stated, and keep one list\n"
    (List.length costs_of_frames + List.length costs_of_first_frames)

let pictures_are_cheap ~runners ~work_dir =
  costs_hold ~runners ~work_dir ~project:(a_glass ()) ~program:on_a_glass glass_costs;
  costs_hold ~runners ~work_dir ~project:(a_color_glass ()) ~program:on_a_color_glass color_costs;
  let run_on project text = counted_run ~runners ~work_dir ~project Driver.chosen text in
  let run ?sizes text = run_on (a_glass ?sizes ()) text in
  steps_hold ~run:(run ?sizes:None) ~program:on_a_glass steps_of_pictures;
  steps_hold ~run:(run_on (a_color_glass ~sizes:"scratch_bytes = 128\n" ())) ~program:on_a_color_glass steps_of_colors;
  steps_hold ~run:(run ?sizes:None) ~program:(printing ~long:ten_thousand) steps_of_prints;
  steps_hold ~run:(run ?sizes:None) ~program:(printing ~long:degrees) steps_of_signs;
  steps_hold ~run:(run ~sizes:sizes_of_lines) ~program:making_lines steps_of_lines;
  steps_hold ~run:(run ?sizes:None) ~program:making_lines steps_of_a_grid;
  let printed = run ~sizes:sizes_of_a_print (printing "Screen.print (screen, Int.toString left)" 1000) in
  let printed_bytes = bytes_reserved printed in
  if not (List.mem "0 0 returned" (snd printed)) then
    fail "a thousand prints do not end in their process: %s"
      (String.concat "; " (List.filter (contains ~part:"faulted") (snd printed)));
  if printed_bytes > bytes_of_a_thousand_prints then
    fail "a thousand prints allocate %d bytes, where %d are stated" printed_bytes bytes_of_a_thousand_prints;
  let graphs ~kept = run ~sizes:sizes_of_a_graph (a_thousand_graphs ~kept) in
  let ran = graphs ~kept:false in
  if not (List.mem "0 0 returned" (snd ran)) then
    fail "a thousand graphs do not end in their process: %s"
      (String.concat "; " (List.filter (contains ~part:"faulted") (snd ran)));
  let bytes = bytes_reserved ran in
  if bytes > bytes_of_a_thousand then
    fail "a thousand graphs allocate %d bytes, where %d are stated" bytes bytes_of_a_thousand;
  if not (List.mem "0 0 faulted heap_limit" (snd (graphs ~kept:true))) then
    fail "a program that keeps its last three graphs is not found out";
  Printf.printf
    "app_differential: %d shows of a picture and %d pictures of lines take the steps stated, a thousand \
     graphs %d bytes and a thousand prints %d\n"
    (List.length steps_of_pictures + List.length steps_of_colors + List.length steps_of_prints + List.length steps_of_signs)
    (List.length steps_of_lines + List.length steps_of_a_grid) bytes printed_bytes

(* A process that ends within an instruction, here one that allocates past its heap's
   limit, hides nothing that the next one in its slot starts: of four that run after
   each other, each starts the first instruction of the code. *)
let restarts_are_counted ~runners ~work_dir =
  let project =
    "[[process]]\nentry = \"fills\"\nheap_space_bytes = 512\non_fault = \"restart\"\n\
     restart_limit = 3\nrestart_window_ms = 1000\n"
  and text =
    "fun grow (0, l) = l\n\
    \  | grow (n, l) = grow (n - 1, n :: l)\n\
     fun fills () = ignore (List.length (grow (1000, [])))\n"
  in
  let _, lines = counted_run ~runners ~work_dir ~project Driver.chosen text in
  if not (List.mem "0 3 faulted heap_limit" lines && List.mem "started 0 4" lines) then
    fail "the starts of a process that is begun again are not counted: %s" (String.concat "; " lines)

(* The costs that are stated, and the seeded faults: a read that copies what it was
   given once more, and beside a library's call an allocation, which is a reserve and an
   alloc, and a timer's message. *)
let costs_that_are_stated ~runners ~work_dir =
  let bluetooth = calling_bluetooth and library = calling_a_library in
  costs_hold ~runners ~work_dir ~project:peer ~program:bluetooth bluetooth_costs;
  costs_hold ~runners ~work_dir ~project:outputs ~program:library library_costs;
  costs_hold ~runners ~work_dir ~project:a_stepper ~program:calling_a_stepper stepper_costs;
  costs_hold ~runners ~work_dir ~project:screen ~program:calling_the_grid grid_costs;
  costs_hold ~runners ~work_dir ~project:a_loudspeaker ~program:calling_a_loudspeaker sound_costs;
  costs_hold ~builds:builds_with_constants ~runners ~work_dir ~project:a_recorder
    ~program:calling_a_recorder recording_costs;
  costs_hold ~runners ~work_dir ~project:kept_values ~program:calling_the_store number_costs;
  costs_hold ~runners ~work_dir ~project:kept_values ~program:calling_kept_bytes kept_bytes_costs;
  let whole = 0 and not_acknowledged = 1 and late = 4 in
  let hold ?builds program costs fate =
    costs_hold ?builds ~runners ~work_dir ~project:a_part ~program:(program fate) costs
  in
  List.iter (hold calling_a_part register_costs) [ whole; not_acknowledged; late ];
  let of_it = "Mpu6050" in
  let accelerates costs = hold ~builds:builds_with_constants (calling_a_sensor of_it) costs in
  let fate of_all = (0xF0, of_all) and loses_its_power = (0x6B, 0x80) in
  List.iter (accelerates (acceleration_costs ~heap_of_the_axes:2 of_it)) [ fate whole; fate late ];
  accelerates (acceleration_costs ~heap_of_the_axes:0 of_it) (fate not_acknowledged);
  accelerates (acceleration_costs ~exchanges:2 ~heap_of_the_axes:2 of_it) loses_its_power;
  let of_it = "Lsm303agr" in
  let accelerates heap_of_the_axes fate =
    costs_hold ~builds:builds_with_constants ~runners ~work_dir ~project:a_microbit_part
      ~program:(calling_a_sensor of_it fate) (acceleration_costs ~heap_of_the_axes of_it)
  in
  let as_at_power_up = (0x20, 0x07) in
  List.iter (accelerates 2) [ fate whole; fate late; as_at_power_up ];
  accelerates 0 (fate not_acknowledged);
  costs_hold ~runners ~work_dir ~project:a_compass ~program:calling_a_compass compass_costs;
  let h = Char.code 'h' in
  List.iter
    (fun (key, costs) ->
      costs_hold ~runners ~work_dir ~project:a_keyboard ~program:(calling_a_keyboard key) costs)
    [ (0, keyboard_costs); (h, keyboard_costs @ next_key_costs) ];
  let counted ~project ~program call stated =
    if cost_of ~runners ~work_dir ~project ~program Driver.chosen call <> stated then
      fail "%s is not counted as it is" call
  in
  counted ~project:peer ~program:bluetooth "Bytes.copyHeap (Bluetooth.read value)"
    { nothing with heap = 2; copies = 2 };
  counted ~project:outputs ~program:library "List.app (fn degrees => Servo.set (servo, degrees)) [left]"
    { nothing with heap = 2 };
  counted ~project:outputs ~program:library
    "(Servo.set (servo, left); ignore (Process.sendAfter (inbox, Time.fromMilliseconds 1, ())))"
    { nothing with messages = 1 }

(* ---- Sounds ---- *)

(* Says of each of the project's sounds how long it is and the bytes, in one number that
   a byte changes wherever it stands. *)
let reader_of_sounds =
  "fun sum (_, 0, total) = total\n\
  \  | sum (sound, left, total) =\n\
  \      sum (sound, left - 1, (total * 31 + Sound.byte (sound, left - 1)) mod 1000003)\n\
   fun say sound =\n\
  \  Log.line (Int.toString (Sound.length sound) ^ \" \" ^\n\
  \            Int.toString (sum (sound, Sound.length sound, Sound.length sound)))\n\
   fun main () = (say Sounds.short; say Sounds.long; say Sounds.one)\n"

(* In every build a program reads of a sound the bytes that the evaluator reads, which
   are those of the file as it was converted, and the start and the reading of a long
   sound allocate what those of a short one do, in a heap that has no room for a copy of
   either: its bytes stay in the image. *)
let sounds_are_read_in_place ~runners ~work_dir =
  let of_lengths short long =
    let files =
      [ ("short.wav", Sound_project.every_level ~first:77 short); ("long.wav", Sound_project.every_level long);
        ("one.wav", Sound_project.every_level 1) ]
    in
    let lines = "short = \"short.wav\"\nlong = \"long.wav\"\none = \"one.wav\"\n" in
    let manifest = App_fixture.manifest (Sound_project.project_file lines ^ "[[process]]\nheap_space_bytes = 1024\n") in
    match Sound_project.read ~files manifest with
    | Ok project -> (manifest, project)
    | Error text -> fail "%s" text
  in
  let run ((manifest : Manifest.t), project) options =
    match compiled ~project options manifest reader_of_sounds with
    | Error text -> fail "not built: %s" text
    | Ok (built, image) -> (built, image_file work_dir image)
  in
  let agree of_lengths =
    let manifest, ((libraries, sounds) as project) = of_lengths in
    let app = App_fixture.app ~libraries ~sounds ~step_bound:Eval.step_bound manifest reader_of_sounds in
    List.iter
      (fun (name, options) ->
        let _, image = run (manifest, project) options in
        let record = recorded ~runners ~image manifest.classes (List.hd runs) in
        match App_run.compare app (recording record) with
        | Agrees -> ()
        | (Agrees_as_prefix | Differs _ | Undecided _) as verdict ->
            fail "%s: %s" name (App_run.describe_verdict verdict))
      builds
  in
  let allocated of_lengths options =
    let built, image = run of_lengths options in
    let output = output_of ~runners ~image (a_run "app_runner_counts" ~fuel:whole_grant) in
    bytes_reserved (built, String.split_on_char '\n' output)
  in
  let short = of_lengths 40 1_100 and long = of_lengths 40 6_000 in
  agree short;
  agree long;
  List.iter
    (fun (name, options) ->
      let few = allocated short options and many = allocated long options in
      if few <> many then
        fail "%s: a sound of 6,000 bytes allocates %d bytes, and one of 1,100 allocates %d" name many few)
    builds

(* ---- What processes say ---- *)

(* Texts of lengths about the bound, those of the one process and those of the other. *)
let texts =
  let bound = Isa.text_shown_bytes in
  let letters count = String.init count (fun i -> Char.chr (Char.code 'a' + (i mod 26))) in
  let and_then ending count = letters count ^ ending in
  let two = and_then "\xC3\xA9" and three = and_then "\xE2\x82\xAC" in
  let four = and_then "\xF0\x9F\x98\x80" in
  [ ([ "one"; ""; letters bound ], [ "me"; letters (bound + 1) ]);
    ([ "a\nb\000\027\127\"\\"; letters (bound + 20) ], [ ""; two 3; "" ]);
    ([ two (bound - 2) ], [ two (bound - 1) ]);
    ([ two (bound - 2) ^ "z" ], [ three (bound - 3) ^ "z" ]);
    ([ three (bound - 2) ], [ three (bound - 1) ]);
    ([ four (bound - 4) ^ "z" ], [ four (bound - 3) ]);
    ([ four (bound - 2) ], [ four (bound - 1) ]) ]

(* Two processes that say these texts and return. *)
let speakers number (first, second) =
  let line text =
    let code c = Printf.sprintf "\\%03d" (Char.code c) in
    "Log.line \"" ^ String.concat "" (List.map code (List.of_seq (String.to_seq text))) ^ "\""
  in
  let speaker name texts =
    Printf.sprintf "fun %s () = (%s)\n" name (String.concat "; " (List.map line texts))
  in
  App_programs.speakers
    (Printf.sprintf "texts about the bound, %d" number)
    (speaker "first" first ^ speaker "second" second)

let about_the_bound = List.mapi speakers texts
let saying_local_texts = [ App_programs.says_from_a_region; App_programs.says_lent_bytes ]
let speaking = (App_programs.alternating :: saying_local_texts) @ about_the_bound

(* A step of a pending collection has the price of its phase, the dearest 16. *)
let every_collecting_grant =
  List.init 60 (fun more -> a_run "app_runner_collects" ~fuel:(16 + more))

(* The same runs under hosts that take what was said behind every run and now and
   then, as others take nothing. *)
let and_taking runs =
  runs @ List.concat_map (fun takes -> List.map (fun run -> { run with takes }) runs) [ 1; 7 ]

(* Every text that is said is as the evaluator has it, whatever the host takes and
   whatever the queue has room for: in turn at every grant, with a collection at every
   collection point too. *)
let texts_are_said ~runners ~work_dir =
  let tally = { runs = 0; events = 0; said = [] } in
  let compared runs = run_program ~runs ~runners ~work_dir ~builds:[ List.hd builds ] tally in
  compared (runs @ every_grant @ every_collecting_grant) App_programs.drawing;
  compared (and_taking (every_grant @ every_collecting_grant)) App_programs.alternating;
  List.iter (compared (and_taking runs)) speaking;
  Printf.printf "app_differential: %d acts of processes that say texts compared in %d runs\n%!"
    tally.events tally.runs

(* A program with what it is judged by and the bytes of its image. *)
let built_to_say program =
  match build Driver.chosen program with
  | Not_built text -> fail "%s: not built: %s" program.App_programs.name text
  | Image bytes -> (program, evaluated program, bytes)

(* Whether some app that says texts shows the runner's fault under a host that takes
   as [takes] says.  The least grant ends before each step that says a text, and so a
   host that takes behind every run leaves the queue empty for each. *)
let text_fault_shows ~runners ~work_dir apps ~takes seed =
  let run =
    a_run ~takes ("app_runner_seed_" ^ seed) ~fuel:(Isa.opcode_info Opcode_log).cost
  in
  List.exists
    (fun ((program : App_programs.t), evaluation, bytes) ->
      let image = image_file work_dir bytes in
      let record = recorded ~runners ~image program.manifest.classes run in
      match judged evaluation record with () -> false | exception Failed _ -> true)
    apps

(* A text is reported wrongly under every host, but for the fault that makes the
   report depend on the queue: it shows only where the queue is full, so that it does
   not where the host takes always says that this host's takes are real. *)
let text_faults_are_caught ~runners ~work_dir =
  let shows = text_fault_shows ~runners ~work_dir (List.map built_to_say speaking) in
  List.iter
    (fun (seed, under_takes) ->
      if not (shows ~takes:0 seed) then fail "seed %s not caught" seed;
      if shows ~takes:1 seed <> under_takes then
        fail "seed %s, under a host that takes always, is %scaught" seed
          (if under_takes then "not " else ""))
    [ ("byte_short", true); ("first_speaks", true); ("cut_anywhere", true);
      ("said_where_kept", false) ]

(* ---- Values that are kept ---- *)

(* A start of a board: the project by its name, its file and its program; the hands on
   its button; when the host stops it; what its phone writes; and what it must do, in
   order: of its acts, those that [part] is in, and a part of each. *)
type start = {
  project : string;
  file : string;
  text : string;
  hands : string;
  stop : int option;
  phone : string;
  part : string;
  expected : string list;
}

let says_in_order lines = (" says ", List.map (Printf.sprintf "says %S") lines)

(* A program that takes the numbers of [stated], each a name with its first value, says
   what each is, and then sets those of [sets]. *)
let keeper project stated ?(sets = []) lines =
  let part, expected = says_in_order lines in
  let names = List.map fst stated in
  let says name = Printf.sprintf "Log.line (\"%s \" ^ Int.toString (Store.get %s))" name name in
  let to_set (name, number) = Printf.sprintf "Store.set (%s, %d)" name number in
  { project;
    file = "[store]\n" ^ String.concat "" (List.map (fun (name, first) -> Printf.sprintf "%s = %d\n" name first) stated);
    text =
      Printf.sprintf "fun main {%s} = (%s)\n"
        (String.concat ", " (List.map (fun name -> name ^ " : Store.number") names))
        (String.concat "; " (List.map says names @ List.map to_set sets));
    hands = ""; stop = None; phone = ""; part; expected }

(* A program that says the bytes [saved], of at most [most], and the number [other], which it
   then sets; and that writes the bytes of a text, if one is given. *)
let bytes_keeper ?(most = 6) ?writes other lines =
  let part, expected = says_in_order lines in
  let write text =
    Printf.sprintf
      "\n\
      \  ; case Store.write (saved, String.toBytes \"%s\") of\n\
      \      Ok () => () | Err Store.TooLong => Log.line (\"too long, \" ^ text saved)"
      text
  in
  { project = "bytes"; file = Printf.sprintf "[store]\nsaved = { bytes = %d }\nother = 0\n" most;
    text =
      Printf.sprintf
        "fun text saved = case String.fromBytes (Store.read saved) of SOME text => text | NONE => \"?\"\n\
         fun main {saved : Store.bytes, other : Store.number} =\n\
        \  ( Log.line (\"saved \" ^ text saved)\n\
        \  ; Log.line (\"other \" ^ Int.toString (Store.get other))\n\
        \  ; Store.set (other, %d)%s )\n"
        other (Option.fold ~none:"" ~some:write writes);
    hands = ""; stop = None; phone = ""; part; expected }

(* The first block of each language in the design, which are the game's. *)
let game_of design ~first ~hands lines =
  let part, expected = says_in_order lines in
  let block language =
    let opening = "\n```" ^ language ^ "\n" in
    match Str.search_forward (Str.regexp_string opening) design 0 with
    | exception Not_found -> fail "the design shows no %s" language
    | at ->
        let from = at + String.length opening in
        String.sub design from (Str.search_forward (Str.regexp_string "```") design from - from)
  in
  { project = "presses";
    file = Str.global_replace (Str.regexp "best = 0") ("best = " ^ string_of_int first) (block "toml");
    text = block "sml"; hands; stop = Some 7000; phone = ""; part; expected }

(* The programs of kept bytes that this test has as files. *)
let program_file directory name = In_channel.with_open_bin (Filename.concat directory name) In_channel.input_all

(* The lamp that keeps its color: what the phone writes, and the colors of the whole strip,
   each from its first pixel on. *)
let lamp ?(alter = fun text -> text) directory ~phone colors =
  { project = "lamp"; file = program_file directory "lamp.toml";
    text = alter (program_file directory "lamp.sml"); hands = ""; stop = None; phone;
    part = "operation 1 of device 2 with (0 ";
    expected = List.map (Printf.sprintf "with (0 %d)") colors }

(* Each list is one memory.  What a start must say follows from the lines of the starts
   before it. *)
let kept_over_starts design directory =
  let game = game_of design in
  let edited start = { start with text = "(* Another comment. *)\n" ^ start.text } in
  let trip = keeper "trip" in
  [ ( "the game",
      [ game ~first:0 ~hands:"1:9,9,9,9,9,9" [ "presses 3, best 3" ];
        game ~first:0 ~hands:"1:9,9" [ "presses 1, best 3" ];
        edited (game ~first:50 ~hands:"1:9,9" [ "presses 1, best 3" ]) ] );
    ( "a first value",
      [ trip [ ("far", 5) ] [ "far 5" ]; trip [ ("far", 6) ] ~sets:[ ("far", 6) ] [ "far 6" ];
        trip [ ("far", 7) ] [ "far 6" ] ] );
    ( "names",
      [ trip [ ("far", 1) ] ~sets:[ ("far", 10) ] [ "far 1" ];
        trip [ ("wide", 2) ] ~sets:[ ("wide", 20) ] [ "wide 2" ];
        keeper "walk" [ ("far", 3) ] ~sets:[ ("far", 30) ] [ "far 3" ];
        trip [ ("far", 1) ] [ "far 10" ];
        trip [ ("wide", 2); ("far", 1) ] [ "wide 20"; "far 10" ];
        keeper "walk" [ ("far", 3) ] [ "far 30" ] ] );
    ( "two projects of one name",
      [ trip [ ("far", 1); ("both", 0) ] ~sets:[ ("far", 11); ("both", 1) ] [ "far 1"; "both 0" ];
        trip [ ("near", 4); ("both", 0) ] ~sets:[ ("near", 40); ("both", 2) ] [ "near 4"; "both 1" ];
        trip [ ("far", 1); ("both", 0) ] [ "far 11"; "both 2" ];
        trip [ ("near", 4); ("both", 0) ] [ "near 40"; "both 2" ] ] );
    ( "bytes",
      [ bytes_keeper ~writes:"longer" 1 [ "saved "; "other 0" ];
        bytes_keeper ~most:5 2 [ "saved "; "other 1" ];
        bytes_keeper 3 [ "saved longer"; "other 2" ];
        keeper "bytes" [ ("saved", 7); ("other", 0) ] ~sets:[ ("other", 4) ] [ "saved 7"; "other 3" ];
        bytes_keeper ~writes:"too long" 5 [ "saved longer"; "other 4"; "too long, longer" ];
        bytes_keeper ~writes:"" 6 [ "saved longer"; "other 5" ];
        bytes_keeper 7 [ "saved "; "other 6" ] ] );
    ( "the lamp",
      [ lamp directory ~phone:"ff8000," [ 0xff8000 ]; lamp directory ~phone:"-" [ 0xff8000 ];
        lamp directory ~phone:"-" [ 0xff8000 ] ] ) ]

let program_of_start { project; file; text; _ } =
  match Manifest.read ~path:(project ^ ".toml") file with
  | Error { Toml_table.text; _ } -> fail "%s" text
  | Ok manifest -> { App_programs.name = project; manifest; text; settled = []; shows = [] }

(* The image of a program whose keys are those of its values' names left out. *)
let without_names { project; _ } (program : App_programs.t) image =
  let rekeyed image ({ name; _ } : Store_lines.line) =
    let key = Str.regexp_string (Store_needs.key ~project name) in
    Str.global_substitute key (fun _ -> Store_needs.key ~project "") image
  in
  let image = List.fold_left rekeyed image program.manifest.store.lines in
  let sum_at = Image.header_crc32.offset in
  let summed = Bytes.of_string image in
  Bytes.set_int32_le summed sum_at 0l;
  Bytes.set_int32_le summed sum_at (Container.crc32 (Bytes.to_string summed));
  Bytes.to_string summed

(* The acts of a start over [memory], which are what the evaluator does too. *)
let acts_of_start ?(altered = fun _ _ image -> image) ?(options = Driver.chosen) ?faults ~runners ~work_dir ~memory
    run start =
  let program = program_of_start start in
  match build options program with
  | Not_built text -> fail "not built: %s" text
  | Image bytes ->
      let image = image_file work_dir (altered start program bytes) in
      let record =
        recorded ~more:[ start.hands; ""; memory; start.phone ] ~runners ~image program.manifest.classes
          { run with stop = start.stop }
      in
      judged ?faults (evaluated program) record;
      List.map (fun { event; _ } -> App_run.describe_event event) record.lines

let fresh_memory work_dir =
  let memory = Filename.concat work_dir "kept.range" in
  if Sys.file_exists memory then Sys.remove memory;
  memory

(* Runs the starts of a list one behind another over one memory. *)
let keeps ?altered ~runners ~work_dir run starts =
  let memory = fresh_memory work_dir in
  List.iteri
    (fun index ({ part; expected; _ } as start) ->
      let found =
        try List.filter (contains ~part) @@ acts_of_start ?altered ~runners ~work_dir ~memory run start
        with Failed text -> fail "start %d: %s" index text
      in
      if not (List.equal (fun act part -> contains ~part act) found expected) then
        fail "start %d: %s: not %s" index (String.concat "; " found) (String.concat "; " expected))
    starts

(* Whether a write of kept bytes, operation 1 of the device, was begun and not ended. *)
let is_cut_in_a_write ~device acts =
  let count act =
    let part = Printf.sprintf " %s operation 1 of device %d " act device in
    List.length (List.filter (contains ~part) acts)
  in
  count "opens" > count "closes"

(* Two ends that are one value, over the two that an earlier calibration kept: whatever cuts a
   new one short, each start and each process that begins again reads the two old ends or the
   two new ones, and some cuts leave each.  The calibration is stopped behind one grant after
   another around and within its write, as by the host.  A process that reads the ends, writes
   them and reads them again from deeper calls faults where its stack ends, before the write or
   behind it, for one size of that after another, and begins again.
   None of its faults can lie within the write, where nothing of a program runs: that a holder
   ended there leaves the value is test_store_devices.c's. *)
let ends_are_of_one_calibration ~runners ~work_dir directory =
  let calibrated ~stop (low, high) =
    { project = "calibration"; file = program_file directory "calibration.toml";
      text = program_file directory "calibration.sml";
      hands = Printf.sprintf "0:1,3/2:100,%d,%d,%d,500" low low high;
      stop = Some stop; phone = ""; part = ""; expected = [] }
  in
  let saying =
    "fun say ends =\n\
    \  case Store.read ends of\n\
    \    <<low:u16, high:u16>> =>\n\
    \      Log.line (Int.toString (U16.toInt low) ^ \" to \" ^ Int.toString (U16.toInt high))\n\
    \  | _ => Log.line \"none\"\n"
  in
  let reading =
    { (calibrated ~stop:0 (0, 0)) with
      file = "[store]\nends = { bytes = 4 }\n"; hands = ""; stop = None;
      text = saying ^ "fun main {ends : Store.bytes} = say ends\n" }
  in
  let faulting stack_bytes =
    { reading with
      file =
        Printf.sprintf
          "%s[[process]]\nentry = \"main\"\nstack_bytes = %d\non_fault = \"restart\"\nrestart_limit = 2\n\
           restart_window_ms = 1000\n"
          reading.file stack_bytes;
      text =
        saying
        ^ "fun keep ends = ignore (Store.write (ends, Bytes.buildHeap <<200:u16, 900:u16>>))\n\
           fun deeper (ends, 0) = (say ends; 0)\n\
          \  | deeper (ends, n) = 1 + deeper (ends, n - 1)\n\
           fun main {ends : Store.bytes} = (say ends; keep ends; ignore (deeper (ends, 4)))\n" }
  in
  let memory = fresh_memory work_dir in
  let acts ?options ?faults run start = acts_of_start ?options ?faults ~runners ~work_dir ~memory run start in
  let plain = List.hd runs in
  ignore (acts plain (calibrated ~stop:150 (400, 800)) : string list);
  let before = In_channel.with_open_bin memory In_channel.input_all in
  (* The acts of a start that is cut, and whether the one behind it reads the new ends. *)
  let cut ?options ?faults run start =
    Out_channel.with_open_bin memory (fun channel -> Out_channel.output_string channel before);
    let cut = acts ?options ?faults run start in
    let is_new line =
      if contains ~part:"\"400 to 800\"" line then false
      else if contains ~part:"\"200 to 900\"" line then true
      else fail "the ends are of no calibration: %s" line
    in
    let read acts = List.map is_new (List.filter (contains ~part:" says ") acts) in
    ignore (read cut : bool list);
    match read (acts plain reading) with
    | [ is_new ] -> (cut, is_new)
    | _ -> fail "the start behind a cut one does not read the ends once"
  in
  let hold what cuts =
    let lies_behind is_new = List.exists (fun (_, read) -> read = is_new) cuts in
    if not (lies_behind true && lies_behind false) then fail "%s lie all on one side of the write" what
  in
  List.iter
    (fun fuel ->
      let run = a_run ~pace:1 "app_runner_switch" ~fuel in
      let stops = List.init 50 (fun more -> cut run (calibrated ~stop:(55 + more) (200, 900))) in
      let what = Printf.sprintf "the stops under a grant of %d" fuel in
      hold what stops;
      if not (List.exists (fun (acts, _) -> is_cut_in_a_write ~device:1 acts) stops) then fail "%s: none came within the write" what)
    [ 17; 19 ];
  let run_of_stack more = cut ~options:(List.assoc "kept" builds) ~faults:true plain (faulting (28 + (4 * more))) in
  let has_faulted (acts, _) = List.exists (contains ~part:"ends with the fault StackLimit") acts in
  hold "the faults" (List.filter has_faulted (List.init 48 run_of_stack))

(* The lamp that writes each value it reads, shown or not. *)
let keeping_no_color text =
  let moved = "\n                          ; ignore (Store.write (saved, value)) )" in
  let behind = "\n       ; shine" in
  let replaced what by text =
    if not (contains ~part:what text) then fail "the lamp has no %S" what;
    Str.replace_first (Str.regexp_string what) by text
  in
  replaced moved " )" text |> replaced behind ("\n       ; ignore (Store.write (saved, value))" ^ behind)

let values_are_kept ~runners ~work_dir design directory =
  let lists = kept_over_starts design directory in
  List.iter
    (fun (what, starts) ->
      List.iter
        (fun run ->
          try keeps ~runners ~work_dir run starts
          with Failed text -> fail "%s, %s: %s" what (run_text run) text)
        runs)
    lists;
  (* The seed: a key made without the value's name. *)
  (match keeps ~altered:without_names ~runners ~work_dir (List.hd runs) (List.assoc "names" lists) with
   | () -> fail "keys without the values' names are not caught"
   | exception Failed text when contains ~part:"says \"wide 10\": not" text -> ());
  (* And a lamp whose write stands outside the match: dark after a phone's empty value. *)
  (let starts =
     [ lamp directory ~alter:keeping_no_color ~phone:"ff8000," [ 0xff8000 ]; lamp directory ~phone:"-" [ 0xff8000 ] ]
   in
   match keeps ~runners ~work_dir (List.hd runs) starts with
   | () -> fail "a lamp that keeps no color is not caught"
   | exception Failed text when contains ~part:"start 1: : not" text -> ());
  ends_are_of_one_calibration ~runners ~work_dir directory;
  Printf.printf "app_differential: what %d programs keep is theirs in the next start\n%!"
    (List.fold_left (fun sum (_, starts) -> sum + List.length starts) 0 lists)

(* ---- The seeded faults ---- *)

let seeds =
  [ "outcomes_exchanged"; "fields_exchanged"; "no_wake"; "origin_over_message";
    "origin_parts_exchanged";
    "exact_refused"; "outcome_unwritten"; "token_kept"; "firing_lost"; "canceled_live";
    "timeout_leaves_target"; "any_serial"; "watch_owes_nothing";
    "ring_stays"; "discards_uncounted"; "serial_afresh"; "wait_constant"; "allowance_short";
    "wall_clock"; "alive_from_beginning"; "charged_to_all"; "app_wait_from_fault";
    "stop_keeps_restart"; "no_slot_in_cleanup"; "slot_before_size"; "argument_left_out";
    "late_monitor_waits"; "slot_kept" ]

(* The first program whose comparison finds the runner's fault, and what it
   finds.  One that the fault keeps from its end says nothing, and neither does a
   run in which the runner without the fault differs too. *)
let caught ~runners ~work_dir seed programs =
  let runner = "app_runner_seed_" ^ seed in
  let still = a_run runner ~fuel:whole_grant in
  let seeded = List.map (fun run -> { run with runner }) in
  let paced = seeded paced_runs and stopped = seeded stopped_runs in
  let differs (program : App_programs.t) evaluation image run =
    match recorded ~runners ~image program.manifest.classes run with
    | exception Failed _ -> None
    | { whole = false; _ } -> None
    | record -> (
        match judged (Lazy.force evaluation) record with
        | () -> None
        | exception Failed text ->
            let sound = { run with runner = "app_runner_switch" } in
            (try
               judged (Lazy.force evaluation)
                 (recorded ~runners ~image program.manifest.classes sound)
             with Failed text ->
               fail "%s, without the fault, %s: %s" program.name (run_text sound) text);
            Some (program.name ^ ": " ^ text))
  in
  List.find_map
    (fun (program : App_programs.t) ->
      match build Driver.chosen program with
      | Not_built _ -> None
      | Image bytes ->
          let image = image_file work_dir bytes in
          let evaluation = lazy (evaluated program) in
          List.find_map (differs program evaluation image)
            ((still :: (if reads_the_clock program then paced else []))
            @ if List.memq program App_programs.restarts then stopped else []))
    programs

(* ---- All ---- *)

let read_file path = In_channel.with_open_bin path In_channel.input_all

(* The apps of a directory, each a source and its manifest.  One that finds
   a wrong value ends with a fault, on the evaluator too where the fault is of
   the stages they share, so a process of each must return. *)
let of_directory directory =
  let read name = read_file (Filename.concat directory name) in
  let program source =
    let name = Filename.chop_suffix source ".sml" in
    match Manifest.read ~path:(name ^ ".toml") (read (name ^ ".toml")) with
    | Error { Toml_table.text = text; _ } -> fail "%s" text
    | Ok manifest ->
        { App_programs.name; manifest; text = read source; settled = [];
          shows = [ "returns" ] }
  in
  let sources =
    Sys.readdir directory |> Array.to_list
    |> List.filter (fun name -> Filename.check_suffix name ".sml")
  in
  if sources = [] then fail "no app in %s" directory;
  List.map program (List.sort String.compare sources)

let seed = 8606
let generated_programs = 120

(* A type past a bound of a message is refused by the build, for that reason
   alone; most programs must be built and exchange a message. *)
let past_bound text = List.exists (fun part -> contains ~part text)
    [ "a message at most"; "a message has at most"; "a message takes at most"; "a message to at most";
      "more than the message limit"; "more than the 12 an element holds" ]

let least_exchanging = generated_programs * 6 / 10

let () =
  let runners = Sys.argv.(1) and note = Sys.argv.(4) in
  let directories = [ Sys.argv.(2); Sys.argv.(3) ] and walkthrough = Sys.argv.(5) in
  let work_dir = Sys.argv.(6) in
  (* Each with the moment at which it is stopped and an act that some run has: the LED
     set to the reply of 1023, a reply that is no distance, the last
     reading behind tries that fail, and the start of a 7 on the screen. *)
  let asking =
    [ (Sys.argv.(7), 200, "with (1023000 1023000)"); (Sys.argv.(8), 2000, "says \"nothing in range\"");
      (Sys.argv.(9), 22000, "says \"140 F\""); (Sys.argv.(10), 9000, "sends 40 0c 0c 04 84") ]
  in
  let failures = ref 0 in
  let failed name text =
    incr failures;
    Printf.printf "app_differential: %s: %s\n%!" name text
  in
  let total = { runs = 0; events = 0; said = [] } in
  let written =
    App_programs.written @ App_programs.timed @ App_programs.timers
    @ App_programs.origins @ App_programs.restarts @ App_programs.spawns
    @ App_programs.replies @ (App_programs.drawing :: speaking) @ App_programs.kinds @ App_programs.lent
    @ App_programs.of_note (read_file note)
    @ App_programs.of_walkthrough (read_file walkthrough)
    @ List.concat_map of_directory directories
  in
  List.iter
    (fun (program : App_programs.t) ->
      let tally = { runs = 0; events = 0; said = [] } in
      try
        run_program ~runners ~work_dir ~builds tally program;
        if reads_the_clock program then
          run_program ~runs:paced_runs ~runners ~work_dir ~builds:orders_of_blocks tally program;
        List.iter
          (fun part -> if not (says tally part) then fail "no run says %s" part)
          program.shows;
        total.runs <- total.runs + tally.runs;
        total.events <- total.events + tally.events
      with Failed text -> failed program.name text)
    written;
  List.iter
    (fun (program : App_programs.t) ->
      try
        let tally = { runs = 0; events = 0; said = [] } in
        run_program ~runs:every_grant ~runners ~work_dir ~builds:[ List.hd builds ] tally program
      with Failed text -> failed (program.name ^ " under every grant") text)
    [ App_programs.ping_pong; App_programs.answers_of_two; App_programs.copied_line ];
  (try costs_that_are_stated ~runners ~work_dir with Failed text -> failed "costs" text);
  (try pictures_are_cheap ~runners ~work_dir with Failed text -> failed "pictures" text);
  (try frames_are_cheap ~runners ~work_dir with Failed text -> failed "frames" text);
  (try screens_keep_two_words ~runners ~work_dir with Failed text -> failed "screens" text);
  (try sounds_are_read_in_place ~runners ~work_dir with Failed text -> failed "sounds" text);
  (try restarts_are_counted ~runners ~work_dir with Failed text -> failed "counts" text);
  (try values_are_kept ~runners ~work_dir (read_file Sys.argv.(11)) Sys.argv.(12) with Failed text -> failed "kept values" text);
  (try
     texts_are_said ~runners ~work_dir;
     text_faults_are_caught ~runners ~work_dir
   with Failed text -> failed "texts" text);
  let stopped = { runs = 0; events = 0; said = [] } in
  List.iter
    (fun (program : App_programs.t) ->
      try run_program ~runs:stopped_runs ~runners ~work_dir ~builds:[ List.hd builds ] stopped program
      with Failed text -> failed (program.name ^ ", stopped") text)
    (App_programs.restarts @ App_programs.spawns);
  if not (says stopped stopped_in_the_wait) then failed "stopped runs" "none stops an app that waits";
  List.iter
    (fun (directory, stop, act) ->
      try
        let tally = { runs = 0; events = 0; said = [] } in
        List.iter
          (run_program ~runs:(asking_runs ~stop) ~runners ~work_dir ~builds tally)
          (of_directory directory);
        if not (says tally act) then fail "no run %s" act
      with Failed text -> failed directory text)
    asking;
  let state = Random.State.make [| seed |] in
  let built = ref 0 and refused = ref 0 and exchanging = ref 0 in
  for number = 1 to generated_programs do
    let program = App_gen.generate state (Printf.sprintf "generated %d" number) in
    let tally = { runs = 0; events = 0; said = [] } in
    try
      match build Driver.chosen program with
      | Not_built text when past_bound text -> incr refused
      | Not_built text -> fail "not built: %s" text
      | Image _ ->
          run_program ~runners ~work_dir ~builds:[ List.hd builds ] tally program;
          incr built;
          if says tally "receives" then incr exchanging;
          total.runs <- total.runs + tally.runs;
          total.events <- total.events + tally.events
    with Failed text -> failed (program.name ^ "\n" ^ program.text) text
  done;
  if !exchanging < least_exchanging then
    failed "generated programs"
      (Printf.sprintf "%d of %d exchange a message" !exchanging generated_programs);
  List.iter
    (fun seed ->
      match caught ~runners ~work_dir seed written with
      | Some what -> Printf.printf "app_differential: seed %s caught by %s\n%!" seed what
      | None -> failed ("seed " ^ seed) "not caught"
      | exception Failed text -> failed ("seed " ^ seed) text)
    seeds;
  Printf.printf
    "app_differential: %d written programs; %d generated, of which %d exchange a message, and %d \
     past a bound; %d runs, %d acts compared\n"
    (List.length written) !built !exchanging !refused total.runs total.events;
  exit (if !failures = 0 then 0 else 1)
