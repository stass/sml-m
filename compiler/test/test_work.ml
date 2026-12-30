(* Tests of what one build takes: sources of some
   kilobytes that once took gigabytes or minutes.  Each is made here, and is
   built, or refused in words that name what grew, within a number of bytes
   allocated: a count of the work done, which is the same on every computer,
   where a time is not. *)

let lines n line = String.concat "" (List.init n (fun i -> line (i + 1)))
let printing exp = Printf.sprintf "fun main () = Log.line (Int.toString (%s))\n" exp

(* Functions that each call the one before with their argument in a ref, so the
   types of the last hold a ref for each link. *)
let refs_in_refs links =
  "fun g0 x = 0\n"
  ^ lines links (fun i -> Printf.sprintf "fun g%d x = g%d (ref x)\n" i (i - 1))
  ^ printing (Printf.sprintf "g%d 1" links)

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

let builds ~megabytes text () =
  match built text with
  | Ok (), allocated -> within megabytes allocated
  | Error refusal, _ -> Alcotest.fail refusal

let test name run = Alcotest.test_case name `Quick run

let () =
  Alcotest.run "work"
    [
      ( "types",
        [
          test "a chain is built" (builds ~megabytes:1550. (refs_in_refs 1000));
        ] );
    ]
