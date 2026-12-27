(* Process.spawn: which class a spawn starts a process of, and what a build
   refuses, each refusal as the whole diagnostic.  The classes are read from the
   text of a project file, since a refusal says what to write in it. *)

let class_ ?name ?start ?slots entry =
  let line key = Option.fold ~none:"" ~some:(Printf.sprintf "%s = %d\n" key) in
  Printf.sprintf "[[process]]\n%sentry = \"%s\"\n%s%s"
    (Option.fold ~none:"" ~some:(Printf.sprintf "name = \"%s\"\n") name)
    entry (line "start" start) (line "slots" slots)

let main = class_ "main"
let spawned ?name entry = class_ ?name ~start:0 ~slots:2 entry
let project classes = App_fixture.manifest_at "drops.toml" (String.concat "" classes)

let build manifest text =
  match Driver.app Driver.chosen ~kinds:(Basis.kinds ()) ~libraries:(Libraries.none []) ~manifest ~path:"p.sml" text with
  | Ok built -> Ok built
  | Error (Refused refused) -> Error (Driver.texts refused)
  | Error (Internal text) -> Alcotest.fail ("internal error: " ^ text)

let refused name manifest text expected =
  Alcotest.test_case name `Quick (fun () ->
      Alcotest.(check (list string))
        "the diagnostics" expected
        (match build manifest text with Ok _ -> [] | Error texts -> texts))

(* The classes of the spawns of a program's code, in the order of the code. *)
let classes_of built =
  let listing =
    match Driver.listing built with Ok text -> text | Error _ -> Alcotest.fail "no listing"
  in
  List.filter_map
    (fun line ->
      match String.split_on_char '=' line with
      | [ _; computed ] -> (
          try Some (Scanf.sscanf computed " spawn of class %d by" Fun.id)
          with Scanf.Scan_failure _ | Failure _ | End_of_file -> None)
      | _ -> None)
    (String.split_on_char '\n' listing)

let starts name classes text expected =
  Alcotest.test_case name `Quick (fun () ->
      match build (project classes) text with
      | Ok built -> Alcotest.(check (list int)) "the classes" expected (classes_of built)
      | Error texts -> Alcotest.fail (String.concat "\n" texts))

(* The bytes that the build writes for the mailboxes of a class of [entry], whose
   argument is a longer message than any that it receives. *)
let written_mailbox ?(rest = "") entry =
  let manifest =
    App_fixture.manifest_at "drops.toml"
      ("[app]\nmax_message_bytes = 256\n" ^ main ^ spawned "work" ^ rest)
  in
  match build manifest (entry ^ "\nfun main ((), _) = ()") with
  | Error texts -> Alcotest.fail (String.concat "\n" texts)
  | Ok built ->
      let listing = match Driver.listing built with Ok text -> text | Error _ -> "" in
      List.filter_map
        (fun line -> try Some (Scanf.sscanf line "mailbox_bytes = %d" Fun.id) with
          | Scanf.Scan_failure _ | Failure _ | End_of_file -> None)
        (String.split_on_char '\n' listing)

let raised_mailbox () =
  let receives =
    "fun work (text : bytes, inbox) =\n\
     ignore (Bytes.length text + Process.receive inbox)"
  in
  let check what = Alcotest.(check (list int)) what in
  check "beside a hundred markers of 4 bytes" [ 668 ]
    (written_mailbox ~rest:"registrations = 100\n" receives);
  check "where nothing is received" [ 268 ] (written_mailbox "fun work (_ : bytes, _) = ()")

let wide = "{a : u64, b : u64, c : u64, d : u64}"

let drop = "fun drop (n : int, _) = ignore n\n"

