(* The process classes of an app: the type of each class's entry, the type of
   its messages, and the services by which one process names another.  Each
   refusal is the whole diagnostic of a build. *)

let class_ ?(start = 1) ?(slots = max 1 start) ?mailbox_bytes ?registrations name entry =
  let count key = Option.fold ~none:"" ~some:(Printf.sprintf "%s = %d\n" key) in
  App_fixture.process_class
    (Printf.sprintf
       "name = \"%s\"\nentry = \"%s\"\nstart = %d\nslots = %d\nstack_bytes = 1024\n\
        heap_space_bytes = 1024\nscratch_bytes = 0\n%s%s"
       name entry start slots
       (count "mailbox_bytes" mailbox_bytes) (count "registrations" registrations))

let one = [ class_ "one" "main" ]
let two = [ class_ "sensor" "sense"; class_ "log" "Log.run" ]

let build classes text =
  match
    Driver.app Driver.chosen ~kinds:(Basis.kinds ()) ~libraries:(Libraries.none []) ~manifest:{ max_message_bytes = 64; classes; devices = App_fixture.no_devices; bluetooth = App_fixture.no_bluetooth; store = App_fixture.no_store; sounds = App_fixture.no_sounds; libraries = App_fixture.no_libraries; app = App_fixture.no_table } ~path:"p.sml" text
  with
  | Ok built -> Ok built
  | Error (Refused refused) -> Error (Driver.texts refused)
  | Error (Internal text) -> Alcotest.fail ("internal error: " ^ text)

