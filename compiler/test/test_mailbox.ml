(* The evaluator's time and mailbox (Logical_time, Mailbox) held to what the
   specification of a mailbox gives, line by line of mailbox_facts.txt: each row
   of its tables, and each step of its scenarios from every state they reach.
   render.rb describes the lines. *)

let words = String.split_on_char ' '
let lines = In_channel.with_open_text "mailbox_facts.txt" In_channel.input_lines

(* ---- Tables ---- *)

(* A count of 64 bits, unsigned. *)
let word text = Exact.of_unsigned_int64 (Int64.of_string ("0u" ^ text))

let int = int_of_string
let wide = Int64.of_string

(* The row that the evaluator gives for the inputs of a recorded one. *)
let evaluated = function
  | [ "ticks"; us; hz; _ ] -> Some [ Logical_time.ticks ~hz:(int hz) (word us) ]
  | [ "period"; us; hz; _ ] -> Some [ Logical_time.period ~hz:(int hz) (word us) ]
  | [ "instant"; clock; us; hz; _ ] ->
      Some [ Logical_time.(after (wide clock) (ticks ~hz:(int hz) (word us))) ]
  | [ "first_due"; clock; us; hz; _ ] ->
      Some [ Logical_time.(after (wide clock) (period ~hz:(int hz) (word us))) ]
  | [ "late"; clock; due; period; _; _ ] ->
      let count, next =
        Logical_time.late ~clock:(wide clock) ~due:(wide due) ~period:(wide period)
      in
      Some [ count; next ]
  | [ "pending"; held; more; _; _ ] ->
      let count = Logical_time.pending ~held:(wide held) ~more:(wide more) in
      Some [ count; Logical_time.missed ~count ]
  | [ "next_token"; slots; bits; token; _ ] ->
      Some [ Mailbox.next_token ~registrations:(int slots) ~bits:(int bits) (wide token) ]
  | _ -> None

let rec last count list =
  if List.length list <= count then list else last count (List.tl list)

let decision = function
  | Logical_time.Takes -> "takes"
  | Waits -> "waits"
  | Times_out -> "times_out"

