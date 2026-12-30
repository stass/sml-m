(* Checked_int_in_page: Checked_int at the ends of 31 bits, in WebAssembly, where the
   integers have no more. *)

let () =
  let asked, wrong = Checked_int_cases.run () in
  List.iter print_endline wrong;
  Printf.printf "checked_int: %d operations, %d wrong\n" asked (List.length wrong);
  if wrong <> [] then exit 1
