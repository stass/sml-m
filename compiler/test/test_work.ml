(* Tests of what one build may take (Work): the counter, and sources of some
   kilobytes that once took gigabytes or minutes.  Each is made here, and is
   built, or refused in words that name what grew, within a number of bytes
   allocated: a count of the work done, which is the same on every computer,
   where a time is not. *)

let lines n line = String.concat "" (List.init n (fun i -> line (i + 1)))
let commas = String.concat ", "
let printing exp = Printf.sprintf "fun main () = Log.line (Int.toString (%s))\n" exp

(* Functions that each call the one before with their argument in a ref, so the
   types of the last hold a ref for each link. *)
let refs_in_refs links =
  "fun g0 x = 0\n"
  ^ lines links (fun i -> Printf.sprintf "fun g%d x = g%d (ref x)\n" i (i - 1))
  ^ printing (Printf.sprintf "g%d 1" links)

let scalars = [| "1"; "#\"c\""; "true"; "0w1"; "1.5" |]

(* A function of [declarations] declarations used at [types] types. *)
let copies ?(beside = "") ?(result = "k") ~types ~declarations () =
  let rec digits count n = if count = 0 then [] else (n mod 5) :: digits (count - 1) (n / 5) in
  let argument i = commas (List.map (Array.get scalars) (digits 5 i)) in
  "fun big (x, n) = let\n"
  ^ lines declarations (Printf.sprintf " val n = n * 3 + %d\n")
  ^ " in (x; n) end\n" ^ beside ^ "fun main () = let val k = 1\n"
  ^ lines types (fun i -> Printf.sprintf " val _ = big ((%s), k)\n" (argument (i - 1)))
  ^ Printf.sprintf " in Log.line (Int.toString (%s)) end\n" result

(* A function that holds more values over calls than a frame has slots. *)
let wide =
  "fun next r = (r := !r * 7 + 1; Log.line \"n\"; !r)\nfun wide r = let\n"
  ^ lines 300 (Printf.sprintf " val v%d = next r\n")
  ^ " in 0"
  ^ lines 300 (fun i -> Printf.sprintf " + v%d * v%d" i (301 - i))
  ^ " end\n"

(* Functions each of a match of [rows] guarded rules, whose tree tries the
   guard of each on every path that gets to it. *)
let guards ?(beside = "") ~functions ~rows () =
  let columns f = commas (List.init rows f) in
  let rule i =
    Printf.sprintf "(%s) if e k => %d" (columns (fun j -> if i = j then "true" else "_")) i
  in
  "fun e x = x > 3\n"
  ^ lines functions (fun f ->
        Printf.sprintf "fun f%d (k, v) = case v of %s | _ => 99\n" f
          (String.concat "\n | " (List.init rows rule)))
  ^ printing
      (String.concat " + "
         (List.init functions (fun f ->
              Printf.sprintf "f%d (1, (%s))" (f + 1) (columns (Fun.const "true"))))
      ^ beside)

(* A list of [values] constructed values, each at a type whose parts are shared
   and which written out has some 800,000 nodes. *)
let shared_types values =
  let four_hundred part = String.concat " * " (List.init 400 (Fun.const part)) in
  "type a0 = int\n"
  ^ lines 10 (fun i -> Printf.sprintf "type a%d = a%d * a%d\n" i (i - 1) (i - 1))
  ^ Printf.sprintf "datatype 'a e = E of int\ndatatype 'a d = D of (%s) e\n" (four_hundred "'a")
  ^ Printf.sprintf "val one : (%s) e = E 3\n" (four_hundred "a10")
  ^ "fun mk (0, v) = [] | mk (n, v) = D v :: mk (n - 1, v)\n"
  ^ Printf.sprintf "val t : a10 d list = mk (%d, one)\n" values
  ^ "fun main () = let val u = t in Log.line \"x\" end\n"

(* The answer of a build of [text] and the bytes it allocated. *)
let built text =
  let before = Gc.allocated_bytes () in
  let answer =
    match Driver.program Driver.chosen ~path:"test.sml" text with
    | Ok _ -> Ok ()
    | Error (Refused refused) -> Error (String.concat "\n" (Driver.texts refused))
    | Error (Internal what) -> Alcotest.fail what
  in
  (answer, Gc.allocated_bytes () -. before)

let within megabytes allocated =
  let taken = allocated /. 1e6 in
  if taken > megabytes then
    Alcotest.failf "the build allocated %.0f megabytes, more than %.0f" taken megabytes

let holds ~part text =
  let n = String.length part in
  let rec from i = i + n <= String.length text && (String.sub text i n = part || from (i + 1)) in
  from 0

let builds ~megabytes text () =
  match built text with
  | Ok (), allocated -> within megabytes allocated
  | Error refusal, _ -> Alcotest.fail refusal

