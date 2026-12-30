(* The contract is in the interface. *)

module Slots = Map.Make (Int)

type token = int

type timer = {
  bytes : string;
  period : Logical_time.ticks option;
  due : Logical_time.ticks option;  (** [None] once a timer that fires once has *)
  firings : int64;  (** those that no delivery has taken *)
}

(* A target is answered once, and then holds the answer until its delivery.  The
   signals of a watched device that no delivery has taken are one.  A monitor holds
   how its process ended from its firing on. *)
type registration =
  | Timer of timer
  | Target of { serial : int; answer : string option }
  | Watch of { device : int; bytes : string; fired : bool }
  | Monitor of { watched : Value.address; bytes : string; ended : Isa.end_kind option }

(* [last] is the token of the slot's last registration, and the slot's number
   before the first: a word of generation zero, which names none. *)
type slot = { last : token; held : registration option }

(* A message that a peer sent, or a slot's marker.  [last_serial] is that of
   the last reply target, 0 before the first. *)
type record = Sent of string | Marker of int
type t = { slots : slot Slots.t; ring : record list; last_serial : int }

let empty ~registrations =
  {
    slots = Slots.of_seq (Seq.init registrations (fun slot -> (slot, { last = slot; held = None })));
    ring = [];
    last_serial = 0;
  }

(* ---- Tokens ---- *)

let token_bits = 32

(* The least power of two that is no less than the slots. *)
let stride registrations =
  let rec from power = if power >= registrations then power else from (2 * power) in
  from 1

let next_token ~registrations ~bits token =
  let stride = Int64.of_int (stride registrations) in
  let next = Int64.rem (Int64.add token stride) (Int64.shift_left 1L bits) in
  if next < stride then Int64.add next stride else next

(* The slot and the registration that [token] names. *)
let named { slots; _ } token =
  match Slots.min_binding_opt (Slots.filter (fun _ { last; _ } -> last = token) slots) with
  | Some (slot, { held = Some registration; _ }) -> Some (slot, registration)
  | Some (_, { held = None; _ }) | None -> None

let with_held mailbox slot held =
  let change = Option.map (fun (slot : slot) -> { slot with held }) in
  { mailbox with slots = Slots.update slot change mailbox.slots }

(* ---- Registrations ---- *)

let free mailbox = Slots.filter (fun _ { held; _ } -> Option.is_none held) mailbox.slots
let has_free_slot mailbox = not (Slots.is_empty (free mailbox))
let send mailbox bytes = { mailbox with ring = mailbox.ring @ [ Sent bytes ] }

(* [registration] in [slot], whose last token was [last]: the slot, its token and
   the mailbox. *)
let hold_in mailbox registration (slot, { last; _ }) =
  let registrations = Slots.cardinal mailbox.slots in
  let token =
    Int64.to_int (next_token ~registrations ~bits:token_bits (Int64.of_int last))
  in
  let slots = Slots.add slot { last = token; held = Some registration } mailbox.slots in
  (slot, token, { mailbox with slots })

(* [registration] in the lowest free slot. *)
let hold mailbox registration =
  Option.map (hold_in mailbox registration) (Slots.min_binding_opt (free mailbox))

let register mailbox ~due ~period bytes =
  hold mailbox (Timer { bytes; period; due = Some due; firings = 0L })
  |> Option.map (fun (_, token, mailbox) -> (token, mailbox))

type target = { slot : int; serial : int }

let expect (mailbox : t) =
  let serial = mailbox.last_serial + 1 in
  hold mailbox (Target { serial; answer = None })
  |> Option.map (fun (slot, token, mailbox) ->
         ({ slot; serial }, token, { mailbox with last_serial = serial }))

let cancel mailbox token =
  match named mailbox token with
  | None -> mailbox
  | Some (slot, _) -> with_held mailbox slot None

