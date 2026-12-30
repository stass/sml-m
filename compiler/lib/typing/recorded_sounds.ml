(* Recorded_sounds: see the interface.

   A definition has the type that the library builds, and its name the type that
   the library's signature shows of it, as a value has that leaves a structure
   through an opaque signature. *)

type t = { name : string; bytes : string }

let structure = "Sounds"
let library = "sound"
let type_of_sounds = "sound"
let case_of_a_file = "Recording"

(* The representation of [ty] under every signature that seals it. *)
let rec built ty =
  match Types.open_seal ty with
  | Some representation -> built representation
  | None -> ty

let rec datatypes (dec : Typed_tree.dec) =
  match dec.desc with
  | Datatype declarations -> declarations
  | Local { hidden; visible } -> List.concat_map datatypes (hidden @ visible)
  | Val _ | Fun _ -> []

(* The case that a file becomes, with its type, among those of the datatype that
   [ty] is. *)
let recording items ty =
  let is_named tycon ty = Option.fold ~none:false ~some:(Types.same_tycon tycon) (Types.constant ty) in
  let is_built ({ datatype; _ } : Typed_tree.datatype_declaration) = is_named (Datatype datatype) ty in
  let is_recording ((case : Constructor.t), (scheme : Types.scheme)) =
    String.equal case.name case_of_a_file
    &&
    match Types.view scheme.body with
    | Function { domain; range = _ } -> is_named (Builtin Bytes) domain
    | Variable _ | Constructed _ | Tuple _ | Record _ -> false
  in
  List.concat_map datatypes items
  |> List.filter is_built
  |> List.concat_map (fun ({ constructors; _ } : Typed_tree.datatype_declaration) -> constructors)
  |> List.find_opt is_recording

let definition ~at ~ty (case, (case_type : Types.scheme)) var bytes : Typed_tree.dec =
  let node desc ty : _ Typed_tree.node = { desc; ty; span = at } in
  let recording : Typed_tree.exp =
    node
      (Typed_tree.Apply
         { func = node (Typed_tree.Con case) case_type.body;
           arg = node (Typed_tree.Literal (Typed_tree.Bytes_value bytes)) Initial.bytes })
      ty
  in
  { desc = Val [ { pattern = node (Typed_tree.Pat_bind var) ty; definition = recording; generalized = [] } ];
    span = at }

let made vars ~library ~items ~at sounds =
  match Env.find_type library type_of_sounds with
  | Some { definition = { quantified = []; body = shown } as scheme; constructors = _ } ->
    let ty = built shown in
    let made_with case =
      let one { name; bytes } =
        let var = Value_var.fresh vars name at in
        (definition ~at ~ty case var bytes, Env.Value_name { name; entry = Value { var; scheme } })
      in
      let definitions, values = List.split (List.map one sounds) in
      (definitions, Env.Structure_name { name = structure; structure = Env.extend Env.empty values })
    in
    Option.map made_with (recording items ty)
  | Some { definition = { quantified = _ :: _; _ }; _ } | None -> None
