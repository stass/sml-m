(* Library_names: see the interface.  The key, the form of a name and the bound are
   the tables of Library. *)

type place = Unwritten of string | Stated of Toml_table.t | Unstated of Toml_table.t

type t = { names : string list; place : place }

let names t = t.names
let none ~file = { names = []; place = Unwritten file }
let structure = String.capitalize_ascii

let line_of names =
  Printf.sprintf "%s = [%s]" Library.key
    (String.concat ", " (List.map Toml_table.spelled_text names))

let is_name word =
  let sort_of character =
    List.find_map
      (fun sort ->
        let { Library_types.characters; begins; _ } = Library.name_character_info sort in
        if String.contains characters character then Some begins else None)
      Library.name_character_list
  in
  let sorts = List.map sort_of (List.of_seq (String.to_seq word)) in
  match sorts with
  | Some true :: rest -> List.for_all Option.is_some rest
  | (Some false | None) :: _ | [] -> false

let of_structure word =
  let name = String.uncapitalize_ascii word in
  if is_name name && String.equal (structure name) word then Some name else None

(* A line that follows the header of a table is that table's, so the list written
   below one would be a key of a table that has none. *)
let refuse_inside_a_table top =
  Option.iter
    (fun table ->
      Toml_table.refuse_key table Library.key
        " is a key of the top of the file alone: put this line above every table")
    (Toml_table.inner_table_with Library.key top)

let judged_name top name =
  if not (is_name name) then begin
    let lower = String.lowercase_ascii name in
    Toml_table.refuse_key top Library.key
      " names %s, and the name of a library is lower-case letters and digits, a letter first%s"
      (Toml_table.spelled_text name)
      (if is_name lower then ": write " ^ Toml_table.spelled_text lower else "")
  end

(* The names once each, no more of them than show that they are too many. *)
let distinct names =
  let keep kept name =
    if List.length kept > Library.most_libraries || List.mem name kept then kept else name :: kept
  in
  List.rev (List.fold_left keep [] names)

let of_top top =
  refuse_inside_a_table top;
  if Toml_table.states top Library.key then begin
    let of_one_name name =
      Toml_table.refuse_key top Library.key " is a list of names: write %s" (line_of [ name ])
    in
    Option.iter of_one_name (Toml_table.text_or_none top Library.key);
    let written = Toml_table.texts top Library.key in
    List.iter (judged_name top) written;
    let names = distinct written in
    if List.length names > Library.most_libraries then
      Toml_table.refuse_key top Library.key " names more than %d libraries, the most that a build may have"
        Library.most_libraries;
    { names; place = Stated top }
  end
  else if Option.is_none (Toml_table.path top) then none ~file:"a project file"
  else { names = []; place = Unstated top }

let of_library name ~path text =
  let judge top =
    let other = List.find_opt (fun key -> key <> Library.key) (Toml_table.keys top) in
    Option.iter
      (fun key ->
        Toml_table.refuse_key top key
          ": the project file of a library holds the list %s and nothing else: state devices, \
           processes and the app in the project file of the program that uses the library; and \
           if %s is a program of its own, it is no library to name"
          Library.key name)
      other;
    of_top top
  in
  Toml_table.read judge ~path text

let refusal t text =
  let judge () =
    match t.place with
    | Stated top -> Toml_table.refuse_key top Library.key "%s" text
    | Unwritten _ | Unstated _ -> Internal_error.unlocated "a list of libraries that no file states is refused"
  in
  match Toml_table.judged judge with Error refused | Ok refused -> refused

let line t = match t.names with [] -> None | _ :: _ -> Some (line_of t.names)

let adding t name =
  let line = line_of (t.names @ [ name ]) in
  let file top = Option.value (Toml_table.path top) ~default:"the project file" in
  match t.place with
  | Unwritten file -> Printf.sprintf "write %s with the line %s" file line
  | Unstated top -> Printf.sprintf "add the line %s to %s, above every table" line (file top)
  | Stated top ->
    let at =
      Option.fold ~none:"" ~some:(Printf.sprintf ":%d") (Toml_table.line_of_key top Library.key)
    in
    Printf.sprintf "change the list at %s%s to %s" (file top) at line