let accepted =
  [
    starts "the entry's name" [ main; spawned "drop" ]
      (drop ^ "fun main ((), _) = ignore (Process.spawn (drop, 1))")
      [ 1 ];
    starts "a class before the one that starts" [ spawned "drop"; main ]
      (drop ^ "fun main ((), _) = ignore (Process.spawn (drop, 1))")
      [ 0 ];
    starts "after an open" [ main; spawned "drop" ]
      (drop ^ "open Process\nfun main ((), _) = ignore (spawn (drop, 1))")
      [ 1 ];
    starts "a class that spawns itself" [ main; spawned "count" ]
      "fun count (n, _) = if n = 0 then () else ignore (Process.spawn (count, n - 1))\n\
       fun main ((), _) = ignore (Process.spawn (count, 3))"
      [ 1; 1 ];
    starts "two classes that spawn each other" [ main; spawned "ping"; spawned "pong" ]
      "fun ping (n, _) = ignore (Process.spawn (pong, n + 1))\n\
       and pong (n, _) = ignore (Process.spawn (ping, n))\n\
       fun main ((), _) = ignore (Process.spawn (ping, 1))"
      [ 1; 2; 1 ];
    starts "a function of a structure, by each of its names" [ main; spawned "Again.drop" ]
      ("structure Drops = struct " ^ drop
     ^ "end\nstructure Again = Drops\nopen Drops\n\
        fun main ((), _) = (Process.spawn (Drops.drop, 1); Process.spawn (Again.drop, 1);\n\
        ignore (Process.spawn (drop, 1)))")
      [ 1; 1; 1 ];
    starts "a function that a signature specifies, from inside its structure"
      [ main; spawned "Drops.fall" ]
      "structure Drops :> sig val fall : int * unit Process.mailbox -> unit end = struct\n\
       fun fall (n : int, _ : unit Process.mailbox) = ignore (Process.spawn (fall, n)) end\n\
       fun main ((), _) = ignore (Process.spawn (Drops.fall, 1))"
      [ 1; 1 ];
    starts "an argument of a type that a signature hides" [ main; spawned "D.fall" ]
      "structure D :> sig type t val make : int -> t\n\
       val fall : t * unit Process.mailbox -> unit end = struct\n\
       type t = {n : int, m : int} fun make n = {n = n, m = n}\n\
       fun fall ({n, m} : t, _) = ignore (Process.spawn (fall, {n = m, m = n})) end\n\
       fun main ((), _) = ignore (Process.spawn (D.fall, D.make 3))"
      [ 1; 1 ];
    starts "a function of a started and a spawned class"
      [ main; class_ ~name:"first" ~start:1 "wait"; spawned ~name:"later" "wait" ]
      "fun wait ((), _) = ()\nfun main ((), _) = ignore (Process.spawn (wait, ()))"
      [ 2 ];
    starts "two spawned classes of one function that no spawn names"
      [ main; spawned ~name:"a" "drop"; spawned ~name:"b" "drop" ]
      (drop ^ "fun main ((), _) = ()")
      [];
    starts "messages to the process that was started" [ main; spawned "count" ]
      "fun count (from : int, inbox) = count (from + Process.receive inbox, inbox)\n\
       fun main ((), _) = case Process.spawn (count, 1) of\n\
       Ok pid => ignore (Process.send (pid, 2)) | Err _ => ()"
      [ 1 ];
    starts "messages that a class which spawns itself leaves free" [ main; spawned "count" ]
      "fun count (n, _) = if n = 0 then () else ignore (Process.spawn (count, n - 1))\n\
       fun main ((), _) = case Process.spawn (count, 1) of\n\
       Ok pid => ignore (Process.send (pid, ())) | Err _ => ()"
      [ 1; 1 ];
    starts "messages that an operator types in a class which spawns itself"
      [ main; spawned "count" ]
      "fun count (n, inbox) = (Process.spawn (count, n - 1);\n\
       ignore (Process.receive inbox + 1))\n\
       fun main ((), _) = case Process.spawn (count, 1) of\n\
       Ok pid => ignore (Process.send (pid, 2 : int)) | Err _ => ()"
      [ 1; 1 ];
    starts "an argument that lies in a region" [ main; spawned "drop" ]
      "fun drop (text : bytes, _) = ignore (Bytes.length text)\n\
       fun main ((), inbox : bytes Process.mailbox) =\n\
       region r limit 512 in\n\
       ignore (Process.spawn (drop, Process.receiveIn (r, inbox))) end"
      [ 1 ];
    starts "a spawn whose answer is read by its cases" [ main; spawned "drop" ]
      (drop
     ^ "fun main ((), _) = case Process.spawn (drop, 1) of\n\
        Ok _ => () | Err Process.NoSlot => () | Err Process.ArgTooLarge => ()")
      [ 1 ];
    starts "an address and a boxed value for an argument" [ main; spawned "tell" ]
      "fun tell ({whom, text : string}, _) = ignore (Process.send (whom, text))\n\
       fun main ((), inbox) =\n\
       (Process.spawn (tell, {whom = Process.self inbox, text = \"hello\"});\n\
       ignore (Process.receive inbox))"
      [ 1 ];
  ]