let table name =
  Alcotest.test_case name `Quick (fun () ->
      let rows = List.filter (fun row -> List.hd row = name) (List.map words lines) in
      Alcotest.(check bool) "has rows" true (rows <> []);
      List.iter
        (fun row ->
          let results =
            match row with
            | [ "receive_by"; head; clock; deadline; _ ] ->
                [
                  decision
                    (Logical_time.receive_by ~has_record:(head = "1") ~clock:(wide clock)
                       ~deadline:(Logical_time.of_word (word deadline)));
                ]
            | _ -> List.map Int64.to_string (Option.get (evaluated row))
          in
          Alcotest.(check (list string)) (String.concat " " row) (last (List.length results) row) results)
        rows)

(* ---- Steps ---- *)

(* A mailbox of the two slots of the scenarios: the first timer repeats at every
   tick, the second fires once.  [tokens] and [dues] are those of each slot, and
   [targets] the token of each reply target by its serial. *)
type mailbox = {
  is : Mailbox.t;
  tokens : int list;
  dues : int list;
  targets : (int * int) list;
}

let nth = List.nth
let set list index value = List.mapi (fun i old -> if i = index then value else old) list

let register mailbox slot =
  let one is slot =
    let period = if slot = 0 then Some 1L else None in
    Option.get (Mailbox.register is ~due:1L ~period (if slot = 0 then "1" else "2"))
  in
  let registered (token, is) =
    { mailbox with is; tokens = set mailbox.tokens slot token; dues = set mailbox.dues slot 1 }
  in
  match words (Mailbox.describe mailbox.is) with
  (* A timer takes the lowest free slot, so the first is held meanwhile. *)
  | [ _; "free"; _ ] when slot = 1 ->
      let held, is = one mailbox.is 0 in
      let token, is = one is 1 in
      registered (token, Mailbox.cancel is held)
  | _ -> registered (one mailbox.is slot)

(* A target takes the lowest free slot, and the scenarios have it in the second:
   the first is held meanwhile. *)
let expect mailbox ~serial =
  let first_held, is =
    match words (Mailbox.describe mailbox.is) with
    | [ _; "free"; _ ] ->
        let token, is = Option.get (Mailbox.register mailbox.is ~due:1L ~period:None "1") in
        (Some token, is)
    | _ -> (None, mailbox.is)
  in
  let target, token, is = Option.get (Mailbox.expect is) in
  Alcotest.(check bool) "the slot and the serial" true (target = { slot = 1; serial });
  { mailbox with
    is = Option.fold ~none:is ~some:(Mailbox.cancel is) first_held;
    tokens = set mailbox.tokens 1 token;
    targets = (serial, token) :: mailbox.targets }

let fire mailbox slot =
  let due = nth mailbox.dues slot in
  match Mailbox.serve mailbox.is ~clock:(Int64.of_int due) (nth mailbox.tokens slot) with
  | Some (1L, is) -> { mailbox with is; dues = set mailbox.dues slot (due + 1) }
  | Some _ | None -> Alcotest.fail "a timer that does not fire once at its due time"

(* The scenarios count firings to 3, the evaluator to the greatest int. *)
let counted = min 3

let described mailbox =
  let slot word = Option.fold ~none:word ~some:(fun n -> string_of_int (counted n)) (int_of_string_opt word) in
  String.concat " " (List.map slot (words (Mailbox.describe mailbox)))

let head mailbox =
  match Mailbox.head mailbox with
  | Empty -> ("nothing", mailbox)
  | Dead_marker rest -> ("dead", rest)
  | Item (Message bytes, rest) -> ("message " ^ bytes, rest)
  | Item (Firing { missed; _ }, rest) ->
      ("firing " ^ string_of_int (counted (Int64.to_int missed + 1)), rest)
  | Item ((Answer _ | Signal _ | End _), rest) -> ("firing 1", rest)

(* The mailbox after a step of the kind [kind] on the slot [src], none for 0. *)
let after mailbox ~kind ~src ~serial ~size ~count =
  let slot = src - 1 in
  let taken expected =
    let found, is = head mailbox.is in
    Alcotest.(check string) "the head" expected found;
    { mailbox with is }
  in
  match kind with
  | "send_ok" -> { mailbox with is = Mailbox.send mailbox.is size }
  | "register" -> register mailbox slot
  | "cancel" -> { mailbox with is = Mailbox.cancel mailbox.is (nth mailbox.tokens slot) }
  | "fire_append" | "fire_reuse" | "merge" -> fire mailbox slot
  | "drop_dead" -> taken "dead"
  | "receive" when src = 0 -> taken ("message " ^ size)
  | "receive" -> taken ("firing " ^ count)
  | "reserve" | "reserve_by" -> mailbox
  | "expect" -> expect mailbox ~serial
  | "reply_ok" -> { mailbox with is = Option.get (Mailbox.answer mailbox.is { slot; serial } size) }
  | "reply_closed" ->
      Alcotest.(check bool)
        "nobody waits" true
        (Mailbox.answer mailbox.is { slot; serial } size = None);
      mailbox
  | "timeout" ->
      let token = if serial = 0 then 0 else List.assoc serial mailbox.targets in
      { mailbox with is = Mailbox.close mailbox.is token }
  | _ -> Alcotest.failf "a step of the kind %s" kind

type step = {
  from : string;
  kind : string;
  src : int;
  serial : int;
  size : string;
  count : string;
  goal : string;
}

let replay kinds steps shown start =
  let by_from = Hashtbl.create 100 in
  List.iter (fun step -> Hashtbl.add by_from step.from step) steps;
  let reached = Hashtbl.create 100 in
  let rec visit = function
    | [] -> ()
    | (state, mailbox) :: rest ->
        let take_step found { kind; src; serial; size; count; goal; _ } =
          Hashtbl.replace kinds kind ();
          let next = after mailbox ~kind ~src ~serial ~size ~count in
          Alcotest.(check string)
            (String.concat " " [ state; kind; string_of_int src; goal ])
            (Hashtbl.find shown goal) (described next.is);
          if Hashtbl.mem reached goal then found
          else begin
            Hashtbl.add reached goal ();
            (goal, next) :: found
          end
        in
        visit (List.fold_left take_step rest (Hashtbl.find_all by_from state))
  in
  Hashtbl.add reached start ();
  let empty = Mailbox.empty ~registrations:2 in
  visit [ (start, { is = empty; tokens = [ 0; 1 ]; dues = [ 0; 0 ]; targets = [] }) ];
  List.iter
    (fun { from; _ } -> if not (Hashtbl.mem reached from) then Alcotest.failf "never at %s" from)
    steps

(* Each scenario's name with its lines, in order. *)
let scenarios =
  List.fold_left
    (fun found line ->
      match (words line, found) with
      | [ "scenario"; name ], _ -> (name, []) :: found
      | ("state" | "step") :: _, (name, kept) :: rest -> (name, words line :: kept) :: rest
      | _ -> found)
    [] lines
  |> List.rev_map (fun (name, kept) -> (name, List.rev kept))

let kinds = Hashtbl.create 20

let scenario (name, kept) =
  Alcotest.test_case name `Quick (fun () ->
      let shown = Hashtbl.create 100 in
      let steps =
        List.filter_map
          (function
            | "state" :: id :: rest ->
                Hashtbl.add shown id (String.concat " " rest);
                None
            | [ "step"; from; kind; src; serial; size; count; goal ] ->
                Some { from; kind; src = int src; serial = int serial; size; count; goal }
            | line -> Alcotest.failf "a line %s" (String.concat " " line))
          kept
      in
      replay kinds steps shown (nth (List.hd kept) 1))

