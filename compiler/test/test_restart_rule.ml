(* The evaluator's restart rule held to what the specification of restarts in
   time decides at each end that it reaches: restart_facts.txt, whose lines
   restart_facts/render.rb describes. *)

let lines =
  List.map (String.split_on_char ' ')
    (In_channel.with_open_text "restart_facts.txt" In_channel.input_lines)

let limit, window_ms =
  match lines with
  | [ "bounds"; limit; window ] :: _ -> (int_of_string limit, int_of_string window)
  | _ -> failwith "restart_facts.txt states no bounds"

(* A clock of a tick a millisecond, the wait of the specification's first
   restart. *)
let rule on_fault =
  Restart_rule.make ~hz:1000 { on_fault; on_return = Stay_ended; limit; window_ms = Int64.of_int window_ms }

let decision_text : Restart_rule.decision -> string = function
  | Stays_ended -> "stays"
  | Restarts_after wait -> Int64.to_string wait
  | App_restarts_after wait -> "app " ^ Int64.to_string wait
  | Allowance_spent -> "spent"

(* What the last end decides of a slot whose processes ended by a fault when its
   time alive was each of [times].  A halt ends one more process between each two,
   which is alive for a part of that time and asks for nothing. *)
let decided on_fault times =
  let next (rule, before, _) time =
    let ran = time - before in
    let rule = Restart_rule.halted rule ~ran:(Int64.of_int (ran / 2)) in
    let decision, rule = Restart_rule.ended rule By_fault ~ran:(Int64.of_int (ran - (ran / 2))) in
    (rule, time, decision_text decision)
  in
  let _, _, decision = List.fold_left next (rule on_fault, 0, "nothing") times in
  decision

(* A restart of the app is decided as one of the process is. *)
let every_end () =
  let wait_of = function
    | [ "end"; alive; latest; before; wait ] as line ->
        let times = List.filter_map int_of_string_opt [ before; latest; alive ] in
        let of_app = if wait = "spent" then wait else "app " ^ wait in
        Alcotest.(check (pair string string))
          (String.concat " " line) (wait, of_app)
          (decided Restart times, decided Restart_app times);
        wait
    | line -> Alcotest.failf "no end: %s" (String.concat " " line)
  in
  Alcotest.(check (list string))
    "each decision is among the ends" [ "1"; "2"; "spent" ]
    (List.sort_uniq String.compare (List.map wait_of (List.tl lines)))

let policies () =
  let decided how = decision_text (fst (Restart_rule.ended (rule Restart) how ~ran:1L)) in
  Alcotest.(check (list string)) "a fault, a return" [ "1"; "stays" ]
    [ decided By_fault; decided By_return ]

(* The largest allowance: each wait is twice the one before, and the next end
   spends it. *)
let doubles () =
  let stated : Restart_rule.stated =
    { on_fault = Restart; on_return = Restart; limit = 16; window_ms = 1L }
  in
  let rec waits rule =
    match Restart_rule.ended rule By_return ~ran:0L with
    | Restarts_after wait, rule -> wait :: waits rule
    | (Stays_ended | App_restarts_after _ | Allowance_spent), _ -> []
  in
  Alcotest.(check (list int)) "the waits" (List.init 16 (fun n -> 33 * (1 lsl n)))
    (List.map Int64.to_int (waits (Restart_rule.make ~hz:32_768 stated)))

let () =
  Alcotest.run "restart rule"
    [ ( "rule",
        [ Alcotest.test_case "every end of the specification" `Quick every_end;
          Alcotest.test_case "a policy for each end" `Quick policies;
          Alcotest.test_case "the wait doubles" `Quick doubles ] ) ]