let close mailbox token =
  match named mailbox token with
  | Some (slot, Target { answer = None; _ }) -> with_held mailbox slot None
  | Some (_, (Target { answer = Some _; _ } | Timer _ | Watch _ | Monitor _)) | None -> mailbox

(* ---- Firings ---- *)

let due_of = function Timer { due; _ } -> due | Target _ | Watch _ | Monitor _ -> None

let is_due ~clock registration =
  match due_of registration with Some due -> due <= clock | None -> false

(* A pending registration has its marker in the ring, and the marker that one
   before it left is taken over where it stands, so a firing appends a marker
   only where the slot has none. *)
let marked ring slot = if List.mem (Marker slot) ring then ring else ring @ [ Marker slot ]

let answer mailbox { slot; serial } bytes =
  match Slots.find_opt slot mailbox.slots with
  | Some { held = Some (Target { serial = waits; answer = None }); _ } when waits = serial ->
      let mailbox = with_held mailbox slot (Some (Target { serial; answer = Some bytes })) in
      Some { mailbox with ring = marked mailbox.ring slot }
  | Some { held = Some (Target _ | Timer _ | Watch _ | Monitor _) | None; _ } | None -> None

let serve mailbox ~clock token =
  match named mailbox token with
  | Some (slot, Timer ({ due = Some due; _ } as timer)) when due <= clock ->
      let count, due =
        match timer.period with
        | None -> (1L, None)
        | Some period ->
            let count, next = Logical_time.late ~clock ~due ~period in
            (count, Some next)
      in
      let firings = Logical_time.pending ~held:timer.firings ~more:count in
      let mailbox = with_held mailbox slot (Some (Timer { timer with due; firings })) in
      Some (count, { mailbox with ring = marked mailbox.ring slot })
  | Some (_, (Timer _ | Target _ | Watch _ | Monitor _)) | None -> None

(* The slot that has the watch of [device], if one does. *)
let watching mailbox device =
  let is_its _ { held; _ } =
    match held with
    | Some (Watch watch) -> watch.device = device
    | Some (Timer _ | Target _ | Monitor _) | None -> false
  in
  Slots.min_binding_opt (Slots.filter is_its mailbox.slots)

let watch mailbox ~device bytes =
  let slot =
    match watching mailbox device with
    | Some _ as slot -> slot
    | None -> Slots.min_binding_opt (free mailbox)
  in
  let watched slot =
    let slot, token, mailbox = hold_in mailbox (Watch { device; bytes; fired = true }) slot in
    (token, { mailbox with ring = marked mailbox.ring slot })
  in
  Option.map watched slot

let signal mailbox ~device =
  match watching mailbox device with
  | Some (slot, { last = token; held = Some (Watch watch) }) ->
      let mailbox = with_held mailbox slot (Some (Watch { watch with fired = true })) in
      Some (token, { mailbox with ring = marked mailbox.ring slot })
  | Some (_, { held = Some (Timer _ | Target _ | Monitor _) | None; _ }) | None -> None

let held { slots; _ } =
  List.filter_map
    (fun (_, { last; held }) -> Option.map (fun registration -> (last, registration)) held)
    (Slots.bindings slots)

let monitor mailbox ~watched ~ended bytes =
  hold mailbox (Monitor { watched; bytes; ended })
  |> Option.map (fun (slot, token, mailbox) ->
         let ring = if Option.is_some ended then marked mailbox.ring slot else mailbox.ring in
         (token, { mailbox with ring }))

let waiting_for mailbox process =
  let waits (token, registration) =
    match registration with
    | Monitor { watched; ended = None; _ } when watched = process -> Some token
    | Monitor _ | Timer _ | Target _ | Watch _ -> None
  in
  List.filter_map waits (held mailbox)

let tell mailbox token kind =
  match named mailbox token with
  | Some (slot, Monitor { watched; bytes; ended = None }) ->
      let mailbox = with_held mailbox slot (Some (Monitor { watched; bytes; ended = Some kind })) in
      Some { mailbox with ring = marked mailbox.ring slot }
  | Some (_, (Monitor _ | Timer _ | Target _ | Watch _)) | None -> None

