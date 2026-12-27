(* Prose: names in a sentence.  Entry points: [joined], [with_article].  Callers:
   Unbound, Clash, Toml_table. *)

let rec joined ~last = function
  | [] -> ""
  | [ name ] -> name
  | [ first; second ] -> Printf.sprintf "%s %s %s" first last second
  | first :: rest -> Printf.sprintf "%s, %s" first (joined ~last rest)

let with_article name =
  (* [f32] is said "eff thirty-two" *)
  let sounds_open =
    String.equal name "f32"
    || (String.length name > 0 && String.contains "aeioAEIO" name.[0])
  in
  (if sounds_open then "an " else "a ") ^ name