(* One that a change of the generator drops would otherwise pass unseen. *)
let every_scenario () =
  Alcotest.(check (list string))
    "the scenarios replayed"
    [ "a1_takeover_larger"; "a2_filled_before_register"; "a4_dead_markers_ahead";
      "end_discards"; "full_refused"; "largest_into_empty_area"; "merged_counts";
      "message_then_event"; "messages_in_order"; "once_twice";
      "reply_into_full_ring"; "reply_once"; "reply_or_timeout"; "reply_refusals";
      "ring_exactly_full"; "second_target";
      "send_refusals"; "stop_after_takeover"; "wait_then_larger" ]
    (List.map fst scenarios)

let every_kind () =
  Alcotest.(check (list string))
    "the kinds of step replayed"
    [ "cancel"; "drop_dead"; "expect"; "fire_append"; "fire_reuse"; "merge"; "receive"; "register";
      "reply_closed"; "reply_ok"; "reserve"; "reserve_by"; "send_ok"; "timeout" ]
    (List.sort String.compare (Hashtbl.fold (fun kind () kinds -> kind :: kinds) kinds []))

(* What an end finds that nobody received: a message, a registration that fired
   once whatever its count, and a watch; not the place of a canceled one, nor a
   registration that waits. *)
let undelivered () =
  let mailbox = Mailbox.empty ~registrations:4 in
  let repeating, mailbox = Option.get (Mailbox.register mailbox ~due:1L ~period:(Some 1L) "a") in
  let canceled, mailbox = Option.get (Mailbox.register mailbox ~due:1L ~period:None "b") in
  let _, mailbox = Option.get (Mailbox.register mailbox ~due:9L ~period:None "c") in
  let fired token mailbox = snd (Option.get (Mailbox.serve mailbox ~clock:3L token)) in
  let counts what expected mailbox =
    Alcotest.check Alcotest.int what expected (Mailbox.undelivered mailbox);
    mailbox
  in
  let mailbox =
    counts "registrations that wait" 0 mailbox
    |> fired repeating |> counts "three firings of one timer" 1
    |> fired canceled |> counts "another timer's" 2
    |> (fun mailbox -> Mailbox.cancel mailbox canceled) |> counts "a canceled one" 1
    |> (fun mailbox -> Mailbox.send mailbox "d") |> counts "a message" 2
    |> (fun mailbox -> snd (Option.get (Mailbox.watch mailbox ~device:0 "e")))
    |> counts "a watch, which fires as it is set" 3
  in
  Alcotest.(check string) "the next process's mailbox" "[] free free free free"
    (Mailbox.describe (counts "nothing" 0 (Mailbox.successor mailbox)))

(* A monitor delivers its message once, with the first end that it is told of. *)
let monitors () =
  let watched : Value.address = { slot = 3; generation = 0 } in
  let monitor mailbox ended bytes = Option.get (Mailbox.monitor mailbox ~watched ~ended bytes) in
  let waits, mailbox = monitor (Mailbox.empty ~registrations:2) None "a" in
  let late, mailbox = monitor mailbox (Some Isa_types.End_kind_already_ended) "b" in
  Alcotest.(check string) "one waits and one has fired" "[M1] waits 1" (Mailbox.describe mailbox);
  Alcotest.(check bool) "no slot is left" true
    (Mailbox.monitor mailbox ~watched ~ended:None "c" = None);
  let waiting = Alcotest.check (Alcotest.list Alcotest.int) in
  waiting "who waits for the process" [ waits ] (Mailbox.waiting_for mailbox watched);
  waiting "and for the next one of its slot" []
    (Mailbox.waiting_for mailbox { watched with generation = 1 });
  let told token mailbox = Mailbox.tell mailbox token Isa_types.End_kind_returned in
  Alcotest.(check bool) "one that has fired is told nothing" true (told late mailbox = None);
  let mailbox = Option.get (told waits mailbox) in
  Alcotest.(check bool) "nor is one told twice" true (told waits mailbox = None);
  match Mailbox.head mailbox with
  | Item (item, rest) ->
      Alcotest.(check bool) "the late monitor's message" true
        (item = End { token = late; ended = End_kind_already_ended; bytes = "b" });
      Alcotest.(check string) "the first is taken" "[M0] 1 free" (Mailbox.describe rest);
      Alcotest.(check string) "a canceled one leaves its place" "[M0] free free"
        (Mailbox.describe (Mailbox.cancel rest waits))
  | Dead_marker _ | Empty -> Alcotest.fail "the late monitor's message is not at the head"

let () =
  Alcotest.run "mailbox"
    [
      ( "tables",
        List.map table
          [ "ticks"; "period"; "instant"; "first_due"; "late"; "pending"; "receive_by"; "next_token" ] );
      ( "steps",
        List.map scenario scenarios
        @ [
            Alcotest.test_case "every scenario" `Quick every_scenario;
            Alcotest.test_case "every kind" `Quick every_kind;
          ] );
      ("an end", [ Alcotest.test_case "what nobody received" `Quick undelivered ]);
      ("monitors", [ Alcotest.test_case "told once" `Quick monitors ]);
    ]
