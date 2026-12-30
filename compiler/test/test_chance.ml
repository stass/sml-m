(* What a program draws by chance, as the evaluator has it: the numbers that the
   specification gives, line by line of chance_facts.txt; how Random.below fits a draw
   to a count; and whose draws change with what. *)

(* ---- The row of a process ---- *)

let facts () =
  let asks line =
    match List.map int_of_string (String.split_on_char ' ' line) with
    | [ start; app; slot; generation; count; number ] ->
        Alcotest.(check int) line number (Int64.to_int (Draws.number ~start:(Int64.of_int start) ~app { slot; generation } ~count))
    | _ -> Alcotest.fail ("not a draw: " ^ line)
  in
  let lines = In_channel.with_open_text "chance_facts.txt" In_channel.input_lines in
  Alcotest.(check bool) "there are draws" true (lines <> []);
  List.iter asks lines

(* ---- Programs that draw ---- *)

let words = 1 lsl 32

(* Process [first] of a slot says so many numbers under each count. *)
let saying =
  "fun say (_, 0) = ()\n\
  \  | say (n, times) = (Log.line (Int.toString (Random.below n)); say (n, times - 1))\n"

let class_ ?(more = "") name =
  Printf.sprintf "[[process]]\nname = \"%s\"\nentry = \"%s\"\nstart = 1\n%s\n" name name more

let app ?basis ?number ?chance ?(classes = class_ "main") text =
  App_fixture.app ?basis ?number ?chance ~step_bound:Eval.step_bound
    (App_fixture.manifest classes) (saying ^ text)

let turn slot : App_run.choice = Turn { process = { slot; generation = 0 }; supplied = Nothing }

(* What process [name] says in a run, the last parts of its lines. *)
let said_by name events =
  let start = "process " ^ name ^ " says " in
  let said event =
    let text = App_run.describe_event event in
    if String.starts_with ~prefix:start text then
      Some (Scanf.sscanf text "process %_s says %S" int_of_string)
    else None
  in
  List.filter_map said events

let numbers ?basis ?number ?chance text ~turns:count =
  let app = app ?basis ?number ?chance text in
  let run = App_fixture.run_out app (List.init (count + 1) (fun _ -> turn 0)) in
  said_by "0.0" run.events

(* ---- The fitting to a count ---- *)

(* The first [times] numbers under [n] of the row that starts at [start]: each draw
   below the greatest multiple of [n] that all draws reach, by its remainder. *)
let fitted ~start ~n times =
  let whole = words - (words mod n) in
  let rec from count = function
    | 0 -> []
    | left ->
        let drawn =
          Int64.to_int
            (Draws.number ~start ~app:0 { slot = 0; generation = 0 } ~count)
        in
        if drawn < whole then (drawn mod n) :: from (count + 1) (left - 1)
        else from (count + 1) left
  in
  from 0 times

(* The first start from 0 on whose first draws are as [right] says. *)
let start_where right =
  let rec from start =
    let drawn count =
      Int64.to_int (Draws.number ~start ~app:0 { slot = 0; generation = 0 } ~count)
    in
    if right drawn then (start, drawn 0) else from (Int64.succ start)
  in
  from 0L

(* A count of which a third of all draws are thrown away, the most for an [int]. *)
let wasteful = (words / 3) + 1

(* A count of which the draws reach two multiples, and the first is the least that is
   thrown away or the greatest that is kept. *)
let edges =
  let within n = n < words / 2 && 3 * n > words in
  let outside, least = start_where (fun drawn -> drawn 0 mod 2 = 0 && within (drawn 0 / 2)) in
  let inside, greatest =
    start_where (fun drawn -> drawn 0 mod 2 = 1 && within ((drawn 0 + 1) / 2))
  in
  let row, _ =
    start_where (fun drawn -> List.for_all (fun i -> drawn i >= 2 * wasteful) [ 0; 1; 2; 3 ])
  in
  [ (outside, least / 2); (inside, (greatest + 1) / 2); (row, wasteful) ]

let counts = [ 1; 2; 3; 6; 63; 1 lsl 30; (1 lsl 30) + 1; wasteful; (1 lsl 31) - 1 ]

let fits ?basis (start, n) =
  let times = 12 in
  numbers ?basis ~chance:start (Printf.sprintf "fun main () = say (%d, %d)" n times) ~turns:times
  = fitted ~start ~n times

let fitting () =
  let holds (start, n) =
    Alcotest.(check bool) (Printf.sprintf "start %Ld, count %d" start n) true (fits (start, n))
  in
  List.iter holds (edges @ List.map (fun n -> (7L, n)) counts)

(* The Basis with a fault in what it has for [part] of random.sml. *)
let faulty ~part ~instead () : Infer.basis =
  let changed (path, text) =
    if path <> "basis/random.sml" then text
    else
      match Str.search_forward (Str.regexp_string part) text 0 with
      | at -> Str.string_before text at ^ instead ^ Str.string_after text (at + String.length part)
      | exception Not_found -> Alcotest.fail ("random.sml has no " ^ part)
  in
  let parse ((path, _) as file) =
    match Parse.source ~file:(Source_text.owned_path Basis path) (changed file) with
    | Ok declarations -> declarations
    | Error error -> Alcotest.fail (Parse.describe error)
  in
  { (Basis.declarations ()) with items = List.concat_map parse Basis_text.files }