(* The refusal starts at [at] and has each of [parts]. *)
let refused ~megabytes ~at ~parts text () =
  match built text with
  | Ok (), _ -> Alcotest.fail "built"
  | Error refusal, allocated ->
      if not (String.starts_with ~prefix:at refusal) then
        Alcotest.failf "refused elsewhere than %s: %s" at refusal;
      List.iter
        (fun part ->
          if not (holds ~part refusal) then Alcotest.failf "no %S in: %s" part refusal)
        parts;
      within megabytes allocated

let too_large = "the program is too large to compile: "

(* The counter *)

let counts () =
  let work = Work.fresh ~limit:100 () in
  Work.types work 4;
  Work.code work 6;
  Alcotest.(check int) "a node of code is sixteen of a type" 100 (Work.spent work);
  let again = Work.fresh () in
  Work.again again 5;
  Alcotest.(check int) "and in a build made again eight" 40 (Work.spent again);
  let other = Work.copy work in
  let ended work = match Work.types work 1 with () -> false | exception Work.Exhausted -> true in
  Alcotest.(check bool) "past the limit" true (ended work);
  Alcotest.(check bool) "and at every step after" true (ended work);
  Alcotest.(check int) "a copy counts apart" 100 (Work.spent other)

(* A prepared program built twice: the second build starts from what preparing
   took and not from where the first ended. *)
let same_each_time () =
  let text = guards ~functions:14 ~rows:10 () in
  match Driver.prepared ~path:"test.sml" text with
  | Error (Refused refused) -> Alcotest.fail (String.concat "\n" (Driver.texts refused))
  | Error (Internal what) -> Alcotest.fail what
  | Ok prepared ->
      let build () = Result.is_ok (Driver.build Driver.chosen prepared) in
      Alcotest.(check (list bool)) "each built" [ true; true ]
        [ build (); build () ]

let test name run = Alcotest.test_case name `Quick run

let () =
  Alcotest.run "work"
    [
      ("counter", [ test "steps" counts; test "builds of one program" same_each_time ]);
      ( "types",
        [
          test "a chain is built" (builds ~megabytes:1550. (refs_in_refs 1000));
          test "a longer one is refused"
            (refused ~megabytes:420. ~at:"test.sml:" (refs_in_refs 4000)
               ~parts:[ too_large ^ "its "; "the largest is g"; "make its types smaller" ]);
          test "values at shared types"
            (refused ~megabytes:900. ~at:"test.sml:17:" (shared_types 1000)
               ~parts:[ "more than 256 leaves" ]);
          test "many values at shared types"
            (refused ~megabytes:4500. ~at:"test.sml:17:5: " (shared_types 20_000)
               ~parts:[ too_large; "is main, whose code, values or types" ]);
        ] );
      ( "copies",
        [
          (* Settled again with functions as code they pass the limit, so that
             build is given up and the program is built as written. *)
          test "forty are built" (builds ~megabytes:9000. (copies ~types:40 ~declarations:1000 ()));
          test "four hundred are refused"
            (refused ~megabytes:1900. ~at:"test.sml:1:5: "
               (copies ~types:400 ~declarations:1000 ())
               ~parts:
                 [ too_large; "is big, which is compiled once for each type";
                   "use it with fewer" ]);
          test "a frame refused with them"
            (refused ~megabytes:15000. ~at:""
               (copies ~types:40 ~declarations:1000 ~beside:wide ~result:"wide (ref k)" ())
               ~parts:[ "needs more than the 256 slots a frame holds" ]);
          (* Past the limit only with functions as code: the build as written is
             the one with every choice, and not the plainest, whose image has
             fifty times the bytes. *)
          test "forty-five are built with every choice" (fun () ->
              match
                Driver.program Driver.chosen ~path:"test.sml" (copies ~types:45 ~declarations:1000 ())
              with
              | Ok built ->
                  let bytes = String.length (Driver.sections built).code_section in
                  if bytes > 20_000 then Alcotest.failf "%d bytes of code" bytes;
                  Alcotest.(check (list string)) "warnings" [] (Driver.warnings built)
              | Error _ -> Alcotest.fail "refused");
          test "a frame refused with trees"
            (refused ~megabytes:26000. ~at:""
               (wide ^ guards ~beside:" + wide (ref 1)" ~functions:5 ~rows:10 ())
               ~parts:[ "needs more than the 256 slots a frame holds" ]);
        ] );
      ( "matches",
        [
          test "twenty are built" (builds ~megabytes:3100. (guards ~functions:20 ~rows:10 ()));
          test "two hundred are refused"
            (refused ~megabytes:1300. ~at:"test.sml:2:17: " (guards ~functions:200 ~rows:10 ())
               ~parts:[ too_large ^ "its matches"; "in f1. A guard" ]);
          test "one past its own limit"
            (refused ~megabytes:800. ~at:"test.sml:2:17: " (guards ~functions:2 ~rows:14 ())
               ~parts:[ "the match takes more than 65536 cells" ]);
        ] );
    ]
