(* Test_checked_int: Checked_int at the ends of 31 bits, in a native build. *)

let exact () = Alcotest.(check (list string)) "wrong" [] (snd (Checked_int_cases.run ()))

let () =
  Alcotest.run "checked int"
    [ ("operations", [ Alcotest.test_case "exact or refused" `Quick exact ]) ]