let first_due mailbox =
  let earlier found (_, registration) =
    match (found, due_of registration) with
    | Some a, Some b -> Some (min a b)
    | None, time | time, None -> time
  in
  match List.fold_left earlier None (held mailbox) with
  | Some due when due < Logical_time.time_end -> Some due
  | Some _ | None -> None

let due mailbox ~clock =
  List.filter_map
    (fun (token, registration) -> if is_due ~clock registration then Some token else None)
    (held mailbox)

(* ---- Receiving ---- *)

type item =
  | Message of string
  | Firing of { token : token; missed : int64; bytes : string }
  | Answer of { token : token; bytes : string }
  | Signal of { token : token; bytes : string }
  | End of { token : token; ended : Isa.end_kind; bytes : string }

(* What a marker of [slot] delivers, and the registration that the slot has then;
   nothing where no firing waits for a delivery, and the marker is dead. *)
let pending { slots; _ } slot =
  match Slots.find_opt slot slots with
  | Some { last = token; held = Some (Timer ({ bytes; period; firings; _ } as timer)) }
    when firings > 0L ->
      let left = Option.map (fun _ -> Timer { timer with firings = 0L }) period in
      Some (Firing { token; missed = Logical_time.missed ~count:firings; bytes }, left)
  | Some { last = token; held = Some (Target { answer = Some bytes; serial = _ }) } ->
      Some (Answer { token; bytes }, None)
  | Some { last = token; held = Some (Watch ({ bytes; fired = true; _ } as watch)) } ->
      Some (Signal { token; bytes }, Some (Watch { watch with fired = false }))
  | Some { last = token; held = Some (Monitor { bytes; ended = Some ended; watched = _ }) } ->
      Some (End { token; ended; bytes }, None)
  | Some
      { held =
          ( Some
              ( Timer _ | Target { answer = None; _ } | Watch { fired = false; _ }
              | Monitor { ended = None; _ } )
          | None );
        _ }
  | None ->
      None

type head =
  | Empty
  | Dead_marker of t
  | Item of item * t

let head mailbox =
  match mailbox.ring with
  | [] -> Empty
  | Sent bytes :: ring -> Item (Message bytes, { mailbox with ring })
  | Marker slot :: ring -> (
      let mailbox = { mailbox with ring } in
      match pending mailbox slot with
      | None -> Dead_marker mailbox
      | Some (item, left) -> Item (item, with_held mailbox slot left))

(* ---- After an end ---- *)

let undelivered mailbox =
  let is_message = function Sent _ -> true | Marker _ -> false in
  let has_fired slot _ = Option.is_some (pending mailbox slot) in
  List.length (List.filter is_message mailbox.ring)
  + Slots.cardinal (Slots.filter has_fired mailbox.slots)

let successor { slots; ring = _; last_serial } =
  { slots = Slots.map (fun slot -> { slot with held = None }) slots; ring = []; last_serial }

(* ---- Text ---- *)

let describe { slots; ring; last_serial = _ } =
  let record = function Sent bytes -> bytes | Marker slot -> "M" ^ string_of_int slot in
  let slot (_, { held; _ }) =
    match held with
    | None -> "free"
    | Some
        ( Timer { firings = 0L; _ } | Target { answer = None; _ } | Watch { fired = false; _ }
        | Monitor { ended = None; _ } ) ->
        "waits"
    | Some (Timer { firings; _ }) -> Int64.to_string firings
    | Some
        ( Target { answer = Some _; _ } | Watch { fired = true; _ } | Monitor { ended = Some _; _ } ) ->
        "1"
  in
  String.concat " "
    (("[" ^ String.concat "," (List.map record ring) ^ "]") :: List.map slot (Slots.bindings slots))
