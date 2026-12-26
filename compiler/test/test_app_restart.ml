(* What follows an end, as the evaluator runs it (App_run): the cleanup, the wait
   and the next process of the slot, the halt of an app whose restarts are spent,
   and how a recorded run compares in each. *)

(* A clock of 1,000 ticks a second, so a tick is a millisecond. *)

let app manifest text () =
  App_fixture.app ~step_bound:Eval.step_bound (App_fixture.manifest manifest) text

let class_ ?(more = "") name =
  Printf.sprintf "[[process]]\nname = \"%s\"\nentry = \"%s\"\nstart = 1\n%s\n" name name more

let restarting ?(on = "on_fault") ?(limit = 2) ?(more = "") name =
  class_ name
    ~more:
      (Printf.sprintf "%s = \"restart\"\nrestart_limit = %d\nrestart_window_ms = 10\n%s" on limit more)

let process ?(at = 0) slot : Value.address = { slot; generation = at }

let turn ?(supplied = App_run.Nothing) ?at slot : App_run.choice =
  Turn { process = process ?at slot; supplied }

let start ?at slot = App_run.Start (process ?at slot)
let clean ?at slot = App_run.Clean (process ?at slot)
let begins ?at slot = App_run.Begin (process ?at slot)
let halt ?at slot = App_run.Halt (process ?at slot)
let observe clock = App_run.Observe clock

let text_of ({ events; ending } : App_run.run) =
  List.map App_run.describe_event events @ [ App_fixture.ending_text ending ]

