(* App_run: the processes of an app under a schedule; app_run.mli states the
   contract.

   [step] is the one transition: a state and a choice give the event and the
   state after it, or why there is none.  [run] and [compare] are the two loops
   over it, one along a schedule and one along a record.  A state is a value,
   but for the evaluations that wait in it, each of which goes on once or is
   abandoned, so both start from [first], go forward only, and abandon what
   still waits in their last state.

   Read next: Eval (one process), Message_codec (the bytes in a mailbox). *)

module Slots = Map.Make (Int)

type process_class = {
  name : string;
  entry : Process_entry.t;
  start : int;
  slots : int;
  registrations : int;
  restarts : Restart_rule.stated option;
}

(* Whom a process slot is for: what its processes are handed, each at the start of
   the app or whenever a program spawns one with an argument of the type. *)
type handed = At_the_start of Eval.argument | By_a_spawn of Types.t

type seat = { of_class : process_class; starts_as : Eval.start; handed : handed }

type t = {
  outcome : Eval.outcome;
  codec : Message_codec.t;
  seats : seat list;  (** the process slots, by their numbers from 0 *)
  services : (string * int) list;  (** the slot of each service *)
  stride : int;
      (** the numbers that one process slot has in the word of a reply address:
          the registration slots of the class with the most, or 1 *)
  message_limit : int;
  tick_hz : int;
  step_bound : int;
}

let messages_of { name; entry; _ } =
  match entry.form with
  | Process { message; devices = _; argument = _ } -> message
  | Spawned_process { message; argument = _ } -> Some message
  | Unit_function -> None
  | Curried | Other_type -> invalid_arg ("App_run.app: no process starts at the entry of class " ^ name)

let handed_of { name; entry; start; _ } =
  match entry.form with
  | _ when start = 0 -> By_a_spawn (Process_entry.argument entry)
  | Process { devices = _ :: _ as devices; message = _; argument = _ } ->
      At_the_start (Devices (List.length devices))
  | Process { devices = []; _ } | Unit_function -> At_the_start Unit
  | Spawned_process _ | Curried | Other_type ->
      invalid_arg ("App_run.app: no process starts with the app at the entry of class " ^ name)

(* The first process of a slot. *)
let first_in slot : Value.address = { slot; generation = 0 }

(* The classes in the order of their slots: the started ones, then the spawned
   ones, each in the order of the manifest. *)
let in_slot_order classes =
  let check process_class =
    if process_class.start > 0 && process_class.start <> process_class.slots then
      invalid_arg
        ("App_run.app: another count of slots than of processes for class "
       ^ process_class.name)
  in
  List.iter check classes;
  let started, spawned = List.partition (fun { start; _ } -> start > 0) classes in
  started @ spawned

let app program classes ~number ~message_limit ~tick_hz ~chance ~step_bound =
  let outcome = Eval.program ~step_bound program in
  let ordered = in_slot_order classes in
  let services_of slot { name; start; slots; _ } =
    (slot + slots, if start = 1 then Some (name, slot) else None)
  in
  let services = List.filter_map Fun.id (snd (List.fold_left_map services_of 0 ordered)) in
  let codec = Message_codec.of_program program ~services:(List.map fst services) in
  let seats_of of_class =
    let starts_as : Eval.start =
      { app = number;
        codec;
        entry = of_class.entry.var;
        messages = messages_of of_class;
        chance }
    in
    List.init of_class.slots (fun _ -> { of_class; starts_as; handed = handed_of of_class })
  in
  let seats = List.concat_map seats_of ordered in
  let stride =
    List.fold_left
      (fun most ({ registrations; _ } : process_class) -> max most registrations)
      1 classes
  in
  match outcome.stopped with
  | Some stopped -> Error stopped
  | None ->
      Ok
        { outcome; codec; seats; services; stride; message_limit; tick_hz; step_bound }

(* ---- Acts ---- *)

type destination = Eval_types.destination
type sent = Delivered of string | Refused of Eval_types.refusal

type spawned =
  | Began_with of { process : Value.address; bytes : string }
  | Began_none of Eval_types.spawn_refusal

type act =
  | Sent of { destination : destination; sent : sent }
  | Received of string
  | Received_from_timer of { token : Mailbox.token; missed : int64; bytes : string }
  | Expected of { target : Value.reply_address; token : Mailbox.token }
  | Replied of { target : Value.reply_address; sent : sent }
  | Received_answer of { token : Mailbox.token; bytes : string }
  | Received_signal of { token : Mailbox.token; bytes : string }
  | Gave_up
  | Removed_marker
  | Made_instant of Logical_time.ticks
  | Slept
  | Called of { device : int; operation : int; arguments : Exact.t list; answers : Exact.t list }
  | Opened of {
      device : int;
      operation : int;
      arguments : Exact.t list;
      opening : Eval_types.opening;
    }
  | Closed of { device : int; operation : int; commit : Eval_types.commit }
  | Registered of { token : Mailbox.token; due : Logical_time.ticks }
  | Watched of { device : int; token : Mailbox.token }
  | Took_slot of int
  | Spawned of { class_name : string; spawned : spawned }
  | Monitored of { watched : Value.address; token : Mailbox.token }
  | Received_end of { token : Mailbox.token; ended : Isa.end_kind; bytes : string }
  | Canceled of Mailbox.token
  | Said of { text : string; cut : bool }
      (** a line, with the text that a host is shown and whether the program's
          was longer *)
  | Looked_up of { class_name : string; found : Value.address option }
  | Returned
  | Faulted of Eval_types.fault

type event =
  | Acted of { process : Value.address; act : act }
  | Observed of Logical_time.ticks
  | Fired of { process : Value.address; token : Mailbox.token; count : int64 }
  | Signaled of { process : Value.address; device : int; token : Mailbox.token }
  | Started of Value.address
  | Told of { process : Value.address; token : Mailbox.token; ended : Isa.end_kind }
  | Cleaned of {
      process : Value.address;
      discarded : int;
      begins_at : Logical_time.ticks option;
    }
  | Began of Value.address
  | Halted of Value.address
  | Restarted of { due : Logical_time.ticks; processes : Value.address list }
  | Stopped_by_host

type supplied =
  | Nothing
  | Answers of Exact.t list
  | Lends of string
  | Lends_room of int
  | Mailbox_full
  | Resource_fault of Eval_types.fault

type choice =
  | Turn of { process : Value.address; supplied : supplied }
  | Observe of Logical_time.ticks
  | Fire of { process : Value.address; token : Mailbox.token }
  | Signal of { process : Value.address; device : int }
  | Start of Value.address
  | Tell of { process : Value.address; token : Mailbox.token }
  | Clean of Value.address
  | Begin of Value.address
  | Halt of Value.address
  | Restart
  | Stop

type misfit =
  | No_process
  | Waits
  | Not_a_send
  | Not_a_resource_fault
  | Not_due
  | Not_watched
  | Not_a_call
  | Already_lent
  | Not_an_opening
  | Not_a_reading
  | Not_started
  | App_halted
  | Not_owed

(* Whether a process ends with the fault for want of something the evaluator
   has without limit, or by the clock: never by what the program computes. *)
let is_resource_fault : Eval_types.fault -> bool = function
  | Region_limit | Heap_limit | Stack_limit | Loan_expired | Quota -> true
  | Overflow | Divide_by_zero | Bounds | Object_too_large | Unreachable | Bad_message -> false