let refusals =
  [
    refused "a function that the project file lacks" (project [ main ])
      (drop ^ "fun main ((), _) = ignore (Process.spawn (drop, 1))")
      [ "p.sml:2:43: drop is not a process that this program can start.  Add it to \
         drops.toml:\n  [[process]]\n  entry = \"drop\"\n  start = 0\n  slots = 8" ];
    refused "a project file without processes" (project [])
      (drop ^ "fun main ((), _) = ignore (Process.spawn (drop, 1))")
      [ "p.sml:2:43: drop is not a process that this program can start.  Add it to \
         drops.toml:\n  [[process]]\n  entry = \"main\"\n\n  [[process]]\n  entry = \
         \"drop\"\n  start = 0\n  slots = 8" ];
    refused "no project file" Manifest.none
      (drop ^ "fun main ((), _) = ignore (Process.spawn (drop, 1))")
      [ "p.sml:2:43: drop is not a process that this program can start.  The build has no \
         project file: write one, such as app.toml, with\n  [[process]]\n  entry = \
         \"main\"\n\n  [[process]]\n  entry = \"drop\"\n  start = 0\n  slots = 8" ];
    refused "a function of a structure that the project file lacks" (project [ main ])
      ("structure Drops = struct " ^ drop
     ^ "end\nfun main ((), _) = ignore (Process.spawn (Drops.drop, 1))")
      [ "p.sml:3:43: Drops.drop is not a process that this program can start.  Add it to \
         drops.toml:\n  [[process]]\n  entry = \"Drops.drop\"\n  start = 0\n  slots = 8" ];
    refused "a class that starts one process" (project [ main; class_ "wait" ])
      "fun wait ((), _) = ()\nfun main ((), _) = ignore (Process.spawn (wait, ()))"
      [ "p.sml:2:43: wait starts with the app (drops.toml:3: [[process]] has no key start), \
         so the program does not start it.  For a process that it starts, write start = 0 \
         and a count of slots, such as slots = 8; to send to the one that runs, write \
         Service.send (Services.wait, message)" ];
    refused "a class that starts two processes" (project [ main; class_ ~start:2 "wait" ])
      "fun wait ((), _) = ()\nfun main ((), _) = ignore (Process.spawn (wait, ()))"
      [ "p.sml:2:43: wait starts with the app (drops.toml:3: start = 2), so the program does \
         not start it.  For a process that it starts, write start = 0 and a count of slots, \
         such as slots = 8; one that runs is reached by the address that it sends" ];
    refused "a class that starts and takes an argument" (project [ main; class_ "drop" ])
      (drop ^ "fun main ((), _) = ()")
      [ "p.sml:1:5: process class drop: its entry drop has type int * unit mailbox -> unit; \
         expected unit * t mailbox -> unit, where t is the type of the process's messages, \
         or with a record of the devices of the process in the place of unit, each field of \
         the type of a kind of device, such as Pin.output; an argument of another type is \
         for a process that the program starts, whose class states start = 0 and its slots" ];
    refused "two spawned classes of one function"
      (project [ main; spawned ~name:"small" "drop"; spawned ~name:"large" "drop" ])
      (drop ^ "fun main ((), _) = ignore (Process.spawn (drop, 1))")
      [ "p.sml:2:43: drop is the entry of the process classes small and large, all with \
         start = 0, and a spawn does not say which: give each a function of its own, as in \
         fun another (x, inbox) = drop (x, inbox)" ];
    refused "a parameter with the entry's name and type" (project [ main; spawned "drop" ])
      (drop ^ "fun start (drop, n : int) = ignore (Process.spawn (drop, n))\n\
               fun main ((), _) = start (drop, 1)")
      [ "p.sml:2:52: drop is here the one declared at p.sml:2:12, and the process class drop \
         starts at the one declared at p.sml:1:5: give one of the two another name" ];
    refused "a local function with the entry's name and type" (project [ main; spawned "drop" ])
      (drop
     ^ "fun main ((), _) = let fun drop (n : int, _) = ignore (n + 1) in\n\
        ignore (Process.spawn (drop, 1)) end")
      [ "p.sml:3:24: drop is here the one declared at p.sml:2:28, and the process class drop \
         starts at the one declared at p.sml:1:5: give one of the two another name" ];
    refused "a function that a later one takes the entry's name from"
      (project [ main; spawned "drop" ])
      (drop ^ "fun main ((), _) = ignore (Process.spawn (drop, 1))\n"
     ^ "fun drop (n : int, _) = ignore (n + 1)")
      [ "p.sml:2:43: drop is here the one declared at p.sml:1:5, and the process class drop \
         starts at the one declared at p.sml:3:5: give one of the two another name" ];
    refused "a value bound to the entry" (project [ main; spawned "drop" ])
      (drop ^ "val go = drop\nfun main ((), _) = ignore (Process.spawn (go, 1))")
      [ "p.sml:3:43: go is not a function that a top-level fun declares, and a process \
         starts only at one: write the plain name of that function" ];
    refused "an expression in the place of the name" (project [ main; spawned "drop" ])
      (drop ^ "fun main ((), _) = ignore (Process.spawn (if true then drop else drop, 1))")
      [ "p.sml:2:42: `Process.spawn` is not a value: it stands only applied to a pair, whose \
         first part is the plain name of the function that the new process starts at, as in \
         `Process.spawn (drop, x)`" ];
    refused "a constructor in the place of the name" (project [ main; spawned "drop" ])
      (drop ^ "fun main ((), _) = ignore (Process.spawn (SOME, 1))")
      [ "p.sml:2:43: `Process.spawn` is not a value: it stands only applied to a pair, whose \
         first part is the plain name of the function that the new process starts at, as in \
         `Process.spawn (drop, x)`" ];
    refused "a name that is bound to nothing" (project [ main; spawned "drop" ])
      (drop ^ "fun main ((), _) = ignore (Process.spawn (dorp, 1))")
      [ "p.sml:2:43: there is no name `dorp` here: did you mean `drop`?" ];
    refused "a spawn as a value" (project [ main; spawned "drop" ])
      (drop ^ "val start = Process.spawn\nfun main ((), _) = ()")
      [ "p.sml:2:13: `Process.spawn` is not a value: it stands only applied to a pair, whose \
         first part is the plain name of the function that the new process starts at, as in \
         `Process.spawn (drop, x)`" ];
    refused "a spawn of a pair with a name of its own" (project [ main; spawned "drop" ])
      (drop ^ "fun main ((), _) = let val pair = (drop, 1) in ignore (Process.spawn pair) end")
      [ "p.sml:2:70: `Process.spawn` is not a value: it stands only applied to a pair, whose \
         first part is the plain name of the function that the new process starts at, as in \
         `Process.spawn (drop, x)`" ];
    refused "an argument of another type" (project [ main; spawned "drop" ])
      (drop ^ "fun main ((), _) = ignore (Process.spawn (drop, \"one\"))")
      [ "p.sml:2:49: type mismatch in the argument of a function: expected int, found \
         string" ];
    refused "a function that takes no mailbox" (project [ main; spawned "drop" ])
      "fun drop (n : int) = ignore n\nfun main ((), _) = ignore (Process.spawn (drop, 1))"
      [ "p.sml:2:43: type mismatch in the function that a new process starts at, which takes \
         the pair of its argument and its mailbox and returns (): expected 'a * 'b mailbox, \
         found int" ];
    refused "an argument of a free type" (project [ main; spawned "drop" ])
      "fun drop (_, _) = ()\nfun main ((), _) = ignore (Process.spawn (drop, 1))"
      [ "p.sml:1:5: process class drop: its entry drop has the polymorphic type 'a * 'b -> \
         unit; only the messages and the result may be of a free type, which is then unit: \
         write the types that the argument leaves free, as in {count : int}, annotate a \
         mailbox whose messages hold a free type, as in `mailbox : t Process.mailbox`, and \
         return ()" ];
    refused "a function in the argument" (project [ main; spawned "drop" ])
      "fun drop ({f : int -> int}, _) = ignore (f 1)\nfun main ((), _) = ()"
      [ "p.sml:1:5: process class drop: the argument of its processes: a value of type {f : \
         int -> int} cannot be a message: it holds a function, at field f; send the data the \
         function would be applied to or a constructor that names what to do, and let the \
         receiver apply its own function; instantiation path: drop.1" ];
    refused "a mailbox in the argument" (project [ main; spawned "drop" ])
      "fun drop (_ : int Process.mailbox, _) = ()\nfun main ((), _) = ()"
      [ "p.sml:1:5: process class drop: the argument of its processes: a value of type int \
         mailbox cannot be a message: it holds a mailbox, which only its own process \
         receives from; send its address, which Process.self gives; instantiation path: \
         drop.1" ];
    refused "a token in the argument" (project [ main; spawned "drop" ])
      "fun drop (_ : Process.token, _) = ()\nfun main ((), _) = ()"
      [ "p.sml:1:5: process class drop: the argument of its processes: a value of type token \
         cannot be a message: it holds a token, which only the process that has it can use; \
         instantiation path: drop.1" ];
    refused "a device beside a number in the argument" (project [ main; spawned "drop" ])
      "fun drop (_ : {led : Pin.output, n : int}, _) = ()\nfun main ((), _) = ()"
      [ "p.sml:1:5: process class drop: the argument of its processes: a value of type {led \
         : Pin.output, n : int} cannot be a message: it holds a device, which only the \
         process that holds it uses, at field led; send what the receiver would do with it \
         to the process that holds it; instantiation path: drop.1; or let the process start \
         with the app, with start = 1 and slots = 1 in its class, and take its devices in a \
         record of nothing else" ];
    refused "a record of devices" (project [ main; spawned "drop" ])
      "fun drop (_ : {led : Pin.output}, _) = ()\nfun main ((), _) = ()"
      [ "process class drop: its entry drop takes devices, which one process holds at a \
         time, so the class states start = 1 and slots = 1" ];
    refused "a class that spawns itself, called with a mailbox of other messages"
      (project [ main; spawned "echo" ])
      "fun echo (n, inbox) = case Process.spawn (echo, n - 1) of\n\
       Ok pid => ignore (Process.send (pid, Process.receive inbox)) | Err _ => ()\n\
       fun main ((), inbox : int Process.mailbox) = echo (1, inbox)"
      [ "p.sml:3:51: type mismatch in the argument of a function: expected int * unit \
         mailbox, found int * int mailbox" ];
    refused "a class that spawns itself and names the free type of its messages"
      (project [ main; spawned "echo" ])
      "fun echo (n, inbox : 'a Process.mailbox) = case Process.spawn (echo, n - 1) of\n\
       Ok pid => ignore (Process.send (pid, Process.receive inbox)) | Err _ => ()\n\
       fun main ((), inbox : int Process.mailbox) = echo (1, inbox)"
      [ "p.sml:1:64: type mismatch in the messages of a process that this declaration \
         starts, which are of one type, unit where the program leaves it free: write that \
         type in place of a type variable: expected unit, found 'a" ];
    refused "a function that its own structure spawns and the project file lacks"
      (project [ main ])
      "structure Drops = struct fun fall (n : int, _) = ignore n\n\
       fun start n = ignore (Process.spawn (fall, n)) end\n\
       fun main ((), _) = Drops.start 1"
      [ "p.sml:2:38: fall is not a process that this program can start.  Add it to \
         drops.toml:\n  [[process]]\n  entry = \"Drops.fall\"\n  start = 0\n  slots = 8" ];
    refused "a function that a signature hides" (project [ main ])
      "structure Drops :> sig val start : int -> unit end = struct\n\
       fun fall (n : int, _) = ignore n\n\
       fun start n = ignore (Process.spawn (fall, n)) end\n\
       fun main ((), _) = Drops.start 1"
      [ "p.sml:3:38: fall, declared at p.sml:2:5, has no name where the program ends, so no \
         process class can start at it: a later declaration of the name, a local or a \
         signature hides it" ];
    refused "a function that a local hides" (project [ main ])
      "local fun fall (n : int, _) = ignore n in\n\
       fun start n = ignore (Process.spawn (fall, n)) end\n\
       fun main ((), _) = start 1"
      [ "p.sml:2:38: fall, declared at p.sml:1:11, has no name where the program ends, so no \
         process class can start at it: a later declaration of the name, a local or a \
         signature hides it" ];
    refused "an argument that a signature narrows from inside its structure"
      (project [ main; spawned "S.fall" ])
      "structure Key :> sig type t val make : int -> t end = struct\n\
       type t = int fun make n = if n < 0 then 0 else n end\n\
       structure S :> sig val fall : Key.t * unit Process.mailbox -> unit val go : unit -> unit end =\n\
       struct fun fall (_, _) = () fun go () = ignore (Process.spawn (fall, ~5 : int)) end\n\
       fun main ((), _) = S.go ()"
      [ "p.sml:4:12: process class fall: its entry S.fall has the polymorphic type 'a * 'b \
         -> unit; only the messages and the result may be of a free type, which is then \
         unit: write the types that the argument leaves free, as in {count : int}, annotate \
         a mailbox whose messages hold a free type, as in `mailbox : t Process.mailbox`, and \
         return ()" ];
    refused "a function under two signatures of other arguments"
      (project [ main; spawned "A.fall" ])
      "structure S = struct fun fall (_, _) = () end\n\
       structure A :> sig val fall : int * unit Process.mailbox -> unit end = S\n\
       structure B :> sig val fall : string * unit Process.mailbox -> unit end = S\n\
       fun main ((), _) = ignore (Process.spawn (B.fall, \"x\"))"
      [ "p.sml:1:26: process class fall: its entry A.fall has the polymorphic type 'a * 'b \
         -> unit; only the messages and the result may be of a free type, which is then \
         unit: write the types that the argument leaves free, as in {count : int}, annotate \
         a mailbox whose messages hold a free type, as in `mailbox : t Process.mailbox`, and \
         return ()" ];
    refused "a function under a signature of other messages than the class has"
      (project [ main; spawned "S.fall" ])
      "structure S = struct fun fall (n : int, _) = ignore n end\n\
       structure B :> sig val fall : int * string Process.mailbox -> unit end = S\n\
       fun main ((), _) = case Process.spawn (B.fall, 1) of\n\
       Ok pid => ignore (Process.send (pid, \"x\")) | Err _ => ()"
      [ "p.sml:3:40: a signature gives the messages of B.fall the type string, and its \
         declaration at p.sml:1:26 leaves their type free, which is then unit: annotate the \
         mailbox there, as in `mailbox : t Process.mailbox`" ];
    refused "messages of an abstract type that is unit inside"
      (project [ main; spawned "S.fall" ])
      "structure Proof :> sig type t val prove : int -> t option end = struct\n\
       type t = unit fun prove n = if n = 7 then SOME () else NONE end\n\
       structure S :> sig val fall : int * Proof.t Process.mailbox -> unit\n\
       val go : unit -> unit end = struct\n\
       fun fall (n : int, _) = ignore n\n\
       fun go () = ignore (Process.spawn (fall, 1)) end\n\
       fun main ((), _) = S.go ()"
      [ "p.sml:5:5: process class fall: a signature gives the messages of S.fall the type \
         Proof.t, and its declaration at p.sml:5:5 leaves their type free, which is then \
         unit: annotate the mailbox there, as in `mailbox : t Process.mailbox`" ];
    refused "a class whose entry has its messages from a signature"
      (project [ main; spawned "B.fall" ])
      "structure S = struct fun fall (n : int, _) = ignore n end\n\
       structure B :> sig val fall : int * string Process.mailbox -> unit end = S\n\
       fun main ((), _) = ignore (Process.spawn (S.fall, 1))"
      [ "p.sml:1:26: process class fall: a signature gives the messages of B.fall the type \
         string, and its declaration at p.sml:1:26 leaves their type free, which is then \
         unit: annotate the mailbox there, as in `mailbox : t Process.mailbox`" ];
    refused "a mailbox too short for the argument"
      (project [ main; spawned "work" ^ "mailbox_bytes = 40\n" ])
      ("fun work (_ : " ^ wide ^ ", inbox) = ignore (Process.receive inbox + 1)\n\
                                 fun main ((), _) = ()")
      [ "drops.toml:7:1: [[process]] mailbox_bytes is 40, and the mailbox needs 44, for the \
         largest argument of a spawned process" ];
    refused "a ring too short for the argument of a process that receives nothing"
      (project [ main; spawned "work" ^ "mailbox_bytes = 40\n" ])
      ("fun work (_ : " ^ wide ^ ", _) = ()\nfun main ((), _) = ()")
      [ "drops.toml:7:1: [[process]] mailbox_bytes is 40, and the class needs 44, for the \
         argument of a spawned process" ];
    refused "a mailbox of the bytes that the argument needs"
      (project [ main; spawned "work" ^ "mailbox_bytes = 44\n" ])
      ("fun work (_ : " ^ wide ^ ", inbox) = ignore (Process.receive inbox + 1)\n\
                                 fun main ((), _) = ()")
      [];
    refused "a spawn while the program is built" (project [ main; spawned "drop" ])
      (drop ^ "val started = Process.spawn (drop, 1)\nfun main ((), _) = ()")
      [ "unsupported: starting a process, which build-time evaluation may not run (create \
         the state in the process that uses it; for a table, a vector built by \
         Vector.tabulate or Vector.fromList) at p.sml:2:15, in the declaration at p.sml:2:1" ];
  ]

let () =
  Alcotest.run "spawns"
    [ ("mailbox", [ Alcotest.test_case "raised to the argument" `Quick raised_mailbox ]);
      ("accepted", accepted); ("refused", refusals) ]