let runs name app choices expected =
  Alcotest.test_case name `Quick (fun () ->
      Alcotest.(check (list string))
        "the run" expected
        (text_of (App_run.run (app ()) choices)))

(* ---- One slot that restarts ---- *)

(* A process that ends at once, by a fault or by its return. *)
let failing ?on ?limit () =
  app (restarting ?on ?limit "main") "fun main () = ignore (1 div 0)"

let fails = failing ()

let returns = app (restarting ~on:"on_exit" "main") "fun main () = ()"

let faulted = "ends with the fault DivideByZero"

let one_slot =
  [
    runs "each wait is twice the one before, from the cleanup on, and then the app halts" fails
      [ start 0; turn 0; observe 3; clean 0; observe 4; begins 0 ~at:1; start 0 ~at:1;
        turn 0 ~at:1; clean 0 ~at:1; observe 6; begins 0 ~at:2; start 0 ~at:2; turn 0 ~at:2;
        clean 0 ~at:2 ]
      [ "process 0.0 runs its first instruction"; "process 0.0 " ^ faulted;
        "the clock is read: 3"; "process 0.0 is cleaned up, 0 discarded, the next begins at 4";
        "the clock is read: 4"; "process 0.1 begins"; "process 0.1 runs its first instruction";
        "process 0.1 " ^ faulted; "process 0.1 is cleaned up, 0 discarded, the next begins at 6";
        "the clock is read: 6"; "process 0.2 begins"; "process 0.2 runs its first instruction";
        "process 0.2 " ^ faulted; "process 0.2 is cleaned up, 0 discarded"; "quiet" ];
    runs "a return, where returns restart" returns
      [ start 0; turn 0; clean 0 ]
      [ "process 0.0 runs its first instruction"; "process 0.0 returns";
        "process 0.0 is cleaned up, 0 discarded, the next begins at 1"; "until 1, waiting: " ];
    runs "a return, where faults alone restart"
      (app (restarting "main") "fun main () = ()")
      [ start 0; turn 0; clean 0 ]
      [ "process 0.0 runs its first instruction"; "process 0.0 returns";
        "process 0.0 is cleaned up, 0 discarded"; "quiet" ];
    runs "a fault, where returns alone restart" (failing ~on:"on_exit" ())
      [ start 0; turn 0; clean 0 ]
      [ "process 0.0 runs its first instruction"; "process 0.0 " ^ faulted;
        "process 0.0 is cleaned up, 0 discarded"; "quiet" ];
    (* The clock passes the window between the two lives, and in neither. *)
    runs "time that no process ran takes no restart out of the window" (failing ~limit:1 ())
      [ start 0; turn 0; observe 50; clean 0; observe 100; begins 0 ~at:1; observe 150;
        start 0 ~at:1; turn 0 ~at:1; clean 0 ~at:1 ]
      [ "process 0.0 runs its first instruction"; "process 0.0 " ^ faulted;
        "the clock is read: 50"; "process 0.0 is cleaned up, 0 discarded, the next begins at 51";
        "the clock is read: 100"; "process 0.1 begins"; "the clock is read: 150";
        "process 0.1 runs its first instruction"; "process 0.1 " ^ faulted;
        "process 0.1 is cleaned up, 0 discarded"; "quiet" ];
    (* The second life is as long as the window. *)
    runs "a restart that has left the window is not counted" (failing ~limit:1 ())
      [ start 0; turn 0; clean 0; observe 1; begins 0 ~at:1; start 0 ~at:1; observe 11;
        turn 0 ~at:1; clean 0 ~at:1 ]
      [ "process 0.0 runs its first instruction"; "process 0.0 " ^ faulted;
        "process 0.0 is cleaned up, 0 discarded, the next begins at 1"; "the clock is read: 1";
        "process 0.1 begins"; "process 0.1 runs its first instruction"; "the clock is read: 11";
        "process 0.1 " ^ faulted; "process 0.1 is cleaned up, 0 discarded, the next begins at 12";
        "until 12, waiting: " ];
  ]

(* What cannot happen, or not yet. *)
let refused =
  [
    runs "an act before the first instruction" fails [ turn 0 ] [ "choice 0: not started" ];
    runs "a first instruction twice" fails
      [ start 0; start 0 ]
      [ "process 0.0 runs its first instruction"; "choice 1: not owed" ];
    runs "a first instruction where nothing restarts"
      (app (class_ "main") "fun main () = ()")
      [ start 0 ] [ "choice 0: not owed" ];
    runs "a cleanup of a live process" fails [ clean 0 ] [ "choice 0: not owed" ];
    runs "a beginning before the cleanup" fails
      [ start 0; turn 0; observe 9; begins 0 ~at:1 ]
      [ "process 0.0 runs its first instruction"; "process 0.0 " ^ faulted;
        "the clock is read: 9"; "choice 3: not owed" ];
    runs "a beginning before the wait is over" fails
      [ start 0; turn 0; clean 0; begins 0 ~at:1 ]
      [ "process 0.0 runs its first instruction"; "process 0.0 " ^ faulted;
        "process 0.0 is cleaned up, 0 discarded, the next begins at 1"; "choice 3: not owed" ];
    runs "a beginning of the generation that ended" fails
      [ start 0; turn 0; clean 0; observe 1; begins 0 ]
      [ "process 0.0 runs its first instruction"; "process 0.0 " ^ faulted;
        "process 0.0 is cleaned up, 0 discarded, the next begins at 1"; "the clock is read: 1";
        "choice 4: not owed" ];
    runs "a halt of an app that runs" fails [ halt 0 ] [ "choice 0: not owed" ];
  ]

(* ---- What others learn of it ---- *)

(* [server] ends at a message of 0.  [client] keeps the address that it found first,
   and tells itself what becomes of what it sends there and to the service. *)
let kept_address =
  app
    (class_ "client" ^ restarting "server")
    "fun server ((), self : int Process.mailbox) =\n\
     (ignore (1 div Process.receive self); server ((), self))\n\
     fun code (Ok ()) = 0 | code (Err Process.Full) = 1 | code (Err Process.Closed) = 2\n\
     | code (Err Process.TooLarge) = 3\n\
     fun client ((), self : int Process.mailbox) =\n\
     case Service.whereis Services.server of\n\
     NONE => ()\n\
     | SOME first =>\n\
     let fun tell n = ignore (Process.send (Process.self self, n))\n\
     in tell (code (Process.send (first, 0)));\n\
     tell (code (Process.send (first, 7)));\n\
     tell (code (Process.send (first, 5)));\n\
     tell (case Service.whereis Services.server of NONE => 8 | SOME pid => if pid = first then 9 else 10);\n\
     tell (code (Service.send (Services.server, 6))) end"

let client count = List.init count (fun _ -> turn 0)

let up_to_the_end =
  [ "process 1.0 runs its first instruction";
    "process 0.0 looks up Services.server: process 1.0";
    "process 0.0 sends 00 00 00 00 to process 1.0";
    "process 0.0 sends 00 00 00 00 to process 0.0";
    "process 0.0 sends 07 00 00 00 to process 1.0";
    "process 0.0 sends 00 00 00 00 to process 0.0";
    "process 1.0 receives 00 00 00 00"; "process 1.0 " ^ faulted ]

let the_end = (start 1 :: client 5) @ [ turn 1; turn 1 ]

let others =
  [
    runs "an address kept across a restart is closed, and the service names the next process"
      kept_address
      (the_end @ [ clean 1; observe 1; begins 1 ~at:1 ] @ client 6 @ [ start 1 ~at:1; turn 1 ~at:1 ])
      (up_to_the_end
      @ [ "process 1.0 is cleaned up, 1 discarded, the next begins at 1"; "the clock is read: 1";
          "process 1.1 begins"; "process 0.0 is refused a send to process 1.0: Closed";
          "process 0.0 sends 02 00 00 00 to process 0.0";
          "process 0.0 looks up Services.server: process 1.1";
          "process 0.0 sends 0a 00 00 00 to process 0.0";
          "process 0.0 sends 06 00 00 00 to Services.server";
          "process 0.0 sends 00 00 00 00 to process 0.0"; "process 1.1 runs its first instruction";
          "process 1.1 receives 06 00 00 00"; "ready: 0" ]);
    runs "nothing answers between an end and the next beginning" kept_address
      (the_end @ client 2 @ [ clean 1 ] @ client 4)
      (up_to_the_end
      @ [ "process 0.0 is refused a send to process 1.0: Closed";
          "process 0.0 sends 02 00 00 00 to process 0.0";
          "process 1.0 is cleaned up, 1 discarded, the next begins at 1";
          "process 0.0 looks up Services.server: no process";
          "process 0.0 sends 08 00 00 00 to process 0.0";
          "process 0.0 is refused a send to Services.server: Closed";
          "process 0.0 sends 02 00 00 00 to process 0.0"; "ready: 0" ]);
  ]

(* A process with a timer, a reply target that is answered and one that is not,
   which ends once told to; its peer keeps the addresses. *)
let registered =
  app
    (class_ "peer" ^ restarting "owner" ~more:"registrations = 3")
    "datatype to_peer = Targets of int Reply.replyTo * int Reply.replyTo\n\
     fun peer ((), self : to_peer Process.mailbox) =\n\
     case Process.receive self of Targets (first, second) =>\n\
     (ignore (Reply.send (first, 1)); ignore (Service.send (Services.owner, 0));\n\
     ignore (Reply.send (second, 2)); peer ((), self))\n\
     fun owner ((), self : int Process.mailbox) =\n\
     let val _ = Process.sendEvery (self, Time.fromMilliseconds 1, 5)\n\
     val {replyTo = first, ...} = Reply.expect self\n\
     val {replyTo = second, ...} = Reply.expect self\n\
     in ignore (Service.send (Services.peer, Targets (first, second)));\n\
     ignore (1 div (Process.receive self - 5)) end"

let targets ~first =
  Printf.sprintf
    "04 00 00 00 %02x 00 00 00 00 00 00 00 05 00 00 00 %02x 00 00 00 00 00 00 00" first (first + 1)

let mailboxes =
  [
    runs "a mailbox is emptied and counted; its tokens and serials go on" registered
      [ start 1; turn 1; turn 1; turn 1; turn 1; turn 0; turn 0; turn 0; observe 2;
        Fire { process = process 1; token = 4 }; turn 1 ~supplied:(Resource_fault Heap_limit);
        turn 0; clean 1; observe 3; begins 1 ~at:1; start 1 ~at:1; turn 1 ~at:1; turn 1 ~at:1;
        turn 1 ~at:1; turn 1 ~at:1; turn 0; turn 0; turn 1 ~at:1 ]
      [ "process 1.0 runs its first instruction"; "process 1.0 registers timer 4, due at 1";
        "process 1.0 opens reply target 4.1 with token 5";
        "process 1.0 opens reply target 5.2 with token 6";
        "process 1.0 sends " ^ targets ~first:1 ^ " to Services.peer";
        "process 0.0 receives " ^ targets ~first:1;
        "process 0.0 answers reply target 4.1 with 01 00 00 00";
        "process 0.0 sends 00 00 00 00 to Services.owner"; "the clock is read: 2";
        (* Two firings of one timer, which count once below. *)
        "timer 4 of process 1.0 fires 2 times"; "process 1.0 ends with the fault HeapLimit";
        "process 0.0 is refused an answer to reply target 5.2: Closed";
        "process 1.0 is cleaned up, 3 discarded, the next begins at 3"; "the clock is read: 3";
        "process 1.1 begins"; "process 1.1 runs its first instruction";
        "process 1.1 registers timer 8, due at 4";
        "process 1.1 opens reply target 4.3 with token 9";
        "process 1.1 opens reply target 5.4 with token 10";
        "process 1.1 sends " ^ targets ~first:3 ^ " to Services.peer";
        "process 0.0 receives " ^ targets ~first:3;
        "process 0.0 answers reply target 4.3 with 01 00 00 00";
        "process 1.1 receives 01 00 00 00 as the answer of token 9"; "ready: 0, 1" ];
  ]

(* ---- A halt ---- *)

(* [spent] has one restart; a process that waits, one that could go on and one that
   waits to restart are beside it. *)
let beside =
  app
    (restarting ~limit:1 ~on:"on_exit" "other" ^ class_ "waits" ^ restarting ~limit:1 "spent"
   ^ class_ "goes")
    "fun other () = ()\nfun spent () = ignore (1 div 0)\n\
     fun waits ((), self : int Process.mailbox) = ignore (Process.receive self)\n\
     fun goes ((), self : int Process.mailbox) : unit =\n\
     (ignore (Service.send (Services.waits, 3)); goes ((), self))"

let until_the_halt =
  [ start 0; turn 0; clean 0; start 2; turn 2; clean 2; turn 3; observe 1; begins 2 ~at:1;
    start 2 ~at:1; turn 2 ~at:1 ]

let halted_so_far =
  [ "process 0.0 runs its first instruction"; "process 0.0 returns";
    "process 0.0 is cleaned up, 0 discarded, the next begins at 1";
    "process 2.0 runs its first instruction"; "process 2.0 " ^ faulted;
    "process 2.0 is cleaned up, 0 discarded, the next begins at 1";
    "process 3.0 sends 03 00 00 00 to Services.waits"; "the clock is read: 1";
    "process 2.1 begins"; "process 2.1 runs its first instruction"; "process 2.1 " ^ faulted ]

let halts =
  [
    runs "a halt ends the live processes in the order of their slots, and cancels a restart" beside
      (until_the_halt @ [ halt 1; halt 3; clean 1; clean 2 ~at:1; clean 3 ])
      (halted_so_far
      @ [ "process 1.0 is ended by the halt of its app";
          "process 3.0 is ended by the halt of its app"; "process 1.0 is cleaned up, 1 discarded";
          "process 2.1 is cleaned up, 0 discarded"; "process 3.0 is cleaned up, 0 discarded";
          "quiet" ]);
    runs "nothing goes before the ends that a halt owes" beside (until_the_halt @ [ turn 3 ])
      (halted_so_far @ [ "choice 11: app halted" ]);
    runs "nor does a cleanup" beside
      (until_the_halt @ [ clean 2 ~at:1 ])
      (halted_so_far @ [ "choice 11: not owed" ]);
    runs "a later slot is not halted first" beside (until_the_halt @ [ halt 3 ])
      (halted_so_far @ [ "choice 11: not owed" ]);
    runs "a wait that a halt canceled never ends" beside
      (until_the_halt @ [ halt 1; halt 3; observe 9; begins 0 ~at:1 ])
      (halted_so_far
      @ [ "process 1.0 is ended by the halt of its app";
          "process 3.0 is ended by the halt of its app"; "the clock is read: 9";
          "choice 14: not owed" ]);
    runs "a halt ends a process that has yet to run"
      (app
         (restarting "first" ^ restarting ~limit:1 "second")
         "fun first () = ignore (1 div 0)\nfun second () = ignore (1 div 0)")
      [ start 1; turn 1; clean 1; observe 1; begins 1 ~at:1; start 1 ~at:1; turn 1 ~at:1; halt 0;
        start 0 ]
      [ "process 1.0 runs its first instruction"; "process 1.0 " ^ faulted;
        "process 1.0 is cleaned up, 0 discarded, the next begins at 1"; "the clock is read: 1";
        "process 1.1 begins"; "process 1.1 runs its first instruction"; "process 1.1 " ^ faulted;
        "process 0.0 is ended by the halt of its app"; "choice 8: not owed" ];
    (* The restart of slot 0 is decided, and its cleanup comes after the halt. *)
    runs "a halt cancels the restart that a cleanup has yet to reach"
      (app
         (restarting "first" ^ restarting ~limit:1 "second")
         "fun first () = ignore (1 div 0)\nfun second () = ignore (1 div 0)")
      [ start 1; turn 1; clean 1; observe 1; begins 1 ~at:1; start 1 ~at:1; start 0; turn 0;
        turn 1 ~at:1; clean 0; clean 1 ~at:1 ]
      [ "process 1.0 runs its first instruction"; "process 1.0 " ^ faulted;
        "process 1.0 is cleaned up, 0 discarded, the next begins at 1"; "the clock is read: 1";
        "process 1.1 begins"; "process 1.1 runs its first instruction";
        "process 0.0 runs its first instruction"; "process 0.0 " ^ faulted;
        "process 1.1 " ^ faulted; "process 0.0 is cleaned up, 0 discarded";
        "process 1.1 is cleaned up, 0 discarded"; "quiet" ];
  ]

(* ---- Every order ---- *)

(* A server that ends at its first message, whatever it is, and has one restart;
   a client that sends it two and asks for one answer; and a timer of its own. *)
let raced =
  app
    (class_ "client" ~more:"registrations = 1" ^ restarting ~limit:1 "server" ~more:"registrations = 1")
    "datatype asked = Told of int | Asked of int Reply.replyTo\n\
     fun server ((), self : asked Process.mailbox) =\n\
     let val _ = Process.sendAfter (self, Time.fromMilliseconds 1, Told 9)\n\
     in case Process.receive self of\n\
     Told _ => ignore (1 div 0)\n\
     | Asked back => (ignore (Reply.send (back, 1)); ignore (1 div 0)) end\n\
     fun client ((), self : int Process.mailbox) =\n\
     let val {replyTo, ...} = Reply.expect self\n\
     in ignore (Service.send (Services.server, Told 1));\n\
     ignore (Service.send (Services.server, Asked replyTo)) end"

(* Each run to its end, or to where it sleeps past [last_clock]. *)
let every_run app ~last_clock =
  let rec extend clock reversed =
    let run = App_run.run app (List.rev reversed) in
    let later =
      if clock < last_clock then extend (clock + 1) (observe (clock + 1) :: reversed) else []
    in
    match run.ending with
    | Quiet _ -> [ run ]
    | Sleeps _ -> if clock = last_clock then [ run ] else later
    | Schedule_ended { ready; due; owed } ->
        let acts = List.map (fun process -> App_run.Turn { process; supplied = Nothing }) ready in
        let fires =
          List.map
            (fun ({ owner; token } : App_run.timer) -> App_run.Fire { process = owner; token })
            due
        in
        List.concat_map (fun choice -> extend clock (choice :: reversed)) (acts @ fires @ owed)
        @ later
    | Misfit _ | Evaluation_stopped _ -> Alcotest.fail (App_fixture.ending_text run.ending)
  in
  extend 0 []

(* What reached the server's slot in one run, told from its events alone: each
   message, firing or, to the client, answer is received by the process that it
   reached or counted by that one's cleanup, and by no other. *)
let check_kept (run : App_run.run) =
  let server_generation = ref 0 and waiting = ref 0 in
  let is_server ({ slot; _ } : Value.address) = slot = 1 in
  let act (process : Value.address) : App_run.act -> unit = function
    | Sent { destination = To_service _; sent = Delivered _ } -> incr waiting
    | Received _ | Received_from_timer _ ->
        Alcotest.(check int) "the receiver" !server_generation process.generation;
        decr waiting
    | Sent { destination = To_service _ | To_process _; sent = Delivered _ | Refused _ }
    | Expected _ | Replied _ | Received_answer _ | Received_signal _ | Gave_up | Removed_marker
    | Made_instant _ | Slept | Called _ | Opened _ | Closed _ | Registered _ | Watched _
    | Canceled _ | Looked_up _ | Returned | Faulted _ ->
        ()
  in
  let step (event : App_run.event) =
    match event with
    | Acted { process; act = acted } -> act process acted
    | Fired _ -> incr waiting
    | Cleaned { process; discarded; _ } when is_server process ->
        Alcotest.(check int) "what the cleanup counts" !waiting discarded;
        waiting := 0
    | Began process ->
        Alcotest.(check int) "the next generation" (!server_generation + 1) process.generation;
        server_generation := process.generation
    | Observed _ | Signaled _ | Started _ | Cleaned _ | Halted _ -> ()
  in
  List.iter step run.events

let every_order () =
  let runs = every_run (raced ()) ~last_clock:2 in
  List.iter check_kept runs;
  let some what text =
    let says run = List.exists (String.equal text) (text_of run) in
    if not (List.exists says runs) then Alcotest.failf "no order has %s" what
  in
  some "a message to a server that ended" "process 0.0 is refused a send to Services.server: Closed";
  some "a message discarded" "process 1.0 is cleaned up, 1 discarded, the next begins at 1";
  some "a message and a firing discarded" "process 1.0 is cleaned up, 2 discarded, the next begins at 2";
  some "a client that the halt ends" "process 0.0 is ended by the halt of its app";
  some "an answer to an ended client" "process 1.1 is refused an answer to reply target 0.1: Closed";
  some "an answer that nobody received" "process 0.0 is cleaned up, 1 discarded"

(* ---- A recorded run compared ---- *)

let recorded_choices = the_end @ [ clean 1; observe 1; begins 1 ~at:1; turn 0 ]

(* The verdict on the record of a run of [kept_address], cut at its end, with the
   event of the number [at] replaced by [events]. *)
let compares name ?(choices = recorded_choices) ~at events expected =
  Alcotest.test_case name `Quick (fun () ->
      let app = kept_address () in
      let recorded = (App_run.run app choices).events in
      let changed = List.concat (List.mapi (fun i event -> if i = at then events else [ event ]) recorded) in
      Alcotest.(check string)
        "the verdict" expected
        (App_run.describe_verdict (App_run.compare app { events = changed; whole = false })))