(* ---- The state between two acts ---- *)

(* Since when a process has been alive, for the restarts of its slot. *)
type life =
  | Uncounted  (** its class restarts nothing, and no program spawned it *)
  | To_start
      (** its [Started] is to come; until then the argument of a spawned one is the
          first message of its mailbox *)
  | Since of Logical_time.ticks

type live = {
  address : Value.address;
  messages : Types.t option;
  next : Eval.process;
  mailbox : Mailbox.t;
  lent : int list;  (** the devices of its open scopes, the innermost first *)
  taken : int option;  (** the slot whose cleanup its pending spawn waits for *)
  life : life;
}

(* What a process slot holds. *)
type tenant =
  | Lives of live
  | Cleaning of {
      last : Value.address;
      ended : Isa.end_kind option;
      left : Mailbox.t;
      wait : Logical_time.ticks option;
    }
      (** the process that ended, how, but for a halt, what its mailbox holds, and the
          wait of the slot's own restart that its end decided *)
  | Empty of { next : Value.address; mailbox : Mailbox.t; begins_at : Logical_time.ticks option }
      (** the next process has this address and mailbox, and begins at that time where
          the slot waits to restart *)

type slot = { seat : seat; restarts : Restart_rule.t option; tenant : tenant }

type app_state =
  | Runs
  | Halted_for_good
  | Restarting of { wait : Logical_time.ticks; due : Logical_time.ticks option }
      (** it has halted and starts again at [due], [wait] after the cleanup that left
          every slot empty; none before that one *)

(* The clock as last observed, the state of the app and its slots. *)
type state = { clock : Logical_time.ticks; app : app_state; tenants : slot Slots.t }

(* The slot with a live process at [address], handed [argument]. *)
let begun t slot mailbox address argument =
  let { starts_as; handed; _ } = slot.seat in
  let next = Eval.process t.outcome ~step_bound:t.step_bound starts_as address argument in
  let life =
    match (handed, slot.restarts) with
    | At_the_start _, None -> Uncounted
    | At_the_start _, Some _ | By_a_spawn _, _ -> To_start
  in
  let live =
    { address; messages = starts_as.messages; next; mailbox; lent = []; taken = None; life }
  in
  { slot with tenant = Lives live }

(* The slot, empty before, once the app has started. *)
let started t slot next mailbox =
  match slot.seat.handed with
  | At_the_start argument -> begun t slot mailbox next argument
  | By_a_spawn _ -> { slot with tenant = Empty { next; mailbox; begins_at = None } }

let first t =
  let slot_of number seat =
    let { registrations; restarts; _ } : process_class = seat.of_class in
    let restarts = Option.map (Restart_rule.make ~hz:t.tick_hz) restarts in
    let next = first_in number and mailbox = Mailbox.empty ~registrations in
    let empty = { seat; restarts; tenant = Empty { next; mailbox; begins_at = None } } in
    (number, started t empty next mailbox)
  in
  { clock = 0L; app = Runs; tenants = Slots.of_list (List.mapi slot_of t.seats) }

let live_in = function
  | { tenant = Lives live; _ } -> Some live
  | { tenant = Cleaning _ | Empty _; _ } -> None

let live_in_slot state slot = Option.bind (Slots.find_opt slot state.tenants) live_in

(* The live processes, in the order of their slots. *)
let lives state = List.filter_map (fun (_, slot) -> live_in slot) (Slots.bindings state.tenants)

let live_at state (address : Value.address) =
  match live_in_slot state address.slot with
  | Some live when live.address = address -> Some live
  | Some _ | None -> None

let live_of_service t state class_name =
  Option.bind (List.assoc_opt class_name t.services) (live_in_slot state)

let receiver t state : destination -> live option = function
  | To_process address -> live_at state address
  | To_service { class_name } -> live_of_service t state class_name

(* The deadline of a receive, which never comes where it has none. *)
let deadline_of = Option.value ~default:Logical_time.time_end

let is_cleaning state slot =
  match Slots.find_opt slot state.tenants with
  | Some { tenant = Cleaning _; _ } -> true
  | Some { tenant = Lives _ | Empty _; _ } | None -> false

let waits ({ clock; _ } as state) { next; mailbox; taken; _ } =
  match next with
  | Receives { deadline; _ } -> (
      match Mailbox.head mailbox with
      | Dead_marker _ | Item _ -> false
      | Empty -> clock < deadline_of deadline)
  | Sleeps_past { instant; _ } -> clock <= instant
  | Spawns _ -> Option.fold ~none:false ~some:(is_cleaning state) taken
  | Sends _ | Looks_up _ | Makes_instant _ | Calls_device _ | Opens_scope _ | Closes_scope _
  | Registers _ | Watches _ | Monitors _ | Expects _ | Replies _ | Cancels _ | Says _
  | Returned | Stopped _ ->
      false

let with_tenant state (address : Value.address) tenant =
  let change = Option.map (fun slot -> { slot with tenant }) in
  { state with tenants = Slots.update address.slot change state.tenants }

let with_live state live = with_tenant state live.address (Lives live)

let bytes_of t { messages; _ } message =
  match messages with
  | Some messages -> Message_codec.encode t.codec messages message
  | None -> Internal_error.unlocated "App_run: a message to a process without a mailbox"

(* The registration of [message] that [register] makes, or none where it ends its
   process: its message is above the limit, or no slot is free. *)
let registered t live message register =
  let bytes = bytes_of t live message in
  if String.length bytes <= t.message_limit then register bytes else None

(* The token of a timer and the mailbox behind it, if any, and when it is due. *)
let timer t state live ~microseconds ~repeats message =
  let period = Logical_time.period ~hz:t.tick_hz microseconds in
  let due = Logical_time.after state.clock period in
  let period = if repeats then Some period else None in
  (registered t live message (Mailbox.register live.mailbox ~due ~period), due)

(* The token of a watch and the mailbox behind it, if any. *)
let watching t live ~device message = registered t live message (Mailbox.watch live.mailbox ~device)

(* The token of a monitor and the mailbox behind it, if any.  A process that does
   not live, whatever its address, has ended already. *)
let monitoring t state live ~watched message =
  let ended : Isa.end_kind option =
    match live_at state watched with
    | Some _ -> None
    | None -> Some End_kind_already_ended
  in
  registered t live message (Mailbox.monitor live.mailbox ~watched ~ended)

(* What a send comes to, its reasons for a refusal looked for in the order of
   [Eval_types.refusal], with the bytes and the receiver of one that is
   delivered. *)
type delivery = To of { receiver : live; bytes : string } | Not_delivered of Eval_types.refusal

let delivery t state supplied destination message =
  match receiver t state destination with
  | None -> Not_delivered Closed
  | Some receiver ->
      let bytes = bytes_of t receiver message in
      if String.length bytes > t.message_limit then Not_delivered Too_large
      else if supplied = Mailbox_full then Not_delivered Full
      else To { receiver; bytes }

(* Gives up what a process still has to evaluate. *)
let abandon live =
  match live.next with
  | Sends { abandon; _ }
  | Receives { abandon; _ }
  | Looks_up { abandon; _ }
  | Makes_instant { abandon; _ }
  | Sleeps_past { abandon; _ }
  | Calls_device { abandon; _ }
  | Opens_scope { abandon; _ }
  | Closes_scope { abandon; _ }
  | Registers { abandon; _ }
  | Watches { abandon; _ }
  | Spawns { abandon; _ }
  | Monitors { abandon; _ }
  | Expects { abandon; _ }
  | Replies { abandon; _ }
  | Cancels { abandon; _ } | Says { abandon; _ } ->
      abandon ()
  | Returned | Stopped _ -> ()

let abandon_all state = List.iter abandon (lives state)

(* ---- One act ---- *)

type answer =
  | Happened of event * state
  | Misfits of misfit
  | Gives_no_act of Eval.stopped

let acted state live act = Happened (Acted { process = live.address; act }, with_live state live)

(* A halt cancels the restart that each slot has pending, so that no process begins
   by itself.  A stop of an app that has halted already goes through here too, and
   leaves the ends that the first halt still owes as they are. *)
let halted state app =
  let without_restart slot =
    match slot.tenant with
    | Empty empty -> { slot with tenant = Empty { empty with begins_at = None } }
    | Cleaning cleaning -> { slot with tenant = Cleaning { cleaning with wait = None } }
    | Lives _ -> slot
  in
  { state with app; tenants = Slots.map without_restart state.tenants }

(* How long a process has been alive, as far as its slot counts that. *)
let time_alive state live =
  match live.life with Since start -> Int64.sub state.clock start | Uncounted | To_start -> 0L

(* The state after an end, and after what the rule of the slot has follow it. *)
let after_end state live how ended =
  let slot = Slots.find live.address.slot state.tenants in
  let decision, restarts =
    match slot.restarts with
    | None -> (Restart_rule.Stays_ended, None)
    | Some rule ->
        let decision, rule = Restart_rule.ended rule how ~ran:(time_alive state live) in
        (decision, Some rule)
  in
  let cleaning wait =
    let tenant = Cleaning { last = live.address; ended = Some ended; left = live.mailbox; wait } in
    { state with tenants = Slots.add live.address.slot { slot with restarts; tenant } state.tenants }
  in
  match decision with
  | Stays_ended -> cleaning None
  | Restarts_after wait -> cleaning (Some wait)
  | App_restarts_after wait -> halted (cleaning None) (Restarting { wait; due = None })
  | Allowance_spent -> halted (cleaning None) Halted_for_good

let returned state live =
  Happened
    ( Acted { process = live.address; act = Returned },
      after_end state live By_return End_kind_returned )

(* A fault and the end by it have one number. *)
let end_kind_of_fault fault =
  match Isa.end_kind_of_number (Isa.fault_info fault).number with
  | Some kind -> kind
  | None -> Internal_error.unlocated "App_run: a fault that ends no process"

let faulted state live fault =
  Happened
    ( Acted { process = live.address; act = Faulted fault },
      after_end state live By_fault (end_kind_of_fault fault) )

let send t state supplied live destination message resume =
  match delivery t state supplied destination message with
  | Not_delivered refusal ->
      let next = resume (Error refusal) in
      acted state { live with next } (Sent { destination; sent = Refused refusal })
  | To { receiver; bytes } ->
      let receiver = { receiver with mailbox = Mailbox.send receiver.mailbox bytes } in
      let state = with_live state receiver in
      (* The sender may be the receiver, whose mailbox has just changed. *)
      let sender = Option.value ~default:live (live_at state live.address) in
      acted state { sender with next = resume (Ok ()) } (Sent { destination; sent = Delivered bytes })

(* A receive that meets a dead marker removes it and is still to be done, so
   the process can act again.  Whether that comes before or after an arrival
   decides where a later timer of that slot stands. *)
let receive state live deadline closes resume =
  let took mailbox item act = acted state { live with mailbox; next = resume (Some item) } act in
  let head = Mailbox.head live.mailbox in
  match head with
  | Dead_marker mailbox -> acted state { live with mailbox } Removed_marker
  | Empty | Item _ -> (
      let has_record = head <> Empty in
      let does =
        Logical_time.receive_by ~has_record ~clock:state.clock ~deadline:(deadline_of deadline)
      in
      match (does, head) with
      | Takes, Item ((Message bytes as item), mailbox) -> took mailbox item (Received bytes)
      | Takes, Item ((Firing { token; missed; bytes } as item), mailbox) ->
          took mailbox item (Received_from_timer { token; missed; bytes })
      | Takes, Item ((Answer { token; bytes } as item), mailbox) ->
          took mailbox item (Received_answer { token; bytes })
      | Takes, Item ((Signal { token; bytes } as item), mailbox) ->
          took mailbox item (Received_signal { token; bytes })
      | Takes, Item ((End { token; ended; bytes } as item), mailbox) ->
          took mailbox item (Received_end { token; ended; bytes })
      | Waits, _ -> Misfits Waits
      | Times_out, _ ->
          let mailbox = Option.fold ~none:live.mailbox ~some:(Mailbox.close live.mailbox) closes in
          acted state { live with mailbox; next = resume None } Gave_up
      | Takes, (Empty | Dead_marker _) ->
          Internal_error.unlocated "App_run: a receive that takes no item")

let make_instant t state live microseconds resume =
  let instant = Logical_time.(after state.clock (ticks ~hz:t.tick_hz microseconds)) in
  acted state { live with next = resume instant } (Made_instant instant)

(* No arrival ends a sleep: it stays in the mailbox. *)
let sleep state live instant resume =
  if state.clock <= instant then Misfits Waits
  else acted state { live with next = resume () } Slept

let look_up t state live class_name resume =
  let found = Option.map (fun live -> live.address) (live_of_service t state class_name) in
  acted state { live with next = resume found } (Looked_up { class_name; found })

let call state live device (call : Device_kind.call) arguments resume supplied =
  let parts = List.length (Device_kind.answers call.called) in
  let answers = Option.value supplied ~default:(List.init parts (fun _ -> Exact.zero)) in
  if List.length answers <> parts then Misfits Not_a_call
  else
    acted state
      { live with next = resume answers }
      (Called { device; operation = call.number; arguments; answers })

(* What the driver answers where an operation of this form opens its scope. *)
let opening_of ({ called; _ } : Device_kind.call) supplied : (Eval_types.opening, misfit) result =
  match (supplied, called.form) with
  | Nothing, (Take | Take_prefix) -> Ok (Lent (Bytes ""))
  | Nothing, Fill -> Ok (Lent (Room 0))
  | Lends bytes, (Take | Take_prefix) -> Ok (Lent (Bytes bytes))
  | Lends_room capacity, Fill when capacity >= 0 -> Ok (Lent (Room capacity))
  | (Lends _ | Lends_room _), _ -> Error Not_an_opening
  | Answers (status :: _ as answers), (Take | Take_prefix | Fill)
    when List.compare_lengths answers (Device_kind.answers called) = 0
         && not (Exact.equal status Exact.zero) ->
      Ok (Declined answers)
  | Answers _, _ -> Error Not_a_call
  | Mailbox_full, _ -> Error Not_a_send
  | Resource_fault _, _ -> Error Not_a_resource_fault
  | Nothing, Call -> Internal_error.unlocated "App_run: a call that opens a scope"

let open_scope state live device (call : Device_kind.call) arguments resume supplied =
  let opened opening lent =
    acted state
      { live with lent; next = resume opening }
      (Opened { device; operation = call.number; arguments; opening })
  in
  match opening_of call supplied with
  | Error misfit -> Misfits misfit
  | Ok (Declined _ as opening) -> opened opening live.lent
  | Ok (Lent _) when List.mem device live.lent -> Misfits Already_lent
  | Ok (Lent _ as opening) -> opened opening (device :: live.lent)

let close_scope state live device (call : Device_kind.call) commit resume =
  let lent = List.tl live.lent in
  acted state
    { live with lent; next = resume () }
    (Closed { device; operation = call.number; commit })

(* An evaluation that stopped has no act, whatever is supplied; a fault is one,
   to which nothing is. *)
let stop state supplied live (stopped : Eval.stopped) =
  match (stopped.stop, supplied) with
  | Fault fault, Nothing -> faulted state live fault
  | Fault _, Mailbox_full -> Misfits Not_a_send
  | Fault _, Answers _ -> Misfits Not_a_call
  | Fault _, (Lends _ | Lends_room _) -> Misfits Not_an_opening
  | Fault _, Resource_fault _ -> Misfits Not_a_resource_fault
  | (Unsupported _ | Too_deep | Region_ended _ | Region_stored _ | Step_bound _), _ ->
      Gives_no_act stopped

let cut_short state live fault =
  abandon live;
  faulted state live fault

(* The act of a registration, or the end of its process where it is none. *)
let enroll state live resume registered act =
  match registered with
  | Some (token, mailbox) -> acted state { live with mailbox; next = resume token } (act token)
  | None -> cut_short state live Quota

let register t state live ~microseconds ~repeats message resume =
  let registered, due = timer t state live ~microseconds ~repeats message in
  enroll state live resume registered (fun token -> Registered { token; due })

let watch t state live ~device message resume =
  enroll state live resume (watching t live ~device message) (fun token -> Watched { device; token })

let monitor t state live ~watched message resume =
  enroll state live resume (monitoring t state live ~watched message) (fun token ->
      Monitored { watched; token })

(* The slots of the class that starts at [entry], by number, with the type of what
   its processes are handed. *)
let spawned_class state entry =
  let is_of_class (number, slot) =
    match slot.seat.handed with
    | By_a_spawn ty when Value_var.equal slot.seat.starts_as.entry entry -> Some (number, slot, ty)
    | By_a_spawn _ | At_the_start _ -> None
  in
  match List.filter_map is_of_class (Slots.bindings state.tenants) with
  | (_, { seat = { of_class; _ }; _ }, ty) :: _ as found ->
      (of_class.name, ty, List.map (fun (number, slot, _) -> (number, slot)) found)
  | [] -> Internal_error.unlocated "App_run: a spawn of a function that no class starts at"

(* The spawn's slot: the one that it took before, or else the lowest that holds no
   live process and that no pending spawn has taken. *)
let slot_to_spawn_in state live slots =
  match live.taken with
  | Some taken -> Some taken
  | None ->
      let taken = List.filter_map (fun live -> live.taken) (lives state) in
      let is_free (number, slot) =
        Option.is_none (live_in slot) && not (List.mem number taken)
      in
      Option.map fst (List.find_opt is_free slots)

let spawn t state live entry argument resume =
  let class_name, ty, slots = spawned_class state entry in
  let bytes = Message_codec.encode t.codec ty argument in
  let answered state answer spawned =
    acted state
      { live with taken = None; next = resume answer }
      (Spawned { class_name; spawned })
  in
  let refused refusal = answered state (Error refusal) (Began_none refusal) in
  if String.length bytes > t.message_limit then refused Argument_too_large
  else
    match slot_to_spawn_in state live slots with
    | None -> refused No_slot
    | Some number -> (
        let slot = List.assoc number slots in
        match slot.tenant with
        | Cleaning _ when live.taken <> None -> Misfits Waits
        | Cleaning _ -> acted state { live with taken = Some number } (Took_slot number)
        | Empty { next; mailbox; begins_at = _ } ->
            let slot = begun t slot (Mailbox.send mailbox bytes) next (Encoded { ty; bytes }) in
            let state = { state with tenants = Slots.add number slot state.tenants } in
            answered state (Ok next) (Began_with { process = next; bytes })
        | Lives _ -> Internal_error.unlocated "App_run: a spawn into a slot in use")

let expect t state live resume =
  match Mailbox.expect live.mailbox with
  | Some ({ slot; serial }, token, mailbox) ->
      let target : Value.reply_address =
        { target = (live.address.slot * t.stride) + slot; serial }
      in
      acted state { live with mailbox; next = resume (token, target) } (Expected { target; token })
  | None -> cut_short state live Quota

(* [TooLarge] is decided before [Closed], so the type of the message comes from
   the class of the owner, which may have ended. *)
let reply t state live (address : Value.reply_address) message resume =
  let refused refusal =
    acted state
      { live with next = resume (Error refusal) }
      (Replied { target = address; sent = Refused refusal })
  in
  let slot = address.target / t.stride in
  let messages =
    match List.nth_opt t.seats slot with
    | Some { starts_as = { messages = Some messages; _ }; _ } -> messages
    | Some { starts_as = { messages = None; _ }; _ } | None ->
        Internal_error.unlocated "App_run: a reply address that no process made"
  in
  let bytes = Message_codec.encode t.codec messages message in
  if String.length bytes > t.message_limit then refused Too_large
  else
    let target : Mailbox.target =
      { slot = address.target mod t.stride; serial = address.serial }
    in
    let answered owner =
      Option.map
        (fun mailbox -> { owner with mailbox })
        (Mailbox.answer owner.mailbox target bytes)
    in
    match Option.bind (live_in_slot state slot) answered with
    | None -> refused Closed
    | Some owner ->
        let state = with_live state owner in
        (* The process may answer itself, whose mailbox has just changed. *)
        let replier = Option.value ~default:live (live_at state live.address) in
        acted state
          { replier with next = resume (Ok ()) }
          (Replied { target = address; sent = Delivered bytes })

(* The text as a host is shown it, up to the bound and never part of a character, and
   whether it was longer.  A string is whole characters, so that the search for where one
   begins ends within the text. *)
let shown text =
  let continues at = Char.code text.[at] land 0xC0 = 0x80 in
  let rec character_end at = if continues at then character_end (at - 1) else at in
  if String.length text <= Isa.text_shown_bytes then (text, false)
  else (String.sub text 0 (character_end Isa.text_shown_bytes), true)

let say state live text resume =
  let text, cut = shown text in
  acted state { live with next = resume () } (Said { text; cut })

let cancel state live token resume =
  let mailbox = Mailbox.cancel live.mailbox token in
  acted state { live with mailbox; next = resume () } (Canceled token)

(* Whether [Quota] cannot end the process at its next act: it is a registration, for
   which a slot is free, or an act that takes none and yet passes a message. *)
let has_its_registration t state live =
  match live.next with
  | Registers { microseconds; repeats; message; _ } ->
      Option.is_some (fst (timer t state live ~microseconds ~repeats message))
  | Watches { device; message; _ } -> Option.is_some (watching t live ~device message)
  | Monitors { watched; message; _ } ->
      Option.is_some (monitoring t state live ~watched message)
  | Expects _ -> Mailbox.has_free_slot live.mailbox
  | Replies _ | Spawns _ -> true
  | Sends _ | Receives _ | Looks_up _ | Makes_instant _ | Sleeps_past _
  | Calls_device _ | Opens_scope _ | Closes_scope _ | Cancels _ | Says _ | Returned | Stopped _ ->
      false

(* A process that ends here for a reason from outside.  That a registration
   finds no slot is no such reason: it follows from the program. *)
let end_from_outside t state live (fault : Eval_types.fault) =
  if fault = Quota && has_its_registration t state live then Misfits Not_a_resource_fault
  else cut_short state live fault

(* Whether a process has yet to take the argument that a spawn handed it, for which
   its heap can lack the room. *)
let takes_argument state { life; address; _ } =
  match (life, (Slots.find address.slot state.tenants).seat.handed) with
  | To_start, By_a_spawn _ -> true
  | (To_start | Uncounted | Since _), (By_a_spawn _ | At_the_start _) -> false

(* The process of this address, where it can be reached. *)
let reached state process =
  match live_at state process with
  | None -> Error No_process
  | Some _ when state.app <> Runs -> Error App_halted
  | Some live -> Ok live

let act t state process supplied =
  match reached state process with
  | Error misfit -> Misfits misfit
  | Ok live when supplied = Resource_fault Heap_limit && takes_argument state live ->
      cut_short state live Heap_limit
  | Ok { life = To_start; _ } -> Misfits Not_started
  | Ok ({ life = Uncounted | Since _; _ } as live) -> (
      match (supplied, live.next) with
      | Resource_fault fault, _ when is_resource_fault fault ->
          end_from_outside t state live fault
      | Resource_fault _, _ -> Misfits Not_a_resource_fault
      | _, Stopped stopped -> stop state supplied live stopped
      | (Nothing | Mailbox_full), Sends { destination; message; resume; abandon = _ } ->
          send t state supplied live destination message resume
      | ( Mailbox_full,
          ( Receives _ | Looks_up _ | Makes_instant _ | Sleeps_past _ | Calls_device _
          | Opens_scope _ | Closes_scope _ | Registers _ | Watches _ | Spawns _ | Monitors _
          | Expects _ | Replies _ | Cancels _ | Says _ | Returned ) ) ->
          Misfits Not_a_send
      | Nothing, Makes_instant { microseconds; resume; abandon = _ } ->
          make_instant t state live microseconds resume
      | Nothing, Sleeps_past { instant; resume; abandon = _ } -> sleep state live instant resume
      | Nothing, Calls_device { device; call = called; arguments; resume; abandon = _ } ->
          call state live device called arguments resume None
      | Answers answers, Calls_device { device; call = called; arguments; resume; abandon = _ } ->
          call state live device called arguments resume (Some answers)
      | ( (Nothing | Answers _ | Lends _ | Lends_room _),
          Opens_scope { device; call; arguments; resume; abandon = _ } ) ->
          open_scope state live device call arguments resume supplied
      | Answers _, _ -> Misfits Not_a_call
      | (Lends _ | Lends_room _), _ -> Misfits Not_an_opening
      | Nothing, Closes_scope { device; call; commit; resume; abandon = _ } ->
          close_scope state live device call commit resume
      | Nothing, Registers { microseconds; repeats; message; resume; abandon = _ } ->
          register t state live ~microseconds ~repeats message resume
      | Nothing, Watches { device; message; resume; abandon = _ } ->
          watch t state live ~device message resume
      | Nothing, Spawns { entry; argument; resume; abandon = _ } ->
          spawn t state live entry argument resume
      | Nothing, Monitors { watched; message; resume; abandon = _ } ->
          monitor t state live ~watched message resume
      | Nothing, Expects { resume; abandon = _ } -> expect t state live resume
      | Nothing, Replies { target; message; resume; abandon = _ } ->
          reply t state live target message resume
      | Nothing, Cancels { token; resume; abandon = _ } -> cancel state live token resume
      | Nothing, Says { text; resume; abandon = _ } -> say state live text resume
      | Nothing, Looks_up { class_name; resume; abandon = _ } ->
          look_up t state live class_name resume
      | Nothing, Receives { deadline; closes; resume; abandon = _ } ->
          receive state live deadline closes resume
      | Nothing, Returned -> returned state live)

(* A clock never goes back, and nothing runs once it is at its end. *)
let observe state clock =
  if clock < state.clock || clock >= Logical_time.time_end then Misfits Not_a_reading
  else Happened (Observed clock, { state with clock })

let fire state process token =
  match reached state process with
  | Error misfit -> Misfits misfit
  | Ok live -> (
      match Mailbox.serve live.mailbox ~clock:state.clock token with
      | None -> Misfits Not_due
      | Some (count, mailbox) ->
          Happened (Fired { process; token; count }, with_live state { live with mailbox }))

(* A signal of a device, which comes when its driver has it come. *)
let signal state process device =
  match reached state process with
  | Error misfit -> Misfits misfit
  | Ok live -> (
      match Mailbox.signal live.mailbox ~device with
      | None -> Misfits Not_watched
      | Some (token, mailbox) ->
          Happened (Signaled { process; device; token }, with_live state { live with mailbox }))

(* ---- What an end leaves to do ---- *)

let successor (address : Value.address) = { address with generation = address.generation + 1 }

let halt_process state live () =
  abandon live;
  let ended (slot : slot) =
    let halted = Restart_rule.halted ~ran:(time_alive state live) in
    { slot with
      restarts = Option.map halted slot.restarts;
      tenant = Cleaning { last = live.address; ended = None; left = live.mailbox; wait = None } }
  in
  let tenants = Slots.update live.address.slot (Option.map ended) state.tenants in
  Happened (Halted live.address, { state with tenants })

let run_first state live () =
  let mailbox =
    if not (takes_argument state live) then live.mailbox
    else
      match Mailbox.head live.mailbox with
      | Item (_, rest) -> rest
      | Dead_marker _ | Empty ->
          Internal_error.unlocated "App_run: a spawned process without its argument"
  in
  Happened (Started live.address, with_live state { live with mailbox; life = Since state.clock })

let tell state live token ended () =
  match Mailbox.tell live.mailbox token ended with
  | Some mailbox ->
      Happened (Told { process = live.address; token; ended }, with_live state { live with mailbox })
  | None -> Internal_error.unlocated "App_run: a monitor that waits and cannot be told"

(* The monitors that the cleanup of the process [last] has yet to tell of its end,
   each as a choice with what happens.  A halt leaves nobody who could be told. *)
let untold state last = function
  | None -> []
  | Some ended ->
      let of_watcher live =
        List.map
          (fun token -> (Tell { process = live.address; token }, tell state live token ended))
          (Mailbox.waiting_for live.mailbox last)
      in
      List.concat_map of_watcher (lives state)

(* The wait of an app that is to start again begins with the cleanup that leaves
   every slot empty. *)
let wait_when_empty state =
  let is_empty _ slot =
    match slot.tenant with Empty _ -> true | Lives _ | Cleaning _ -> false
  in
  match state.app with
  | Restarting { wait; due = None } when Slots.for_all is_empty state.tenants ->
      let due = Some (Logical_time.after state.clock wait) in
      { state with app = Restarting { wait; due } }
  | Restarting _ | Runs | Halted_for_good -> state

let clean state last left wait () =
  let begins_at = Option.map (Logical_time.after state.clock) wait in
  let tenant = Empty { next = successor last; mailbox = Mailbox.successor left; begins_at } in
  Happened
    ( Cleaned { process = last; discarded = Mailbox.undelivered left; begins_at },
      wait_when_empty (with_tenant state last tenant) )

let begin_next t state slot (next : Value.address) mailbox () =
  let slot = started t slot next mailbox in
  Happened (Began next, { state with tenants = Slots.add next.slot slot state.tenants })

(* One change: a process of each slot that has one from the start is live from it on,
   and none before. *)
let restart_app t state due () =
  let restarted slot =
    match slot.tenant with
    | Empty { next; mailbox; begins_at = _ } -> started t slot next mailbox
    | Lives _ | Cleaning _ ->
        Internal_error.unlocated "App_run: an app that starts with a slot in use"
  in
  let state = { state with app = Runs; tenants = Slots.map restarted state.tenants } in
  let processes = List.map (fun live -> live.address) (lives state) in
  Happened (Restarted { due; processes }, state)

(* The starts, tidings of an end, cleanups, beginnings, ends by a halt and restart
   of the app that can happen now, each with what happens.  A halt goes before all
   others, one process at a time in the order of the slots, whether or not a process
   has run. *)
let owed t state =
  let owed_by (slot : slot) =
    match slot.tenant with
    | Lives ({ life = To_start; address; _ } as live) ->
        [ (Start address, run_first state live) ]
    | Cleaning { last; ended; left; wait } -> (
        match untold state last ended with
        | [] -> [ (Clean last, clean state last left wait) ]
        | untold -> untold)
    | Empty { next; mailbox; begins_at = Some due } when due <= state.clock ->
        [ (Begin next, begin_next t state slot next mailbox) ]
    | Lives { life = Uncounted | Since _; _ } | Empty _ -> []
  in
  match (state.app, lives state) with
  | (Halted_for_good | Restarting _), live :: _ ->
      [ (Halt live.address, halt_process state live) ]
  | Restarting { due = Some due; _ }, [] when due <= state.clock ->
      [ (Restart, restart_app t state due) ]
  | (Runs | Halted_for_good | Restarting _), _ ->
      List.concat_map (fun (_, slot) -> owed_by slot) (Slots.bindings state.tenants)

let settle t state choice =
  match List.assoc_opt choice (owed t state) with
  | Some happens -> happens ()
  | None -> Misfits Not_owed

let step t state = function
  | Turn { process; supplied } -> act t state process supplied
  | Observe clock -> observe state clock
  | Fire { process; token } -> fire state process token
  | Signal { process; device } -> signal state process device
  | Stop -> Happened (Stopped_by_host, halted state Halted_for_good)
  | (Start _ | Tell _ | Clean _ | Begin _ | Halt _ | Restart) as choice -> settle t state choice

(* ---- A run under a schedule ---- *)

type timer = { owner : Value.address; token : Mailbox.token }

type ending =
  | Quiet of { waiting : Value.address list }
  | Sleeps of { waiting : Value.address list; wake : Logical_time.ticks }
  | Schedule_ended of { ready : Value.address list; due : timer list; owed : choice list }
  | Misfit of { choice : int; misfit : misfit }
  | Evaluation_stopped of { process : Value.address; stopped : Eval.stopped }

type run = { events : event list; ending : ending }

(* What an app can do with no later reading of the clock, or else when it can
   do something again. *)
type rest =
  | Can_act of { ready : Value.address list; due : timer list; owed : choice list }
  | Until of { waiting : Value.address list; wake : Logical_time.ticks }
  | For_ever of { waiting : Value.address list }

let earliest = function [] -> None | time :: times -> Some (List.fold_left min time times)

(* When a process that waits can go on by the clock alone. *)
let wakes live =
  let deadline =
    match live.next with
    | Receives { deadline = Some deadline; _ } when deadline < Logical_time.time_end ->
        Some deadline
    | Sleeps_past { instant; _ } when instant < Int64.pred Logical_time.time_end -> Some (Int64.succ instant)
    | Receives _ | Sends _ | Looks_up _ | Makes_instant _ | Sleeps_past _ | Calls_device _
    | Opens_scope _ | Closes_scope _ | Registers _ | Watches _ | Spawns _ | Monitors _
    | Expects _ | Replies _ | Cancels _ | Says _ | Returned | Stopped _ ->
        None
  in
  List.filter_map Fun.id [ deadline; Mailbox.first_due live.mailbox ]

(* When the waits before a restart are over: those of the slots, or the app's. *)
let waits_over { app; tenants; _ } =
  let of_slot (_, { tenant; _ }) =
    match tenant with Empty { begins_at; _ } -> begins_at | Lives _ | Cleaning _ -> None
  in
  let of_app = match app with Restarting { due; _ } -> due | Runs | Halted_for_good -> None in
  List.filter
    (fun due -> due < Logical_time.time_end)
    (Option.to_list of_app @ List.filter_map of_slot (Slots.bindings tenants))

let rest t state =
  let lives = if state.app = Runs then lives state else [] in
  let started = List.filter (fun live -> live.life <> To_start) lives in
  let waiting, ready = List.partition (waits state) started in
  let addresses = List.map (fun live -> live.address) in
  let due_of live =
    List.map
      (fun token -> { owner = live.address; token })
      (Mailbox.due live.mailbox ~clock:state.clock)
  in
  match (addresses ready, List.concat_map due_of lives, List.map fst (owed t state)) with
  | [], [], [] -> (
      let waiting = addresses waiting in
      match earliest (waits_over state @ List.concat_map wakes lives) with
      | Some wake -> Until { waiting; wake }
      | None -> For_ever { waiting })
  | ready, due, owed -> Can_act { ready; due; owed }

(* Whom a choice is about, for a stop of its evaluation. *)
let chosen = function
  | Turn { process; _ } | Fire { process; _ } | Signal { process; _ }
  | Tell { process; _ }
  | Start process | Clean process | Begin process | Halt process ->
      process
  | Observe _ | Restart | Stop ->
      Internal_error.unlocated "App_run: a choice of no process that evaluates"

let run t choices =
  let rec from state events number choices =
    let ending ending =
      abandon_all state;
      { events = List.rev events; ending }
    in
    match choices with
    | [] -> (
        match rest t state with
        | For_ever { waiting } -> ending (Quiet { waiting })
        | Until { waiting; wake } -> ending (Sleeps { waiting; wake })
        | Can_act { ready; due; owed } -> ending (Schedule_ended { ready; due; owed }))
    | choice :: rest -> (
        match step t state choice with
        | Happened (event, state) -> from state (event :: events) (number + 1) rest
        | Misfits misfit -> ending (Misfit { choice = number; misfit })
        | Gives_no_act stopped ->
            ending (Evaluation_stopped { process = chosen choice; stopped }))
  in
  from (first t) [] 0 choices

(* ---- A recorded run compared ---- *)

type recording = { events : event list; whole : bool }

type evaluated =
  | Has of event
  | Cannot_act of misfit
  | Stops of Eval.stopped
  | Timer_due of timer
  | Wakes_at of Logical_time.ticks
  | Owes of choice

type verdict =
  | Agrees
  | Agrees_as_prefix
  | Differs of { event : int; recorded : event option; evaluated : evaluated }
  | Undecided of { event : int; process : Value.address; stopped : Eval.stopped }

(* What the outside answered at a recorded act. *)
let supplied_at : act -> supplied = function
  | Sent { sent = Refused Full; _ } -> Mailbox_full
  | Called { answers; _ } | Opened { opening = Declined answers; _ } -> Answers answers
  | Opened { opening = Lent (Bytes bytes); _ } -> Lends bytes
  | Opened { opening = Lent (Room capacity); _ } -> Lends_room capacity
  | Faulted fault when is_resource_fault fault -> Resource_fault fault
  | Sent { sent = Refused (Closed | Too_large) | Delivered _; _ }
  | Expected _ | Replied _ | Received_answer _ | Received_signal _ | Watched _
  | Took_slot _ | Spawned _ | Monitored _ | Received_end _
  | Received _ | Received_from_timer _ | Gave_up | Removed_marker | Made_instant _
  | Slept | Registered _ | Canceled _ | Said _
  | Looked_up _ | Closed _ | Returned | Faulted _ ->
      Nothing

(* The choice that a recorded event answers. *)
let choice_of = function
  | Acted { process; act } -> Turn { process; supplied = supplied_at act }
  | Observed clock -> Observe clock
  | Fired { process; token; _ } -> Fire { process; token }
  | Signaled { process; device; _ } -> Signal { process; device }
  | Started process -> Start process
  | Told { process; token; _ } -> Tell { process; token }
  | Cleaned { process; _ } -> Clean process
  | Began process -> Begin process
  | Halted process -> Halt process
  | Restarted _ -> Restart
  | Stopped_by_host -> Stop

let registers live =
  match live.next with
  | Registers _ | Watches _ | Monitors _ | Expects _ -> true
  | Spawns _ | Sends _ | Receives _ | Replies _ | Looks_up _ | Makes_instant _
  | Sleeps_past _ | Calls_device _
  | Opens_scope _ | Closes_scope _ | Cancels _ | Says _ | Returned | Stopped _ ->
      false

(* Whether the recorded event ends a process for a reason that the evaluator
   cannot see.  It sees whether a registration is allowed. *)
let ends_early state = function
  | Observed _ | Fired _ | Signaled _ | Started _ | Told _ | Cleaned _ | Began _
  | Halted _ | Restarted _ | Stopped_by_host ->
      false
  | Acted { process; act } -> (
      match supplied_at act with
      | Nothing | Answers _ | Lends _ | Lends_room _ | Mailbox_full -> false
      | Resource_fault fault ->
          not (fault = Quota && Option.fold ~none:false ~some:registers (live_at state process)))

(* Whether a stop is the evaluator's own, which says nothing of the program; a
   value that outlives its region does. *)
let says_nothing (stopped : Eval.stopped) =
  match stopped.stop with
  | Unsupported _ | Too_deep | Step_bound _ -> true
  | Region_ended _ | Region_stored _ | Fault _ -> false

let judged_stop event recorded process stopped =
  if says_nothing stopped then Undecided { event; process; stopped }
  else Differs { event; recorded; evaluated = Stops stopped }

(* What the first of the processes [ready] to give an act does, where the record
   says that nothing happens again; [undecided] is the verdict where none gives
   one, that of the first which did not. *)
let rec not_quiet t state number undecided ready =
  match ready with
  | [] -> (undecided, state)
  | process :: rest -> (
      let differs evaluated =
        (Some (Differs { event = number; recorded = None; evaluated }), state)
      in
      match act t state process Nothing with
      | Happened (event, state) ->
          (Some (Differs { event = number; recorded = None; evaluated = Has event }), state)
      | Misfits misfit -> differs (Cannot_act misfit)
      | Gives_no_act stopped when says_nothing stopped ->
          let first = Undecided { event = number; process; stopped } in
          not_quiet t state number (Some (Option.value ~default:first undecided)) rest
      | Gives_no_act stopped -> differs (Stops stopped))

(* The verdict on a record that ends at [state], after [number] events that
   agree: an app that was quiet has nothing that can still happen.  [cut] says
   that a process ended for a reason the evaluator cannot see. *)
let at_end t state number ~cut ~whole =
  let agrees = if whole && not cut then Agrees else Agrees_as_prefix in
  let differs evaluated = Differs { event = number; recorded = None; evaluated } in
  if not whole then (agrees, state)
  else
    match rest t state with
    | For_ever _ -> (agrees, state)
    | Until { wake; _ } -> (differs (Wakes_at wake), state)
    | Can_act { due = timer :: _; _ } -> (differs (Timer_due timer), state)
    | Can_act { owed = choice :: _; _ } -> (differs (Owes choice), state)
    | Can_act { ready; due = []; owed = [] } ->
        let verdict, state = not_quiet t state number None ready in
        (Option.value ~default:agrees verdict, state)

(* The verdict on the recorded events from [number] on, and the last state. *)
let rec compared t state number ~cut ~whole events =
  match events with
  | [] -> at_end t state number ~cut ~whole
  | recorded :: rest -> (
      let differs evaluated =
        Differs { event = number; recorded = Some recorded; evaluated }
      in
      let cut = cut || ends_early state recorded in
      let without_supply = function
        | Turn { process; supplied = _ } -> Turn { process; supplied = Nothing }
        | ( Observe _ | Fire _ | Signal _ | Start _ | Tell _ | Clean _ | Begin _ | Halt _
          | Restart | Stop ) as choice ->
            choice
      in
      let rec against choice =
        match step t state choice with
        | Happened (event, state) when event = recorded ->
            compared t state (number + 1) ~cut ~whole rest
        | Happened (event, state) -> (differs (Has event), state)
        (* The record has a send into a full mailbox where the evaluator has
           another act: the difference is that act. *)
        | Misfits Not_a_send -> against (without_supply choice)
        | Misfits
            ((No_process | Waits | Not_a_resource_fault | Not_due | Not_watched | Not_a_reading
            | Not_a_call | Already_lent | Not_an_opening | Not_started | App_halted
            | Not_owed) as misfit) ->
            (differs (Cannot_act misfit), state)
        | Gives_no_act stopped ->
            (judged_stop number (Some recorded) (chosen choice) stopped, state)
      in
      against (choice_of recorded))

let compare t { events; whole } =
  let verdict, state = compared t (first t) 0 ~cut:false ~whole events in
  abandon_all state;
  verdict

(* ---- Text ---- *)

let address_text address = Value_text.describe (Process (Address address))

let destination_text : destination -> string = function
  | To_process address -> address_text address
  | To_service { class_name } -> (
      (* A recorded name is any bytes. *)
      match Source_text.of_utf_8 class_name with
      | Some name ->
          Value_text.describe (Process (Class { class_name = Source_text.escaped name }))
      | None -> "a service whose name is no text")

let bytes_text bytes =
  if bytes = "" then "no bytes"
  else
    String.concat " "
      (List.map
         (fun byte -> Printf.sprintf "%02x" (Char.code byte))
         (List.of_seq (String.to_seq bytes)))

let target_text address = Value_text.describe (Process (Reply_target address))

let parts_text parts = String.concat " " (List.map Exact.to_string parts)

let opening_text : Eval_types.opening -> string = function
  | Lent (Bytes bytes) -> "is lent " ^ bytes_text bytes
  | Lent (Room capacity) -> Printf.sprintf "is lent room for %d bytes" capacity
  | Declined parts -> Printf.sprintf "is declined (%s)" (parts_text parts)

let commit_text : Eval_types.commit -> string = function
  | Took_whole -> "takes it whole"
  | Took_prefix count -> Printf.sprintf "takes %d bytes" count
  | Sent_bytes bytes -> "sends " ^ bytes_text bytes
  | Sent_nothing -> "sends nothing"

let end_text ended = Types.spelled (Isa.end_kind_info ended).name

let act_text = function
  | Sent { destination; sent = Delivered bytes } ->
      Printf.sprintf "sends %s to %s" (bytes_text bytes) (destination_text destination)
  | Sent { destination; sent = Refused refusal } ->
      Printf.sprintf "is refused a send to %s: %s" (destination_text destination)
        (Eval.refusal_name refusal)
  | Received bytes -> "receives " ^ bytes_text bytes
  | Received_from_timer { token; missed; bytes } ->
      Printf.sprintf "receives %s from timer %d, %Ld missed" (bytes_text bytes) token missed
  | Expected { target; token } ->
      Printf.sprintf "opens %s with token %d" (target_text target) token
  | Replied { target; sent = Delivered bytes } ->
      Printf.sprintf "answers %s with %s" (target_text target) (bytes_text bytes)
  | Replied { target; sent = Refused refusal } ->
      Printf.sprintf "is refused an answer to %s: %s" (target_text target)
        (Eval.refusal_name refusal)
  | Received_answer { token; bytes } ->
      Printf.sprintf "receives %s as the answer of token %d" (bytes_text bytes) token
  | Received_signal { token; bytes } ->
      Printf.sprintf "receives %s from watch %d" (bytes_text bytes) token
  | Gave_up -> "receives nothing by its deadline"
  | Removed_marker -> "removes the place of a canceled registration"
  | Called { device; operation; arguments; answers } ->
      Printf.sprintf "calls operation %d of device %d with (%s), answered (%s)" operation device
        (parts_text arguments) (parts_text answers)
  | Opened { device; operation; arguments; opening } ->
      Printf.sprintf "opens operation %d of device %d with (%s) and %s" operation device
        (parts_text arguments) (opening_text opening)
  | Closed { device; operation; commit } ->
      Printf.sprintf "closes operation %d of device %d and %s" operation device
        (commit_text commit)
  | Made_instant instant -> Printf.sprintf "makes the instant %Ld" instant
  | Slept -> "ends a sleep"
  | Registered { token; due } -> Printf.sprintf "registers timer %d, due at %Ld" token due
  | Watched { device; token } -> Printf.sprintf "watches device %d by token %d" device token
  | Took_slot slot -> Printf.sprintf "waits to start a process in slot %d" slot
  | Spawned { class_name; spawned = Began_with { process; bytes } } ->
      Printf.sprintf "starts %s of class %s with %s" (address_text process)
        (String.escaped class_name) (bytes_text bytes)
  | Spawned { class_name; spawned = Began_none refusal } ->
      Printf.sprintf "starts no process of class %s: %s" (String.escaped class_name)
        (Eval.spawn_refusal_name refusal)
  | Monitored { watched; token } ->
      Printf.sprintf "monitors %s by token %d" (address_text watched) token
  | Received_end { token; ended; bytes } ->
      Printf.sprintf "receives %s from monitor %d: %s" (bytes_text bytes) token (end_text ended)
  | Canceled token -> Printf.sprintf "cancels registration %d" token
  | Said { text; cut } ->
      Printf.sprintf "says \"%s\"%s" (String.escaped text) (if cut then ", cut" else "")
  | Looked_up { class_name; found } ->
      Printf.sprintf "looks up %s: %s"
        (destination_text (To_service { class_name }))
        (match found with Some address -> address_text address | None -> "no process")
  | Returned -> "returns"
  | Faulted fault -> "ends with the fault " ^ Core_print.fault_name fault

let describe_event = function
  | Acted { process; act } -> address_text process ^ " " ^ act_text act
  | Observed clock -> Printf.sprintf "the clock is read: %Ld" clock
  | Fired { process; token; count } ->
      Printf.sprintf "timer %d of %s fires %Ld times" token (address_text process) count
  | Signaled { process; device; token } ->
      Printf.sprintf "device %d of %s signals its watch %d" device (address_text process) token
  | Started process -> address_text process ^ " runs its first instruction"
  | Told { process; token; ended } ->
      Printf.sprintf "monitor %d of %s is told: %s" token (address_text process) (end_text ended)
  | Cleaned { process; discarded; begins_at } ->
      Printf.sprintf "%s is cleaned up, %d discarded%s" (address_text process) discarded
        (Option.fold ~none:"" ~some:(Printf.sprintf ", the next begins at %Ld") begins_at)
  | Began process -> address_text process ^ " begins"
  | Halted process -> address_text process ^ " is ended by the halt of its app"
  | Restarted { due; processes } ->
      Printf.sprintf "the app, due at %Ld, starts again with %s" due
        (String.concat ", " (List.map address_text processes))
  | Stopped_by_host -> "the host stops the app"

let misfit_text = function
  | No_process -> "the process has ended or never was"
  | Waits -> "the process waits"
  | Not_a_send -> "the process does not send"
  | Not_a_resource_fault -> "the process has no such fault from outside"
  | Not_due -> "the process has no such timer that is due"
  | Not_watched -> "the process has no watch of the device"
  | Not_a_call -> "the process calls no device that answers in so many parts"
  | Already_lent -> "the device has lent its memory already"
  | Not_an_opening -> "the process begins no operation that is lent so much"
  | Not_a_reading -> "the clock has not gone back, nor is it at its end"
  | Not_started -> "the process has yet to run its first instruction"
  | App_halted -> "the app has halted"
  | Not_owed -> "nothing of the kind is due to happen"

(* What is still to happen where the record says that nothing is. *)
let owed_text = function
  | Start process -> address_text process ^ " is to run its first instruction"
  | Tell { process; token } ->
      Printf.sprintf "monitor %d of %s is to be told of an end" token (address_text process)
  | Clean process -> address_text process ^ " is to be cleaned up"
  | Begin process -> address_text process ^ " is to begin"
  | Halt process -> address_text process ^ " is to be ended by the halt of its app"
  | Restart -> "the app is to start again"
  | Turn _ | Observe _ | Fire _ | Signal _ | Stop ->
      Internal_error.unlocated "App_run: a choice that no slot owes"

let describe_verdict = function
  | Agrees -> "agrees"
  | Agrees_as_prefix -> "agrees as far as the record goes"
  | Undecided { event; process; stopped } ->
      Printf.sprintf "undecided at event %d of %s: %s" event (address_text process)
        (Eval.describe_stop stopped)
  | Differs { event; recorded; evaluated } ->
      let recorded =
        match recorded with
        | Some recorded -> describe_event recorded
        | None -> "nothing happens again"
      in
      let evaluated =
        match evaluated with
        | Has evaluated -> describe_event evaluated
        | Cannot_act misfit -> misfit_text misfit
        | Timer_due { owner; token } ->
            Printf.sprintf "timer %d of %s is due" token (address_text owner)
        | Wakes_at time -> Printf.sprintf "something happens at %Ld" time
        | Owes choice -> owed_text choice
        | Stops stopped -> Eval.describe_stop stopped
      in
      Printf.sprintf "differs at event %d: recorded: %s; evaluated: %s" event recorded evaluated
