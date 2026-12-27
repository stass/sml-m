(* The steps on mailboxes and addresses: the code of small programs as their
   listings show it, the mailbox of each class in the image, and what a build
   refuses.  What the programs mean is the evaluator's to say (test_app_run). *)

let class_ ?(start = 1) ?(slots = max 1 start) ?mailbox_bytes ?registrations name entry =
  let count key = Option.fold ~none:"" ~some:(Printf.sprintf "%s = %d\n" key) in
  App_fixture.process_class
    (Printf.sprintf
       "name = \"%s\"\nentry = \"%s\"\nstart = %d\nslots = %d\nstack_bytes = 1024\n\
        heap_space_bytes = 1024\nscratch_bytes = 0\n%s%s"
       name entry start slots
       (count "mailbox_bytes" mailbox_bytes) (count "registrations" registrations))

let build ?(options = Driver.chosen) classes text =
  match
    Driver.app options ~kinds:(Basis.kinds ()) ~libraries:(Libraries.none []) ~manifest:{ max_message_bytes = 64; classes; devices = App_fixture.no_devices; bluetooth = App_fixture.no_bluetooth; libraries = App_fixture.no_libraries; app = App_fixture.no_table } ~path:"p.sml" text
  with
  | Ok built -> Ok built
  | Error (Refused refused) -> Error (Driver.texts refused)
  | Error (Internal text) -> Alcotest.fail ("internal error: " ^ text)

let built ?options classes text =
  match build ?options classes text with
  | Ok built -> built
  | Error texts -> Alcotest.fail (String.concat "\n" texts)

(* The instructions of the listing's code, one line each, with the class of a
   service that the instruction names; a function's line gives its name. *)
let code built =
  let listing =
    match Driver.listing built with
    | Ok text -> String.split_on_char '\n' text
    | Error _ -> Alcotest.fail "no listing"
  in
  let rec from = function
    | "code" :: rest -> rest
    | _ :: rest -> from rest
    | [] -> Alcotest.fail "a listing without code"
  in
  let rec shown = function
    | "placement" :: _ | [] -> []
    | line :: rest when String.starts_with ~prefix:"function" line ->
        List.nth (String.split_on_char ' ' line) 2 :: shown rest
    | line :: rest ->
        let parts = String.split_on_char ';' line in
        let head = List.hd parts in
        let instruction = String.trim (String.sub head 24 (String.length head - 24)) in
        let service =
          match parts with [ _; _; service ] -> [ String.trim service ] | _ -> []
        in
        String.concat "  " (("  " ^ instruction) :: service) :: shown rest
  in
  shown (from listing)

let golden ?options name classes text expected =
  Alcotest.test_case name `Quick (fun () ->
      Alcotest.(check (list string)) "the code" expected (code (built ?options classes text)))

let refused name classes text expected =
  Alcotest.test_case name `Quick (fun () ->
      Alcotest.(check (list string))
        "the diagnostics" expected
        (match build classes text with Ok _ -> [] | Error texts -> texts))

let ring = 64
(* A mailbox of byte strings needs room for the longest that a message holds. *)
let one = [ class_ "one" "main" ~mailbox_bytes:1024 ]

(* A class of two processes between the two services: a service's number is not
   its class's place in the table. *)
let ping_classes =
  [ class_ "asker" "ask" ~mailbox_bytes:ring;
    class_ "idle" "idle" ~start:2;
    class_ "player" "play" ~mailbox_bytes:ring ]

let ping =
  "datatype ball = Ping of int Process.pid | Stop\n\
   fun play ((), self : ball Process.mailbox) =\n\
   case Process.receive self of\n\
   Ping from => (ignore (Process.send (from, 1)); play ((), self))\n\
   | Stop => ()\n\
   fun ask ((), self : int Process.mailbox) =\n\
   case Service.send (Services.player, Ping (Process.self self)) of\n\
   Ok () => ignore (Process.receive self)\n\
   | Err Process.Full => ask ((), self)\n\
   | Err _ => ()\n\
   fun idle () = ()"

let loop =
  "fun main ((), self : bytes Process.mailbox) =\n\
   let fun go (kept, n) =\n\
   let val next = Process.receive self in\n\
   if Bytes.length next = 0 then n + Bytes.length kept else go (next, n + 1) end\n\
   in ignore (go (Process.receive self, 0)) end"

let in_region =
  "fun main ((), self : bytes Process.mailbox) =\n\
   ignore (region r limit 512 in Bytes.length (Process.receiveIn (r, self)) end)"

let found =
  "fun main ((), self : int Process.mailbox) =\n\
   case Service.whereis Services.one of\n\
   NONE => ()\n\
   | SOME address => if address = Process.self self then () else ignore (Process.send (address, 2))"

let goldens =
  [
    golden "a spawn and its answers"
      [ class_ "one" "main"; class_ "work" "work" ~start:0 ~slots:2 ]
      "fun work (n : int, inbox) = ignore (n + Process.receive inbox)\n\
       fun main ((), _) =\n\
       case Process.spawn (work, 7) of\n\
       Ok pid => ignore (Process.send (pid, 1))\n\
       | Err Process.NoSlot => ()\n\
       | Err Process.ArgTooLarge => ignore (1 div 0)"
      [ "main.0:";
        "  LI r0,1";
        "  LI r3,7";
        "  SPAWN r0,r3,0";
        "  JEQI r0,0,+39";
        "  JEQI r0,1,+47";
        "  LI r0,1";
        "  LI r1,1";
        "  LI r2,0";
        "  MOV r3,r0";
        "  MOV r4,r1";
        "  MOV r5,r2";
        "  JEQI r3,0,+45";
        "  JMP +90";
        "  LI r3,0";
        "  MOV r4,r1";
        "  MOV r5,r2";
        "  JMP -18";
        "  LI r0,1";
        "  LI r1,0";
        "  LI r2,0";
        "  MOV r3,r0";
        "  MOV r4,r1";
        "  MOV r5,r2";
        "  JMP -42";
        "  MOV r0,r4";
        "  MOV r1,r5";
        "  LI r2,1";
        "  SEND r0,r2,0";
        "  JEQI r0,0,+15";
        "  JEQI r0,1,+10";
        "  JEQI r0,2,+5";
        "  RET r0,0";
        "  RET r0,0";
        "  LI r0,1";
        "  LI r1,0";
        "  DIV r0,r1";
        "  RET r0,0";
        "  JEQI r4,0,-17";
        "  JMP -19";
        "work.1:";
        "  RECV r1,0";
        "  ADDO r0,r1";
        "  RET r0,0" ];
    golden "ping-pong" ping_classes ping
      [ "ask.0:";
 "  SELF r0";
 "  LI r2,0";
 "  MOV r3,r0";
 "  MOV r4,r1";
 "  LI r5,1";
 "  MOV r6,r2";
 "  MOV r7,r3";
 "  MOV r8,r4";
 "  SENDS r5,r6,0  service player";
 "  JEQI r5,0,+31";
 "  JEQI r5,1,+37";
 "  JEQI r5,2,+43";
 "  LI r0,1";
 "  LI r1,2";
 "  JEQI r0,0,+41";
 "  JMP +43";
 "  LI r0,0";
 "  LI r1,0";
 "  JMP -16";
 "  LI r0,1";
 "  LI r1,0";
 "  JMP -27";
 "  LI r0,1";
 "  LI r1,1";
 "  JMP -38";
 "  RECV r0,1";
 "  RET r0,0";
 "  JEQI r1,0,-101";
 "  RET r0,0";
 "idle.1:";
 "  RET r0,0";
 "play.2:";
 "  RECV r0,0";
 "  JEQI r0,0,+8";
 "  JMP +36";
 "  MOV r3,r1";
 "  MOV r4,r2";
 "  LI r5,1";
 "  SEND r3,r5,1";
 "  JEQI r3,0,-27";
 "  JEQI r3,1,-32";
 "  JEQI r3,2,-37";
 "  JMP -42";
 "  RET r0,0" ];
    golden "timers"
      [ class_ "one" "main" ~mailbox_bytes:1024 ~registrations:3 ]
      "fun main ((), self : int Process.mailbox) =\n\
       let val every = Process.sendEvery (self, Time.fromMicroseconds 500, 7)\n\
       in ignore (Process.sendAfter (self, Time.fromMicroseconds 500, 8));\n\
       ignore (Process.receive self); Process.cancel every end"
      [ "main.0:";
        "  LI r0,500";
        "  LI r1,0";
        "  LI r2,1";
        "  LI r3,7";
        "  TIMER r0,r3,0";
        "  LI r1,500";
        "  LI r2,0";
        "  LI r3,0";
        "  LI r4,8";
        "  TIMER r1,r4,0";
        "  RECV r1,0";
        "  CANCEL r0";
        "  RET r0,0" ];
    golden "a timer whose message has no word"
      [ class_ "one" "main" ~mailbox_bytes:1024 ~registrations:1 ]
      "fun main ((), self : unit Process.mailbox) =\n\
       ignore (Process.sendEvery (self, Time.fromMicroseconds 500, ()))"
      [ "main.0:";
        "  LI r0,500";
        "  LI r1,0";
        "  LI r2,1";
        "  TIMER r0,r0,0";
        "  RET r0,0" ];
    golden "a receive in a loop" one loop
      [ "main.0:";
        "  RESERVE 18";
        "  RECV r0,0";
        "  LI r0,0";
        "  RESERVE 18";
        "  RECV r3,0";
        "  MOV r1,r5";
        "  SHR r1,3";
        "  JEQI r1,0,+16";
        "  ADDOI r0,r0,1";
        "  MOV r2,r5";
        "  JMP -26";
        "  SHR r2,3";
        "  ADDO r0,r2";
        "  RET r0,0" ];
    golden "a receive into a region" one in_region
      [ "main.0:";
        "  LI r0,512";
        "  ENTER r0";
        "  RECVR r0,0";
        "  SHR r2,3";
        "  LEAVE";
        "  RET r0,0" ];
    golden "a server found by its service, and addresses compared" one found
      [ "main.0:";
 "  LI r0,0";
 "  WHEREIS r1,r0  service one";
 "  JEQI r1,0,+8";
 "  JMP +6";
 "  RET r0,0";
 "  SELF r0";
 "  XOR r0,r2";
 "  XOR r1,r3";
 "  OR r0,r1";
 "  JEQI r0,0,+38";
 "  MOV r4,r2";
 "  MOV r5,r3";
 "  LI r6,2";
 "  SEND r4,r6,0";
 "  JEQI r4,0,+15";
 "  JEQI r4,1,+10";
 "  JEQI r4,2,+5";
 "  RET r0,0";
 "  RET r0,0" ] ]

(* The slots that the collections before the receives keep: both parts of the
   message that lives across the second wait, and none of where it came from. *)
let roots () =
  let text =
    "fun main ((), self : (string * string) Process.mailbox) =\n\
     let val (a, b) = Process.receive self val (c, d) = Process.receive self in\n\
     ignore (a ^ b ^ c ^ d) end"
  in
  let listing =
    match Driver.listing (built one text) with
    | Ok text -> String.split_on_char '\n' text
    | Error _ -> Alcotest.fail "no listing"
  in
  let kept line =
    let line = String.trim line in
    if String.starts_with ~prefix:"reserve" line then Some line else None
  in
  match List.filter_map kept listing with
  | first :: second :: _ ->
      Alcotest.(check (list string)) "the roots"
        [ "reserve 20 roots {}"; "reserve 20 roots {0, 3}" ]
        [ first; second ]
  | [ _ ] | [] -> Alcotest.fail "no two reservations"

(* The words of where a message came from are the receive's own: the three slots
   free below a live value, the length read, are too few for a message of one
   word. *)
let origin () =
  let text =
    "fun main ((), self : int Process.mailbox) =\n\
     let val me = Process.self self val n = Array.length (Array.array (3, 0)) in\n\
     ignore (Process.send (me, 1)); ignore (100 div (n + Process.receive self)) end"
  in
  let options = { Driver.chosen with lengths = Read_each_time } in
  Alcotest.(check (list string))
    "the receive" [ "RECV r3,0" ]
    (List.filter
       (String.starts_with ~prefix:"RECV")
       (List.map String.trim (code (built ~options one text))))

(* The figures [fields] of each class entry of the image of [text]. *)
let class_entries classes text fields =
  let image =
    match Driver.image (built classes text) with
    | Ok image -> image
    | Error _ -> Alcotest.fail "no image"
  in
  let word at = Int32.to_int (String.get_int32_le image at) in
  let entry found index =
    let base = found + (index * Image.process_class_size) in
    List.map (fun (field : Image.field) -> word (base + field.offset)) fields
  in
  (* The table is where the entries' stacks, heaps and rings stand. *)
  let rec table at =
    if word (at + 4) = 1024 && word (at + 8) = 1024
       && word (at + Image.process_class_size + 4) = 1024 then at
    else table (at + 4)
  in
  List.init (List.length classes) (entry (table 0))

(* One more than the descriptor that each class's receive names, and the ring. *)
let mailboxes () =
  Alcotest.(check (list (list int))) "the mailboxes" [ [ 2; ring ]; [ 0; 0 ]; [ 1; ring ] ]
    (class_entries ping_classes ping
       Image.[ process_class_mailbox; process_class_mailbox_bytes ])

(* A spawned class states its argument, a unit here, which takes room in the ring:
   beside messages that are larger, and alone where the processes take no message,
   in the least ring or in a stated one.  The argument is of the type of [idle]'s
   messages, which no operation names, so the class has no mailbox all the same. *)
let arguments () =
  let text =
    "fun main ((), self : int Process.mailbox) = ignore (Process.receive self)\n\
     fun worker ((), self : int Process.mailbox) = ignore (Process.receive self)\n\
     fun idle ((), _ : unit Process.mailbox) = ()\n\
     fun plain () = ()"
  in
  let spawned = class_ ~start:0 in
  let entries classes =
    class_entries classes text
      Image.[ process_class_mailbox; process_class_argument; process_class_mailbox_bytes ]
  in
  let least = Image.record_framing_bytes in
  Alcotest.(check (list (list int))) "the arguments"
    [ [ 2; 0; 512 ]; [ 2; 1; 512 ]; [ 0; 1; least ]; [ 0; 1; least ]; [ 0; 1; 40 ] ]
    (entries
       [ class_ "main" "main"; spawned ~slots:3 "worker" "worker"; spawned "idle" "idle";
         spawned "plain" "plain"; spawned ~mailbox_bytes:40 "roomy" "plain" ]);
  match build [ class_ "main" "main"; spawned ~mailbox_bytes:8 "idle" "idle" ] text with
  | Ok _ -> Alcotest.fail "a ring that is short for the argument was built"
  | Error texts ->
      Alcotest.(check (list string)) "the refusal"
        [ "p.toml:9:1: [[process]] mailbox_bytes is 8, and the class needs 12, for the argument of a \
           spawned process" ]
        texts

(* The same build twice, and with each optional choice off. *)
let both_ways () =
  List.iter
    (fun (name, classes, text) ->
      List.iter
        (fun options -> ignore (built ~options classes text))
        [ { Driver.chosen with closures = Keep_closures };
          { Driver.chosen with calls = Keep_calls; first_tests = Test_in_callee };
          { Driver.chosen with coalescing = Keep_moves; branches = Compare_then_branch } ];
      let sections options = Driver.sections (built ~options classes text) in
      Alcotest.(check bool) name true (sections Driver.chosen = sections Driver.chosen))
    [ ("ping", ping_classes, ping); ("loop", one, loop); ("found", one, found) ]

(* The program with functions as code asks for its messages' descriptors at its
   own instances: a message operation under a function given as code. *)
let as_code () =
  let text =
    "fun each (f, n) = if n = 0 then () else (f n; each (f, n - 1))\n\
     fun main ((), self : (int * bytes) Process.mailbox) =\n\
     let val me = Process.self self val tag = Bytes.fromList [0w1 : u8] in\n\
     each (fn i => ignore (Process.send (me, (i, tag))), 3);\n\
     each (fn _ => ignore (Process.receive self), 3) end"
  in
  let given = built one text in
  Alcotest.(check bool) "functions as code" true (Driver.gives_code given);
  let sends built =
    List.sort_uniq String.compare
      (List.filter_map
         (fun line ->
           match String.split_on_char ' ' (String.trim line) with
           | ("SEND" | "RECV") :: operands ->
               let operands = String.split_on_char ',' (String.concat "" operands) in
               Some (List.nth operands (List.length operands - 1))
           | _ -> None)
         (code built))
  in
  let written = built ~options:{ Driver.chosen with closures = Keep_closures } one text in
  Alcotest.(check (list string)) "one descriptor" [ "0" ] (sends given);
  Alcotest.(check (list string)) "the same as written" (sends written) (sends given)

(* The descriptors of a program with functions as code name its own instances of
   the datatypes, which it numbers in another order than the program as written:
   the shape that a descriptor states is that of the objects the code builds. *)
let own_datatypes () =
  let text =
    "datatype a = A1 of int * int * int * int | A2 of int * int * int * int * int\n\
     datatype b = B1 of int * int * int * int * int * int | B2 of bytes * bytes * int\n\
     fun toB (p : b Process.pid option, m) =\n\
     case p of NONE => () | SOME p => ignore (Process.send (p, m))\n\
     fun toA (p : a Process.pid option, m) =\n\
     case p of NONE => () | SOME p => ignore (Process.send (p, m))\n\
     fun first (x, y) = x\n\
     fun each (n, f) = if n = 0 then 0 else f n + each (n - 1, f)\n\
     fun g (m : b) (i : int) = (toB (NONE, m); i)\n\
     fun main ((), self : int Process.mailbox) =\n\
     let val k = Process.receive self in\n\
     ignore (each (first (k, fn (x : a) => 1), g (B1 (1, 2, 3, 4, 5, k))));\n\
     ignore (each (first (k, A1 (1, 2, 3, 4)), g (B1 (1, 2, 3, 4, 5, k))));\n\
     toA (NONE, A1 (1, 2, 3, k))\n\
     end"
  in
  let built = built one text in
  Alcotest.(check bool) "functions as code" true (Driver.gives_code built);
  let last_word line = List.hd (List.rev (String.split_on_char ' ' line)) in
  let stated =
    match Driver.listing built with
    | Error _ -> Alcotest.fail "no listing"
    | Ok listing ->
        List.find_map
          (fun line ->
            if String.starts_with ~prefix:"0 A1: object, shape " (String.trim line) then
              Some (last_word line)
            else None)
          (String.split_on_char '\n' listing)
  in
  (* The last object the entry builds is the message sent last, an A1. *)
  let allocated =
    List.fold_left
      (fun found line ->
        if String.starts_with ~prefix:"ALLOC " (String.trim line) then
          Some (List.hd (List.rev (String.split_on_char ',' line)))
        else found)
      None (code built)
  in
  Alcotest.(check (option string)) "the shape of A1" allocated stated

(* Each receive reserves the room of one message, so a program that drops each
   needs no more than that. *)
let successive () =
  let text =
    "fun main ((), self : bytes Process.mailbox) =\n\
     (ignore (Process.receive self); ignore (Process.receive self))"
  in
  Alcotest.(check (list string))
    "the reservations"
    [ "RESERVE 18"; "RECV r0,0"; "RESERVE 18"; "RECV r0,0" ]
    (List.filteri (fun index _ -> index > 0 && index < 5)
       (List.map String.trim (code (built one text))))

(* An operation as a value, under an alias and applied is one step. *)
let forms () =
  let text use =
    Printf.sprintf
      "val alias = Process.send\n\
       fun main ((), self : int Process.mailbox) = ignore (%s (Process.self self, 7))" use
  in
  let count use =
    List.length
      (List.filter
         (fun line -> String.starts_with ~prefix:"SEND " (String.trim line))
         (code (built one (text use))))
  in
  List.iter
    (fun use -> Alcotest.(check int) use 1 (count use))
    [ "Process.send"; "alias"; "(fn f => f) Process.send"; "(let val f = Process.send in f end)" ]

let refusals =
  let receives = "fun main ((), self : int Process.mailbox) = ignore (Process.receive self)" in
  let receives_bytes =
    "fun main ((), self : bytes Process.mailbox) = ignore (Process.receive self)" in
  let main ?mailbox_bytes ?registrations () =
    [ class_ "one" "main" ?mailbox_bytes ?registrations ]
  in
  [
    refused "no ring stated for a mailbox in use" (main ()) receives [];
    refused "a ring below the largest record" (main ~mailbox_bytes:12 ()) receives
      [ "p.toml:9:1: [[process]] mailbox_bytes is 12, and the mailbox needs 16, for its \
         largest message" ];
    refused "a ring of the largest record" (main ~mailbox_bytes:16 ()) receives [];
    refused "a ring of the message limit, below the type's largest"
      (main ~mailbox_bytes:76 ()) receives_bytes [];
    refused "a ring below the message limit" (main ~mailbox_bytes:72 ()) receives_bytes
      [ "p.toml:9:1: [[process]] mailbox_bytes is 72, and the mailbox needs 76, for \
         its largest message" ];
    refused "no ring stated for registrations" (main ~registrations:2 ()) receives [];
    refused "a ring a marker short" (main ~mailbox_bytes:20 ~registrations:2 ()) receives
      [ "p.toml:9:1: [[process]] mailbox_bytes is 20, and the mailbox needs 24, for \
         its largest message and the markers of 2 registrations" ];
    refused "a ring with its markers" (main ~mailbox_bytes:24 ~registrations:2 ()) receives [];
    refused "registrations not stated where the program registers"
      [ class_ "one" "one" ~mailbox_bytes:16; class_ "two" "two" ~mailbox_bytes:16;
        class_ "three" "three" ~mailbox_bytes:20 ~registrations:0 ]
      "fun one ((), self : int Process.mailbox) =\n\
       ignore (Process.sendAfter (self, Time.fromSeconds 1, 1))\n\
       fun two ((), self : bool Process.mailbox) = ignore (Process.receive self)\n\
       fun three ((), self : int Process.mailbox) = ignore (Process.receive self)"
      [ "p.toml:9:1: [[process]] mailbox_bytes is 16, and the mailbox needs 32, for its largest \
         message and the markers of 4 registrations, as many as a class has that states none: \
         write mailbox_bytes = 32, or add registrations = COUNT, the most timers, monitors, reply \
         targets and watches of devices that a process of it holds at once" ];
    refused "registrations not stated where the program opens a target" (main ~mailbox_bytes:16 ())
      "fun main ((), self : int Process.mailbox) = ignore (Reply.expect self)"
      [ "p.toml:9:1: [[process]] mailbox_bytes is 16, and the mailbox needs 32, for its largest \
         message and the markers of 4 registrations, as many as a class has that states none: \
         write mailbox_bytes = 32, or add registrations = COUNT, the most timers, monitors, reply \
         targets and watches of devices that a process of it holds at once" ];
    refused "a cancellation alone" (main ~mailbox_bytes:16 ())
      "fun main ((), self : int Process.mailbox) =\n\
       let fun stop NONE = () | stop (SOME t) = Process.cancel t in\n\
       ignore (Process.receive self); stop NONE end" [];
    refused "registrations for a mailbox never used" (main ~registrations:2 ())
      "fun main ((), _ : int Process.mailbox) = ()" [];
    refused "registrations of a unit entry" (main ~registrations:1 ()) "fun main () = ()"
      [ "p.toml:9:1: [[process]] registrations: the entry of the class takes no mailbox, \
         which a registration delivers to" ];
    refused "a ring for a unit entry" (main ~mailbox_bytes:16 ()) "fun main () = ()"
      [ "p.toml:9:1: [[process]] mailbox_bytes: the entry of the class takes no mailbox" ];
    refused "a ring for a mailbox never used" (main ~mailbox_bytes:16 ())
      "fun main ((), _ : int Process.mailbox) = ()" [];
    refused "a wait where none may be" one
      "@nosuspend fun next (m : int Process.mailbox) = Process.receive m\n\
       fun main ((), self) = ignore (next self)"
      [ "p.sml:1:1: next is annotated @nosuspend, but next -> a receive waits at \
         p.sml:1:49" ];
    refused "a sleep where no wait may be" one
      "@nosuspend fun rest () = Process.sleep (Time.fromSeconds 1)\n\
       fun main ((), _ : int Process.mailbox) = rest ()"
      [ "p.sml:1:1: rest is annotated @nosuspend, but rest -> sleep -> a sleep waits at \
         basis/process.sml:196:9" ];
    refused "a received message that leaves its region" one
      "fun main ((), self : bytes Process.mailbox) =\n\
       ignore (region r limit 512 in Process.receiveIn (r, self) end)"
      [ "p.sml:2:9: the result of this region block, the value at 2:31, borrows from the block's own region; copy that value to the heap, or to a region that encloses the block, before the block ends" ];
  ]

(* A wait by receiveUntil costs what the same loop costs written in the program:
   the code is the same, the function given is code in the loop, and the wait
   allocates nothing. *)
let wait_until () =
  let program ~loop ~wait =
    code
      (built one
         (Printf.sprintf
            "datatype message = Said of int | Stop\n\
             fun main ((), self : message Process.mailbox) =\n\
             let val instant = Time.deadline (Time.fromSeconds 1)\n\
             fun take Stop = SOME false | take (Said n) = if n = 7 then SOME true else NONE\n\
             %s\n\
             in case %s of SOME true => () | _ => ignore (1 div 0) end"
            loop wait))
  in
  let given = program ~loop:"" ~wait:"Process.receiveUntil (self, instant, take)" in
  let by_hand =
    program ~wait:"wait ()"
      ~loop:
        "fun wait () = case Process.receiveBy (self, instant) of\n\
         NONE => NONE\n\
         | SOME message => (case take message of\n\
         NONE => if Time.reached instant then NONE else wait ()\n\
         | result => result)"
  in
  Alcotest.(check (list string)) "the code" by_hand given;
  let steps prefix =
    List.length (List.filter (String.starts_with ~prefix:("  " ^ prefix)) given)
  in
  Alcotest.(check (list int)) "receives, allocations, calls" [ 1; 0; 0; 0; 0 ]
    (List.map steps [ "RECVBY"; "ALLOC"; "TRYALLOC"; "CALL"; "TAILCALL" ])

(* What a spawn costs its process beside the walk of the step: the number of the
   class, no allocation and no call, and a copy of each word of the argument that
   does not stand in the order of the argument. *)
let spawn_costs () =
  let steps argument given =
    let lines =
      code
        (built
           [ class_ "one" "main" ~mailbox_bytes:1024; class_ "work" "work" ~start:0 ~slots:2 ]
           (Printf.sprintf
              "fun work (_ : %s, _) = ()\n\
               fun main ((), self : (%s) Process.mailbox) =\n\
               let val a = Process.receive self in ignore (Process.spawn (work, %s)) end"
              argument argument given))
    in
    let rec between = function
      | line :: rest when String.starts_with ~prefix:"  RECV" line -> before rest
      | _ :: rest -> between rest
      | [] -> Alcotest.fail "a program that receives nothing"
    and before = function
      | line :: _ when String.starts_with ~prefix:"  SPAWN" line -> []
      | line :: rest -> List.hd (String.split_on_char ' ' (String.trim line)) :: before rest
      | [] -> Alcotest.fail "a program that spawns nothing"
    in
    between lines
  in
  let check what = Alcotest.(check (list string)) what in
  check "a word" [ "LI" ] (steps "int" "a");
  check "a text of three words" [ "LI" ] (steps "bytes" "a");
  check "a pair in its order" [ "LI" ] (steps "int * int" "a");
  check "a pair the other way round" [ "LI"; "MOV"; "MOV" ]
    (steps "int * int" "case a of (x, y) => (y, x)")

(* A monitor is one step, and where the program has no other registration the
   class that receives its message has the registrations of one with a timer. *)
let monitor_steps () =
  let built =
    built
      [ class_ "one" "main"; class_ "work" "work" ~start:0 ~slots:2 ]
      "fun work (n : int, _) = ignore n\n\
       fun main ((), self : int Process.mailbox) =\n\
       case Process.spawn (work, 7) of\n\
       Ok job => (Process.monitor (job, self, 5); ignore (Process.receive self))\n\
       | Err _ => ()"
  in
  let named name = List.filter (String.starts_with ~prefix:("  " ^ name)) (code built) in
  Alcotest.(check (list string)) "the step" [ "  MONITOR r0,r2,0" ] (named "MONITOR");
  Alcotest.(check (list string)) "no allocation, no call" [] (named "ALLOC" @ named "CALL");
  let listing =
    match Driver.listing built with
    | Ok text -> String.split_on_char '\n' text
    | Error _ -> Alcotest.fail "no listing"
  in
  Alcotest.(check (list string)) "the registrations" [ "registrations = 4                # default" ]
    (List.filter (String.starts_with ~prefix:"registrations") listing)

(* What a program pays that keeps the option of a receive with a deadline: of the
   origin, the words of the result in an object of its own, where that of a
   message alone lies in slots.  The object of a message with objects lies in the
   room reserved before the wait, and that of another reserves for itself. *)
let kept_option () =
  let steps ty receive =
    let text =
      Printf.sprintf
        "fun main ((), self : (%s) Process.mailbox) =\n\
         let val kept = Array.array (1, NONE) val limit = Time.deadline (Time.fromSeconds 1)\n\
         in Array.update (kept, 0, Process.%s (self, limit)); ignore (Array.length kept) end"
        ty receive
    in
    let is_counted line =
      List.exists (fun prefix -> String.starts_with ~prefix line) [ "RESERVE"; "RECVBY"; "ALLOC " ]
    in
    List.filter is_counted (List.map String.trim (code (built one text)))
  in
  let check ty receive expected =
    Alcotest.(check (list string)) (receive ^ " of " ^ ty) expected (steps ty receive)
  in
  check "u32" "receiveBy" [ "RECVBY r3,0" ];
  check "u32" "receiveFromBy" [ "RECVBY r3,0"; "RESERVE 5"; "ALLOC r8,r8,4" ];
  check "string" "receiveBy" [ "RESERVE 18"; "RECVBY r3,0" ];
  check "string" "receiveFromBy" [ "RESERVE 25"; "RECVBY r3,0"; "ALLOC r10,r10,4" ];
  check "unit" "receiveFromBy" [ "RECVBY r3,0" ]

(* A question, its wait and its answer are one step each, beside the send of the
   question, and none of them allocates: the address and the token lie in slots,
   and so does the option of a small message. *)
let question () =
  let text =
    "fun server ((), self : u32 Reply.replyTo Process.mailbox) =\n\
     ignore (Reply.send (Process.receive self, 0w7))\n\
     fun main ((), self : u32 Process.mailbox) =\n\
     let val limit = Time.deadline (Time.fromSeconds 1)\n\
     val {replyTo, token} = Reply.expect self\n\
     in ignore (Service.send (Services.server, replyTo));\n\
     case Reply.receiveBy (self, token, limit) of SOME 0w7 => () | _ => ignore (1 div 0) end"
  in
  let is_counted line =
    List.exists
      (fun prefix -> String.starts_with ~prefix line)
      [ "EXPECT"; "SEND"; "RECV"; "REPLY"; "RESERVE"; "ALLOC"; "CALL" ]
  in
  let classes =
    [ class_ "main" "main" ~mailbox_bytes:20 ~registrations:1;
      class_ "server" "server" ~mailbox_bytes:32 ]
  in
  Alcotest.(check (list string)) "the steps"
    [ "EXPECT r4"; "SENDS r8,r9,0  service server"; "RECVBY r2,1"; "RECV r0,0"; "REPLY r3,r6,1" ]
    (List.filter is_counted (List.map String.trim (code (built classes text))))

(* A receive that tells the origin is the step of one that does not, and to take
   its message alone costs nothing more. *)
let same_step () =
  let text origin =
    let from = if origin then "From" else "" in
    let of_origin = if origin then "#message " else "" in
    Printf.sprintf
      "fun main ((), self : int Process.mailbox) =\n\
       let val a = %s(Process.receive%s self)\n\
       val b = region r limit 64 in %s(Process.receive%sIn (r, self)) + 1 end\n\
       in ignore (a div b) end"
      of_origin from of_origin from
  in
  Alcotest.(check (list string)) "the code" (code (built one (text false)))
    (code (built one (text true)))

let () =
  Alcotest.run "message steps"
    [ ("code", goldens);
      ( "programs",
        [ Alcotest.test_case "the roots across a wait" `Quick roots;
          Alcotest.test_case "the words of the origin" `Quick origin;
          Alcotest.test_case "what a kept option costs" `Quick kept_option;
          Alcotest.test_case "what a spawn costs" `Quick spawn_costs;
          Alcotest.test_case "a monitor" `Quick monitor_steps;
          Alcotest.test_case "a question and its answer" `Quick question;
          Alcotest.test_case "one step for both forms" `Quick same_step;
          Alcotest.test_case "the mailboxes in the image" `Quick mailboxes;
          Alcotest.test_case "the arguments in the image" `Quick arguments;
          Alcotest.test_case "with choices off, and twice" `Quick both_ways;
          Alcotest.test_case "functions as code" `Quick as_code;
          Alcotest.test_case "the datatypes of functions as code" `Quick own_datatypes;
          Alcotest.test_case "successive receives" `Quick successive;
          Alcotest.test_case "a wait and its loop by hand" `Quick wait_until;
          Alcotest.test_case "each form of an operation" `Quick forms ] );
      ("refusals", refusals) ]