let cleaned ?(discarded = 1) begins_at =
  App_run.Cleaned { process = process 1; discarded; begins_at }

let closed : App_run.event =
  Acted { process = process 0; act = Sent { destination = To_process (process 1); sent = Refused Closed } }

let differs_at_the_cleanup text =
  Printf.sprintf
    "differs at event 8: recorded: process 1.0 is cleaned up, %s; evaluated: process 1.0 is cleaned \
     up, 1 discarded, the next begins at 1"
    text

let compared =
  [
    compares "the same run" ~at:11 [ closed ] "agrees as far as the record goes";
    compares "another wait" ~at:8 [ cleaned (Some 2) ]
      (differs_at_the_cleanup "1 discarded, the next begins at 2");
    compares "no restart" ~at:8 [ cleaned None ] (differs_at_the_cleanup "1 discarded");
    compares "another count" ~at:8
      [ cleaned ~discarded:0 (Some 1) ]
      (differs_at_the_cleanup "0 discarded, the next begins at 1");
    compares "an address that names the next process" ~at:11
      [ Acted
          { process = process 0;
            act = Sent { destination = To_process (process 1); sent = Delivered "\005\000\000\000" } } ]
      "differs at event 11: recorded: process 0.0 sends 05 00 00 00 to process 1.0; evaluated: \
       process 0.0 is refused a send to process 1.0: Closed";
    compares "a beginning with no wait" ~at:9 []
      "differs at event 9: recorded: process 1.1 begins; evaluated: nothing of the kind is due to \
       happen";
    compares "the generation that ended" ~at:10 [ Began (process 1) ]
      "differs at event 10: recorded: process 1.0 begins; evaluated: nothing of the kind is due to \
       happen";
    compares "a halt that nothing asked for" ~at:8 [ Halted (process 0) ]
      "differs at event 8: recorded: process 0.0 is ended by the halt of its app; evaluated: nothing \
       of the kind is due to happen";
  ]