let faults_of_the_fitting () =
  let caught name ~part ~instead cases =
    let basis = faulty ~part ~instead in
    List.iter (fun case -> Alcotest.(check bool) name false (fits ~basis case)) cases
  in
  let outside, inside, row =
    match edges with [ a; b; c ] -> (a, b, c) | _ -> Alcotest.fail "three edges"
  in
  let limit = "number - left > 0w0 - n" in
  caught "every draw is kept" ~part:limit ~instead:"false" [ outside; row ];
  caught "the last whole row is thrown away" ~part:limit ~instead:"number - left >= 0w0 - n - n"
    [ inside ];
  caught "a draw of 15 bits" ~part:"Primitive.randomDraw ()"
    ~instead:"Primitive.andbU32 (Primitive.randomDraw (), 0wx7FFF)" [ (7L, 1 lsl 30) ]

(* ---- Whose row it is ---- *)

let two = class_ "first" ^ class_ "second"

let beside text = app ~chance:5L ~classes:two (text ^ "\nfun first () = say (1000, 4)\n")

let row ?(chance = 5L) ?(number = 0) address times =
  List.init times (fun count -> Int64.to_int (Draws.number ~start:chance ~app:number address ~count) mod 1000)

let apart () =
  let draws app turns =
    said_by "0.0" (App_fixture.run_out app (List.map turn turns)).events
  in
  let expected = row { slot = 0; generation = 0 } 4 in
  let same name text turns = Alcotest.(check (list int)) name expected (draws (beside text) turns) in
  same "beside one that draws nothing" "fun second () = ()" [ 1; 0; 0; 0; 0; 0 ];
  same "behind many draws" "fun second () = say (9, 40)" (List.init 41 (fun _ -> 1) @ [ 0; 0; 0; 0; 0 ]);
  same "between draws" "fun second () = say (9, 4)" [ 1; 0; 1; 0; 0; 1; 0; 1; 0; 1 ];
  Alcotest.(check (list int))
    "another app's process"
    (row ~number:3 { slot = 0; generation = 0 } 4)
    (numbers ~chance:5L ~number:3 "fun main () = say (1000, 4)" ~turns:4)

(* The process that begins in the slot of an ended one draws a row of its own. *)
let next_process () =
  let ends = "on_fault = \"restart\"\nrestart_limit = 2\nrestart_window_ms = 10\n" in
  let app = app ~chance:5L ~classes:(class_ "main" ~more:ends) "fun main () = say (1000, 2) before say (0, 1)" in
  let process generation : Value.address = { slot = 0; generation } in
  let life generation =
    let turn : App_run.choice = Turn { process = process generation; supplied = Nothing } in
    [ App_run.Start (process generation); turn; turn; turn; App_run.Clean (process generation) ]
  in
  let run = App_run.run app (life 0 @ [ App_run.Observe 1L; App_run.Begin (process 1) ] @ life 1) in
  Alcotest.(check (list int)) "the first" (row (process 0) 2) (said_by "0.0" run.events);
  Alcotest.(check (list int)) "the next" (row (process 1) 2) (said_by "0.1" run.events)

(* ---- A draw that nothing reads ---- *)

(* The program before its slots are given, after every pass that takes work away,
   still has two draws that nothing reads beside the one that is fitted: the next
   number depends on how many went before. *)
let unread () =
  let basis =
    faulty ~part:"if n < 1 then Primitive.boundsFault ()"
      ~instead:"if n = 7 then let val _ = Primitive.randomDraw () val _ = Primitive.randomDraw () in 0 end"
  in
  let text = "fun main () = Random.below 7" in
  let made =
    match Parse.program ~path:"p.sml" text with
    | Error error -> Error (Parse.describe error)
    | Ok program -> (
        match Infer.program ~basis:(basis ()) program with
        | Error error -> Error (Type_error.describe error)
        | Ok closed -> (
            match Match_check.closed closed with
            | Error _ -> Error "a match"
            | Ok checked ->
                Ssa_pipeline.compiled ~refs:Hold_values ~lengths:Reuse_lengths
                  ~repeats:Reuse_values ~flat_refs:Store_flat ~forwarding:Follow_paths
                  ~constructions:Hold_in_image ~sinking:Sink Jump_to_entry checked))
  in
  match made with
  | Error text -> Alcotest.fail text
  | Ok (_, _, ssa) ->
      let listing = Ssa_print.program (Ssa_check.program ssa) in
      let draws = List.length (Str.split_delim (Str.regexp_string "draw number") listing) - 1 in
      Alcotest.(check int) listing 3 draws

(* ---- What is no draw ---- *)

let below_one count () =
  let text = Printf.sprintf "fun main () = ignore (Random.below %s)" count in
  Alcotest.(check (list string))
    "the run"
    [ "process 0.0 ends with the fault Bounds"; "quiet" ]
    (App_fixture.text_of (App_fixture.run_out (app text) [ turn 0 ]))

let refused () =
  match app "val die = Random.below 6\nfun main () = ()" with
  | _ -> Alcotest.fail "a draw in the build"
  | exception Failure text ->
      let starts = "unsupported: drawing a number by chance, which build-time evaluation may not run" in
      Alcotest.(check bool) text true (String.starts_with ~prefix:starts text)

let () =
  Alcotest.run "chance"
    [ ("the row", [ Alcotest.test_case "the specified draws" `Quick facts ]);
      ( "the fitting",
        [ Alcotest.test_case "draws to a count" `Quick fitting;
          Alcotest.test_case "seeded faults" `Quick faults_of_the_fitting ] );
      ( "whose row",
        [ Alcotest.test_case "apart" `Quick apart;
          Alcotest.test_case "the next process" `Quick next_process ] );
      ("unread", [ Alcotest.test_case "every draw is made" `Quick unread ]);
      ( "refused",
        [ Alcotest.test_case "a count of 0" `Quick (below_one "0");
          Alcotest.test_case "a count below 0" `Quick (below_one "~6");
          Alcotest.test_case "at the top level" `Quick refused ] ) ]
