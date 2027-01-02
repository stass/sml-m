(* Unbound: a name that nothing in scope has, and what the text says to help:
   the name that was probably meant, or how SML/M writes what another language calls
   so.  Entry points: [of_path], [of_pattern], [or_declared], [text].  Callers:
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
  structure : structure option;  (* the structure of this name, where a type is sought *)
}

(* The types of a structure as a program writes them, where they are few, and those of them
   that are kinds of device. *)
and structure = { types : string list; devices : string list }

(* Where a later declaration gives the name, and whether it and the one that lacks the
   name are both functions, which `and` can join. *)
type below = { at : Span.t; are_functions : bool }

type t = {
  space : Env.space;
  within : string list;
  name : string;
  is_pattern : bool;  (* the name alone is a pattern, where a small letter makes a variable *)
  hint : hint;
  below : below option;
}

let no_hint = { near = []; elsewhere = []; instead = []; holds = []; habit = None;
    structure = None }

(* The names of a structure that a text lists whole. *)
let few_names = 12

(* A name that more structures than these have says little of which was meant. *)
let few_structures = 5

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

(* What the structure [name] of the scope has to write where [name] stands for a type. *)
let structure_for_type ~scope name =
  let of_members members =
    let names = Env.names members Types in
    let written (type_name, ({ definition; _ } : Env.type_meaning)) =
      let path = Types.printed_name name ^ "." ^ Types.printed_name type_name in
      match List.length definition.quantified with
      | 0 -> path
      | 1 -> "'a " ^ path
      | 2 -> "('a, 'b) " ^ path
      | _ -> "('a, 'b, ...) " ^ path
    in
    let is_device (_, ({ definition; _ } : Env.type_meaning)) =
      List.is_empty definition.quantified && Option.is_some (Process_entry.kind_of definition.body)
    in
    if List.compare_length_with names few_names > 0 then { types = []; devices = [] }
    else
      let types =
        List.filter_map
          (fun name -> Option.map (fun meaning -> (name, meaning)) (Env.find_type members name))
          names
      in
      { types = List.map written types; devices = List.map written (List.filter is_device types) }
  in
  Option.map of_members (Env.find_structure scope [ name ])

let hint ~scope ~inside space ~within name =
  let names = Env.names inside space in
  let near = Near_name.nearest ~name names in
  let are_few structures = List.compare_length_with structures few_structures <= 0 in
  let structure =
    match (within, space) with
    | [], Env.Types -> structure_for_type ~scope name
    | [], (Values | Constructors | Structures | Signatures) | _ :: _, _ -> None
  in
  match (within, near.names) with
  | [], _ when near.only_capitals -> { no_hint with near = near.names }
  | [], _ when Option.is_some structure -> { no_hint with structure }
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
  { space; within = List.rev within; name; is_pattern = false;
    hint = hint ~scope ~inside space ~within name; below = None }

let of_pattern ~scope name = { (of_path ~scope Env.Constructors [ name ]) with is_pattern = true }