(* The fault is the record's to say, and what follows it is derived. *)
let resource_fault =
  Alcotest.test_case "a resource fault, and the restart after it" `Quick (fun () ->
      let app = failing ~limit:1 () () in
      let { events; ending } : App_run.run =
        App_run.run app
          [ start 0; turn 0 ~supplied:(Resource_fault Stack_limit); clean 0; observe 1;
            begins 0 ~at:1; start 0 ~at:1; turn 0 ~at:1; clean 0 ~at:1 ]
      in
      Alcotest.(check string) "the ending" "quiet" (App_fixture.ending_text ending);
      Alcotest.(check string)
        "the verdict" "agrees as far as the record goes"
        (App_run.describe_verdict (App_run.compare app { events; whole = true })))

(* A record that says the app was quiet, where something is still to happen. *)
let quiet_too_early name choices expected =
  Alcotest.test_case name `Quick (fun () ->
      let app = fails () in
      let { events; _ } : App_run.run = App_run.run app choices in
      Alcotest.(check string)
        "the verdict"
        ("differs at event " ^ string_of_int (List.length choices)
       ^ ": recorded: nothing happens again; evaluated: " ^ expected)
        (App_run.describe_verdict (App_run.compare app { events; whole = true })))

let too_early =
  [
    quiet_too_early "before the first instruction" [] "process 0.0 is to run its first instruction";
    quiet_too_early "before a cleanup" [ start 0; turn 0 ] "process 0.0 is to be cleaned up";
    quiet_too_early "while a slot waits" [ start 0; turn 0; clean 0 ] "something happens at 1";
    quiet_too_early "once the wait is over"
      [ start 0; turn 0; clean 0; observe 1 ]
      "process 0.1 is to begin";
  ]

let () =
  Alcotest.run "app restart"
    [ ("one slot", one_slot); ("refused", refused); ("others", others); ("mailboxes", mailboxes);
      ("halts", halts);
      ("orders", [ Alcotest.test_case "an end against a send, a timer and an answer" `Quick every_order ]);
      ("a recorded run", compared @ [ resource_fault ]); ("a record that is quiet too early", too_early) ]