let diagnostics name classes text expected =
  Alcotest.test_case name `Quick (fun () ->
      Alcotest.(check (list string))
        "the diagnostics" expected
        (match build classes text with Ok _ -> [] | Error texts -> texts))

let builds name classes text = diagnostics name classes text []

(* A program that uses the mailboxes of its classes but those named [without]. *)
let checked ?(without = []) name classes text =
  let with_ring (class_ : Manifest.process_class) =
    if List.mem class_.name without then class_ else { class_ with mailbox_bytes = Some 128L }
  in
  builds name (List.map with_ring classes) text

(* ---- The type of an entry ---- *)

let entries =
  [
    builds "a mailbox never used" one "fun main ((), _ : int Process.mailbox) = ()";
    builds "never used, beside messages that are made alike" [ class_ "idle" "idle" ~mailbox_bytes:4; class_ "main" "main" ]
      "datatype message = Tick\n\
       fun idle ((), _) = ()\n\
       fun main ((), inbox) =\n\
      \  (ignore (Process.sendAfter (inbox, Time.fromSeconds 1, Tick)); case Process.receive inbox of Tick => ())";
    diagnostics "used behind a seal" [ class_ "main" "Box.serve" ~mailbox_bytes:4 ]
      "structure Box :> sig type message val serve : unit * message Process.mailbox -> unit end = struct\n\
      \  type message = int\n\
      \  fun serve ((), inbox) = ignore (Process.receive inbox)\n\
       end"
      [ "p.toml:9:1: [[process]] mailbox_bytes is 4, and the mailbox needs 16, for its largest message" ];
    builds "a unit entry has no mailbox" one "fun main () = 7";
    builds "two classes of two message types" two
      "datatype report = Report of int\n\
       fun sense ((), _ : bool Process.mailbox) = ()\n\
       structure Log = struct fun run ((), _ : report Process.mailbox) = () end";
    builds "two classes of one entry"
      [ class_ "a" "main"; class_ "b" "main" ~start:2 ]
      "fun main ((), _ : int Process.mailbox) = ()";
    builds "a class whose processes are spawned"
      [ class_ "worker" "main" ~start:0 ~slots:2 ]
      "fun main ((), _ : int Process.mailbox) = ()";
    checked "a mailbox used" one "fun main ((), self) = ignore (Process.receive self + 1)";
    builds "messages of a free type" one "fun main ((), _) = ()";
    checked "a mailbox of any messages" one
      "fun main ((), self) = ignore (Process.receive self)";
    builds "a process that never ends" one
      "fun spin n = spin (n + 1)\nfun main ((), _) = spin 0";
    checked "a result of the messages' own free type" one
      "fun main ((), self) = Process.receive self";
    builds "a type free in another function of the group" one
      "fun main ((), _ : int Process.mailbox) = ignore (count [])\n\
       and count xs = length xs";
    builds "a signature that states a free type" one
      "structure M :> sig val main : unit * int Process.mailbox -> unit end =\n\
       struct fun main ((), _) = () end\n\
       open M";
    checked "messages of a type that a signature seals" one
      "structure M :> sig type t val main : unit * t Process.mailbox -> unit end =\n\
       struct type t = bool fun main ((), self) = ignore (Process.receive self) end\n\
       open M";
    diagnostics "a curried entry of free types" one "fun main ((), _) n = ()"
      [ "p.sml:1:5: process class one: its entry main has type unit * 'a -> 'b -> unit; \
         write `fun main () = ...`, or `fun main ((), inbox) = ...` for a process that receives \
         messages" ];
    diagnostics "a free argument, messages that hold a free type, a mailbox returned"
      [ class_ "a" "a"; class_ "b" "b"; class_ "c" "c"; class_ "d" "d" ]
      "fun a (_, _) = ()\n\
       fun b ((), self) = ignore (length (Process.receive self))\n\
       fun c ((), self) = self\n\
       fun d ((), _) = []"
      [ "p.sml:1:5: process class a: its entry a has type 'a * 'b -> unit; write `fun a () = ...`, \
         or `fun a ((), inbox) = ...` for a process that receives messages";
        "p.sml:2:5: process class b: its entry b has type unit * 'a list mailbox -> unit, and \
         nothing says what its messages are; write their type, as in `fun b ((), inbox : int \
         Process.mailbox) = ...`";
        "p.sml:3:5: process class c: its entry c returns a value of type 'a, which nothing takes; \
         end it with (), as in `(...; ())`";
        "p.sml:4:5: process class d: its entry d returns a value of type 'a list, which nothing \
         takes; end it with (), as in `(...; ())`" ];
    diagnostics "no mailbox, a result, a curried entry"
      [ class_ "a" "a"; class_ "b" "b"; class_ "c" "c" ]
      "fun a ((), n : int) = ()\n\
       fun b ((), _ : int Process.mailbox) = 7\n\
       fun c () (_ : int Process.mailbox) = ()"
      [ "p.sml:1:5: process class a: its entry a has type unit * int -> unit; write `fun a () = \
         ...`, or `fun a ((), inbox) = ...` for a process that receives messages";
        "p.sml:2:5: process class b: its entry b returns a value of type int, which nothing takes; \
         end it with (), as in `(...; ())`";
        "p.sml:3:5: process class c: its entry c has type unit -> int mailbox -> unit; write `fun c \
         () = ...`, or `fun c ((), inbox) = ...` for a process that receives messages" ];
    diagnostics "spawned: no mailbox, a free argument, a result, free messages"
      (List.map (fun name -> class_ ~start:0 ~slots:2 name name) [ "a"; "b"; "c"; "d" ])
      "fun a (n : int) = ()\n\
       fun b (n, _) = ()\n\
       fun c (n : int, _) = n\n\
       fun d (n : int, inbox) = ignore (length (Process.receive inbox))"
      [ "p.sml:1:5: process class a: its entry a has type int -> unit; write `fun a (argument, \
         inbox) = ...`, where Process.spawn gives the argument, or `fun a (argument, _) = ...` for a \
         process that receives no messages";
        "p.sml:2:5: process class b: its entry b has type 'a * 'b -> unit, and nothing says what \
         its argument is; write the type of the argument, as in `fun b (argument : int, inbox) = \
         ...`";
        "p.sml:3:5: process class c: its entry c returns a value of type int, which nothing takes; \
         end it with (), as in `(...; ())`";
        "p.sml:4:5: process class d: its entry d has type int * 'a list mailbox -> unit, and nothing \
         says what its messages are; write their type, as in `fun d (argument, inbox : int \
         Process.mailbox) = ...`" ];
    diagnostics "no function of the name" two "val sense = 7"
      [ "process class sensor: its entry sense is not a function that a top-level fun declares";
        "process class log: its entry Log.run names no value" ];
  ]

(* ---- The messages of a mailbox that no operation uses ---- *)

let messages =
  [
    checked "a datatype that only a mailbox and an address name" one
      "datatype report = Report of int | Stop\n\
       fun main ((), self : report Process.mailbox) = ignore (Process.self self)";
    diagnostics "a message no process can send"
      [ class_ "a" "a"; class_ "b" "b" ]
      "fun a ((), _ : int Process.mailbox) = ()\n\
       fun b ((), _ : int ref Process.mailbox) = ()"
      [ "p.sml:2:5: process class b: the messages of its mailbox: a value of type int ref \
         cannot be a message: it holds a ref; send what the ref holds; instantiation path: \
         b.1" ];
    diagnostics "a message behind a seal" one
      "structure M :> sig type t val main : unit * t Process.mailbox -> unit end =\n\
       struct type t = int -> int fun main ((), _ : t Process.mailbox) = () end\n\
       fun main x = M.main x"
      [ "p.sml:3:5: process class one: the messages of its mailbox: a value of type M.t \
         cannot be a message: it holds a function; send the data the function would be \
         applied to or a constructor that names what to do, and let the receiver apply its \
         own function; instantiation path: main.0" ];
  ]

(* ---- Services ---- *)

let log = "structure Log = struct fun run ((), _ : int Process.mailbox) = () end\n"
let unfixed at name entry =
  Printf.sprintf
    "p.sml:%s: the type of the messages of `Services.%s` is not fixed by this declaration, \
     nor by the class's entry %s before it; an annotation is needed, as in `(Services.%s : t Service.service)`"
    at name entry name

let services_taken =
  "p.sml:1:1: the name Services is taken: it is kept for the structure that holds the service of \
   each process class of the app; give this structure another name"

let services =
  [
    checked "each process names the other" two
      "datatype report = Report of int\n\
       fun sense ((), _ : bool Process.mailbox) = ignore (Service.send (Services.log, Report 1))\n\
       structure Log = struct\n\
       fun run ((), _ : report Process.mailbox) = ignore (Service.send (Services.sensor, true))\n\
       end";
    checked ~without:[ "sensor" ] "a literal takes the type of the entry before it" two
      "structure Log = struct fun run ((), _ : u8 Process.mailbox) = () end\n\
       fun sense () = Service.send (Services.log, 200)";
    checked ~without:[ "sensor" ] "a service in a value" two
      (log ^ "val all = (Services.log, 1)\nfun sense () = #1 all");
    checked ~without:[ "sensor" ] "a service under another name" two
      (log ^ "val out = Services.log\nfun sense () = Service.send (out, 1)");
    builds "a service that nothing reached names" two
      (log ^ "fun unused () = Service.send (Services.log, 1)\nfun sense () = ()");
    diagnostics "a message of another type" two
      (log ^ "fun sense () = Service.send (Services.log, true)")
      [ "p.sml:2:29: type mismatch in the argument of `Service.send`: expected int service * int, \
         found int service * bool; the second value is a bool, where an int belongs" ];
    diagnostics "a use before the entry" two
      ("fun sense () = Service.send (Services.log, true)\n" ^ log)
      [ "p.sml:2:28: process class log: its entry Log.run has type unit * int mailbox -> \
         unit; expected unit * bool mailbox -> unit, since `Services.log` has the messages of \
         this type at p.sml:1:30" ];
    checked ~without:[ "sensor" ] "a unit to an entry whose messages are free" two
      "fun sense () = ignore (Service.send (Services.log, ()))\n\
       structure Log = struct fun run ((), _) = () end";
    diagnostics "a number to an entry whose messages are free, declared before" two
      "structure Log = struct fun run ((), _) = () end\n\
       fun sense () = ignore (Service.send (Services.log, 1))"
      [ "p.sml:2:37: type mismatch in the argument of `Service.send`: expected unit service * \
         unit, found unit service * int; the second value is an int, where a unit belongs" ];
    diagnostics "a number to an entry whose messages are free, declared after" two
      "fun sense () = ignore (Service.send (Services.log, 1))\n\
       structure Log = struct fun run ((), _) = () end"
      [ "p.sml:2:28: process class log: its entry Log.run has type unit * unit mailbox -> \
         unit; expected unit * int mailbox -> unit, since `Services.log` has the messages of \
         this type at p.sml:1:38" ];
    diagnostics "a service of a class with no mailbox" two
      "fun sense () = Service.send (Services.log, true)\n\
       structure Log = struct fun run () = () end"
      [ "p.sml:2:28: process class log: its entry Log.run takes no mailbox, and `Services.log` at \
         p.sml:1:30 is for sending it messages; write `fun run ((), inbox) = ...`, and receive \
         messages of type bool from inbox" ];
    diagnostics "a use that fixes no type" two
      ("fun sense () = let val s = Services.log in () end\n" ^ log)
      [ unfixed "1:28" "log" "Log.run" ];
    checked ~without:[ "sensor" ] "a use whose annotation fixes it" two
      ("fun sense () = let val s = Services.log : int Service.service in () end\n" ^ log);
    checked ~without:[ "sensor" ] "the services sealed" two
      (log
      ^ "structure S :> sig type to val log : to end =\n\
         struct type to = int Service.service open Services end\n\
         structure T : sig val log : int Service.service end = Services\n\
         fun sense () = Service.send (T.log, 1)");
    checked ~without:[ "sensor" ] "sealed before the entry" two
      ("structure S = struct structure T :> sig val log : int Service.service end = Services end\n\
        fun sense () = S.T.log\n" ^ log);
    diagnostics "sealed at another type" two
      (log ^ "structure S :> sig val log : bool Service.service end = Services\nfun sense () = ()")
      [ "p.sml:2:24: the structure declares `log` with type int service, and its signature \
         specifies bool service, which is not an instance of it" ];
    diagnostics "a sealed service is abstract" two
      (log
      ^ "structure S :> sig type to val log : to end =\n\
         struct type to = int Service.service open Services end\n\
         fun sense () = Service.send (S.log, 1)")
      [ "p.sml:4:29: type mismatch in the argument of `Service.send`: expected 'a service * 'a, \
         found S.to * int; the first value is a S.to, where a 'a service belongs" ];
    builds "an entry's name declared again" two
      ("fun sense ((), _ : int Process.mailbox) = ()\n\
        fun sense ((), _ : bool Process.mailbox) = ()\n" ^ log);
    checked "an entry's name of another kind before the use" two
      ("fun sense ((), _ : int Process.mailbox) = ()\n\
        fun sense () = ()\n\
        structure Log = struct\n\
        fun run ((), _ : int Process.mailbox) = ignore (Service.send (Services.sensor, true)) end\n\
        fun sense ((), _ : bool Process.mailbox) = ()");
    diagnostics "a service as an entry"
      [ class_ "one" "S.one" ]
      "structure S = Services\nval use = S.one : int Service.service"
      [ "process class one: its entry S.one is not a function that a top-level fun declares" ];
    diagnostics "a service is no pid" two
      (log ^ "fun sense () = Process.send (Services.log, 1)")
      [ "p.sml:2:29: type mismatch in the argument of `Process.send`: expected 'a pid * 'a, found \
         int service * int; the first value is an int service, where a 'a pid belongs" ];
    diagnostics "a class of two processes has none"
      [ class_ "sensor" "sense"; class_ "log" "Log.run" ~start:2 ]
      (log ^ "fun sense () = Service.send (Services.log, 1)")
      [ "p.sml:2:30: `Services` has no `log`; it has `sensor`" ];
    diagnostics "the program's own structure of the name" one
      "structure Services = struct end\nfun main () = ()"
      [ services_taken ];
    diagnostics "that structure where no class has a service"
      [ class_ "pair" "main" ~start:2 ]
      "structure Services = struct val x = 1 end\nfun main () = Services.x" [ services_taken ];
    diagnostics "services have no comparison" two
      (log ^ "fun sense () = Services.log = Services.log")
      [ "p.sml:2:16: `=` does not apply to services, which have no comparison; a program \
         knows each by its name" ];
  ]

(* A program built with no project file has the one class main. *)
let without_a_project_file () =
  let refused text expected =
    match Driver.program Driver.chosen ~path:"p.sml" text with
    | Error (Refused refused) -> Alcotest.(check (list string)) "refused" [ expected ] (Driver.texts refused)
    | Ok _ | Error (Internal _) -> Alcotest.fail "not refused"
  in
  refused "fun main () = Services.log" "p.sml:1:15: `Services` has no `log`; it has `main`";
  refused "structure Services = struct end\nfun main () = ()" services_taken

(* A mailbox takes no slot, so an entry's code is that of a unit entry. *)
let no_slot () =
  let code text =
    match build one text with
    | Ok built -> (Driver.sections built).code_section
    | Error texts -> Alcotest.fail (String.concat "\n" texts)
  in
  Alcotest.(check string)
    "the code"
    (code "fun main () = ()")
    (code "fun main ((), _ : (int * bytes) Process.mailbox) = ()")

(* Quotas from 2^30 bytes to the most that a project file may state stand in the image
   as they are stated. *)
let great_quotas () =
  let stack = 0x4000_0000 and heap = 0xFFFF_FFFC and scratch = 0x8000_0000 in
  let stated =
    App_fixture.process_class
      (Printf.sprintf
         "name = \"one\"\nentry = \"main\"\nstack_bytes = %d\nheap_space_bytes = %d\nscratch_bytes = %d\n"
         stack heap scratch)
  in
  match build [ stated ] "fun main () = ()" with
  | Error texts -> Alcotest.fail (String.concat "\n" texts)
  | Ok built ->
      let image = Result.get_ok (Driver.image built) in
      let holds base =
        List.for_all
          (fun ((field : Image.field), bytes) ->
            Int32.equal (String.get_int32_le image (base + field.offset)) (Int32.of_int bytes))
          [ (Image.process_class_stack_bytes, stack);
            (Image.process_class_heap_space_bytes, heap);
            (Image.process_class_scratch_bytes, scratch) ]
      in
      let bases = List.init (String.length image - Image.process_class_size + 1) Fun.id in
      Alcotest.(check bool) "a class of these quotas" true (List.exists holds bases)

let () =
  Alcotest.run "process classes"
    [
      ("entries", entries);
      ("messages", messages);
      ("services", services);
      ( "programs",
        [
          Alcotest.test_case "no project file" `Quick without_a_project_file;
          Alcotest.test_case "a mailbox takes no slot" `Quick no_slot;
          Alcotest.test_case "quotas from 1 GiB on" `Quick great_quotas;
        ] );
    ]