(* Whether [dec] gives [name] a meaning in [space], as far as its first words tell: the
   names inside a tuple's pattern or a `local` are left out. *)
let declares space name (dec : Ast.dec) =
  let is_named = String.equal name in
  let of_nodes named nodes =
    List.exists (fun (node : _ Ast.node) -> is_named (named node.desc)) nodes
  in
  match (space, dec.desc) with
  | Env.Values, Fun { functions; _ } ->
      List.exists (of_nodes (fun (clause : Ast.clause) -> clause.fun_name)) functions
  | Values, Val { bindings; _ } ->
      let rec binds (pattern : Ast.pat) =
        match pattern.desc with
        | Pat_name { qualifiers = []; name } -> is_named name
        | Pat_constraint { pat; _ } -> binds pat
        | Pat_name _ | Pat_wildcard | Pat_literal _ | Pat_con _ | Pat_op_con _ | Pat_cons _
        | Pat_tuple _ | Pat_list _ | Pat_record _ | Pat_as _ | Pat_bits _ ->
            false
      in
      List.exists (fun (binding : Ast.val_binding) -> binds binding.pattern) bindings
  | (Values | Constructors), Datatype { datatypes; _ } ->
      List.exists
        (fun (datatype : Ast.datatype_binding Ast.node) ->
          of_nodes
            (fun (constructor : Ast.constructor_binding) -> constructor.constructor_name)
            datatype.desc.constructors)
        datatypes
  | Types, Datatype { datatypes; withtypes } ->
      of_nodes (fun (datatype : Ast.datatype_binding) -> datatype.datatype_name) datatypes
      || of_nodes (fun (binding : Ast.type_binding) -> binding.type_name) withtypes
  | Types, Type bindings -> of_nodes (fun (binding : Ast.type_binding) -> binding.type_name) bindings
  | Structures, Structure bindings ->
      of_nodes (fun (binding : Ast.structure_binding) -> binding.structure_name) bindings
  | Signatures, Signature bindings ->
      of_nodes (fun (binding : Ast.signature_binding) -> binding.signature_name) bindings
  | ( (Values | Constructors | Types | Structures | Signatures),
      ( Val _ | Fun _ | Type _ | Datatype _ | Datatype_replication _ | Local _ | Structure _ | Open _
      | Signature _ ) ) ->
      false

let or_declared t ~by ~below =
  let is_function (dec : Ast.dec) =
    match dec.desc with
    | Fun _ -> true
    | Val _ | Type _ | Datatype _ | Datatype_replication _ | Local _ | Structure _ | Open _
    | Signature _ ->
        false
  in
  match (t.within, t.below) with
  | [], None ->
      let declaration = List.find_opt (declares t.space t.name) below in
      let told (dec : Ast.dec) =
        { at = dec.span; are_functions = is_function by && is_function dec }
      in
      { t with below = Option.map told declaration }
  | _ :: _, _ | [], Some _ -> t

let quoted name = Printf.sprintf "`%s`" name

let printed_path path = Types.printed_name (String.concat "." path)

let space_word : Env.space -> string = function
  | Values -> ""
  | Constructors -> "constructor "
  | Types -> "type "
  | Structures -> "structure "
  | Signatures -> "signature "

let subject { space; within; name; is_pattern = _; hint = _; below = _ } =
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

let structure_text ~name { types; devices } =
  let list names = Prose.joined ~last:"and" (List.map quoted names) in
  Printf.sprintf ": %s is a structure%s" (quoted (Types.printed_name name))
    (match (types, devices) with
    | [], _ -> ", which is no type"
    | [ only ], _ -> ", and its type is " ^ list [ only ]
    | _, [] -> ", and its types are " ^ list types
    | _, _ when List.compare_lengths types devices = 0 -> ", and its types are " ^ list types
    | _, [ device ] ->
        Printf.sprintf ", and its types are %s, of which %s is a device" (list types)
          (list [ device ])
    | _, _ ->
        Printf.sprintf ", and its types are %s, of which %s are devices" (list types)
          (list devices))

let hint_text { within; name; is_pattern; hint; space = _; below = _ } =
  match (hint, within) with
  | { structure = Some structure; _ }, _ -> structure_text ~name structure
  | { near = _ :: _ as near; elsewhere; _ }, _ -> near_text ~within ~name near elsewhere
  | { elsewhere = []; habit = Some habit; _ }, _ -> "; " ^ Other_language.text habit
  | { elsewhere = []; holds = []; _ }, [] when is_pattern ->
      ": a name for a value begins with a small letter"
  | { elsewhere = []; holds = []; _ }, [] when is_word name ->
      ": a name is declared above the place that uses it"
  | { elsewhere; instead; holds; _ }, _ ->
      holds_text holds ^ instead_text instead ^ elsewhere_text ~name elsewhere

let below_text ~here { at; are_functions } =
  Printf.sprintf
    ": its declaration is further down, at %s, and a name is declared above the place that uses \
     it: move it up%s"
    (Span.describe_from ~here at)
    (if are_functions then ", or join the two functions with `and`" else "")

let text ~here ~line_to_add t =
  let line =
    match (t.space, t.within) with
    | Structures, [] -> line_to_add t.name
    | Structures, _ :: _ | (Values | Constructors | Types | Signatures), _ -> None
  in
  subject t
  ^
  match (t.below, line) with
  | Some below, _ -> below_text ~here below
  | None, Some line -> "; " ^ line
  | None, None -> hint_text t
