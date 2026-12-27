(* Unbound: a name that nothing in scope has, and what the text says to help:
   the name that was probably meant, or how SMLMicro writes what another language calls
   so.  Entry points: [of_path], [text].  Callers:
   Infer (raises it), Type_error (prints it).

   Every kind of name takes the one way through here: a value, a constructor, a type,
   a structure and a signature, alone or behind the names of structures.  Only
   structures of the scope itself are searched, never one inside another: a
   program can alias structures into a tree of any size.

   The names printed are identifiers that the lexer admitted, printable ASCII,
   each cut short (Types.printed_name). *)

type hint = {
  near : string list;  (* names of the same place, spelled nearly alike *)
  elsewhere : string list;  (* structures of the scope that have the name itself *)
  instead : string list;  (* what stands for a name that a structure lacks *)
  holds : string list;  (* every name of the structure, when they are few *)
  habit : Other_language.t option;  (* what the name means in another language *)
}

type t = { space : Env.space; within : string list; name : string; hint : hint }

let no_hint = { near = []; elsewhere = []; instead = []; holds = []; habit = None }

(* The names of a structure that a text lists whole. *)
let few_names = 12

(* A name that more structures than these have says little of which was meant. *)
let few_structures = 3

let is_word name = match name.[0] with 'a' .. 'z' | 'A' .. 'Z' -> true | _ -> false

(* One letter is a name that many structures may have for things of their own.  What
   the structures call `==` is a function of theirs, and no operator to write. *)
let is_telling name = String.length name > 1 && is_word name

let having ~scope space name =
  if is_telling name then
    Env.structures scope
    |> List.filter (fun (_, members) -> Env.binds members space name)
    |> Env.without_second_names |> List.map fst
  else []

(* The constructors of the scope that [name], written behind a structure that lacks it,
   spells but for capitals: `SOME` for `Option.Some`. *)
let constructors_outside ~scope name =
  match name.[0] with
  | 'A' .. 'Z' ->
      let same other =
        String.equal (String.lowercase_ascii name) (String.lowercase_ascii other)
      in
      List.filter same (Env.names scope Constructors)
  | _ -> []

(* The names that the structure [within] has for the number of its parts, where [name]
   is another name for that. *)
let counts ~within ~names name =
  let is_count other = List.exists (String.equal other) (Other_language.names_of_count name) in
  List.map
    (fun count -> String.concat "." (List.rev (count :: within)))
    (List.filter is_count names)

let hint ~scope ~inside space ~within name =
  let names = Env.names inside space in
  let near = Near_name.nearest ~name names in
  let are_few structures = List.compare_length_with structures few_structures <= 0 in
  match (within, near.names) with
  | [], _ when near.only_capitals -> { no_hint with near = near.names }
  | [], [] ->
      let habit = match space with
        | Env.Values -> Other_language.of_name name
        | Constructors | Types | Structures | Signatures -> None
      in
      { no_hint with elsewhere = having ~scope space name; habit }
  | [], (_ :: _ as near) ->
      let elsewhere = having ~scope space name in
      { no_hint with near; elsewhere = (if are_few elsewhere then elsewhere else []) }
  | _ :: _, (_ :: _ as near) -> { no_hint with near }
  | _ :: _, [] -> (
      let holds = if List.compare_length_with names few_names <= 0 then names else [] in
      let elsewhere = having ~scope space name in
      match (space, counts ~within ~names name, elsewhere) with
      | Values, (_ :: _ as counts), _ ->
          (* the names listed whole have it among them *)
          { no_hint with instead = (if List.is_empty holds then counts else []); holds }
      | (Values | Constructors), _, [] ->
          { no_hint with instead = constructors_outside ~scope name; holds }
      | (Values | Constructors | Types | Structures | Signatures), _, _ ->
          { no_hint with elsewhere = (if are_few elsewhere then elsewhere else []); holds })

let of_path ~scope space path =
  (* [within] is the structures walked so far, the innermost first. *)
  let rec first_missing inside within = function
    | [] -> Internal_error.unlocated "an empty path"
    | [ name ] -> (space, inside, within, name)
    | name :: rest -> (
        match Env.find_structure inside [ name ] with
        | Some members -> first_missing members (name :: within) rest
        | None -> (Env.Structures, inside, within, name))
  in
  let space, inside, within, name = first_missing scope [] path in
  { space; within = List.rev within; name; hint = hint ~scope ~inside space ~within name }

let quoted name = Printf.sprintf "`%s`" name

let printed_path path = Types.printed_name (String.concat "." path)

let space_word : Env.space -> string = function
  | Values -> ""
  | Constructors -> "constructor "
  | Types -> "type "
  | Structures -> "structure "
  | Signatures -> "signature "

let subject { space; within; name; hint = _ } =
  let printed = quoted (Types.printed_name name) in
  match (within, space) with
  | [], Values -> Printf.sprintf "there is no name %s here" printed
  | [], (Constructors | Types | Structures | Signatures) ->
      Printf.sprintf "there is no %s%s here" (space_word space) printed
  | _ :: _, _ ->
      Printf.sprintf "%s has no %s%s" (quoted (printed_path within)) (space_word space) printed

let in_structure name structure = quoted (printed_path [ structure; name ])

let near_text ~within ~name near elsewhere =
  let written near =
    let near = Types.printed_name near in
    quoted (if List.is_empty within then near else printed_path within ^ "." ^ near)
  in
  Printf.sprintf ": did you mean %s?"
    (Prose.joined ~last:"or"
       (List.map written near @ List.map (in_structure name) elsewhere))

let elsewhere_text ~name structures =
  let written = in_structure name in
  match structures with
  | [] -> ""
  | first :: _ when List.compare_length_with structures few_structures > 0 ->
      let plain structure = not (String.exists Near_name.is_digit structure) in
      Printf.sprintf
        "; several structures have one: write the structure's name before it, as in %s"
        (written (Option.value ~default:first (List.find_opt plain structures)))
  | _ :: _ ->
      Printf.sprintf "; there is %s" (Prose.joined ~last:"and" (List.map written structures))

let holds_text = function
  | [] -> ""
  | names ->
      Printf.sprintf "; it has %s"
        (Prose.joined ~last:"and" (List.map (fun name -> quoted (Types.printed_name name)) names))

let instead_text = function
  | [] -> ""
  | names ->
      let written name = quoted (Types.printed_name name) in
      Printf.sprintf "; there is %s" (Prose.joined ~last:"and" (List.map written names))

let hint_text { within; name; hint; space = _ } =
  match (hint, within) with
  | { near = _ :: _ as near; elsewhere; _ }, _ -> near_text ~within ~name near elsewhere
  | { elsewhere = []; habit = Some habit; _ }, _ -> "; " ^ Other_language.text habit
  | { elsewhere = []; holds = []; _ }, [] when is_word name ->
      ": a name is declared above the place that uses it"
  | { elsewhere; instead; holds; _ }, _ ->
      holds_text holds ^ instead_text instead ^ elsewhere_text ~name elsewhere

let text ~line_to_add t =
  let line =
    match (t.space, t.within) with
    | Structures, [] -> line_to_add t.name
    | Structures, _ :: _ | (Values | Constructors | Types | Signatures), _ -> None
  in
  subject t ^ match line with Some line -> "; " ^ line | None -> hint_text t
