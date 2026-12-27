(* Kinds: see kinds.mli. *)

let max_files = 16

let same_identification structures =
  Kind.alike
    (fun { Kind.identification; _ } -> identification)
    (List.concat_map (fun { Kind.kinds; _ } -> kinds) structures)

(* A pad that is left at no end of the kind of pads, with that kind's ends. *)
let unknown_end structures =
  let kinds = List.concat_map (fun { Kind.kinds; _ } -> kinds) structures in
  let ends =
    match List.find_opt (fun { Kind.name; _ } -> String.equal name Device_kind.pad_kind) kinds with
    | Some { ends; _ } -> ends
    | None -> []
  in
  let of_parameter kind ({ parameter; values; _ } : Kind.parameter) =
    match values with
    | Pad { left_at } when not (List.mem left_at ends) -> Some (kind, parameter, left_at, ends)
    | Pad _ | Flag | Integers _ | Words _ | Bytes _ -> None
  in
  List.find_map
    (fun { Kind.name; parameters; _ } -> List.find_map (of_parameter name) parameters)
    kinds

let rec structures_of declarations =
  List.concat_map
    (fun { Ast.desc; _ } ->
      match desc with
      | Ast.Local { visible; hidden = _ } -> structures_of visible
      | Ast.Structure bindings ->
        List.map (fun { Ast.desc; _ } -> desc.Ast.structure_name) bindings
      | Val _ | Fun _ | Type _ | Datatype _ | Datatype_replication _
      | Open _ | Signature _ -> [])
    declarations

exception Refused of string

let with_product files =
  let refuse path reason =
    let path = Source_text.escaped_path (Source_text.path path) in
    raise (Refused (path ^ ": " ^ reason))
  in
  let release = Basis.kinds () in
  let owned_by owner names = 
    List.map (fun name -> (Kind.folded name, (owner, name))) names
  in
  let taken =
    owned_by "the Basis" (structures_of (Basis.declarations ()).items)
    @ owned_by "every app" [ Infer.services_structure ]
    @ owned_by "this smlmc's release"
        (List.map (fun { Kind.structure; _ } -> structure) release)
  in
  let add (taken, structures) (path, text) =
    match Kind.read ~path text with
    | Error reason -> raise (Refused reason)
    | Ok { structure; basis = true; _ } ->
      refuse path
        (Printf.sprintf
           "structure %s: the Basis stands behind none but the kinds of the \
            release: remove the key basis"
           structure)
    | Ok ({ structure; basis = false; _ } as declared) ->
      Option.iter
        (fun (owner, name) ->
          refuse path
            (Printf.sprintf "structure %s: %s has a structure %s" structure
               owner name))
        (List.assoc_opt (Kind.folded structure) taken);
      ( owned_by "another of the files" [ structure ] @ taken,
        declared :: structures )
  in
  match List.fold_left add (taken, release) files with
  | exception Refused reason -> Error reason
  | _, structures -> (
    match (same_identification structures, unknown_end structures) with
    | Some (a, b), _ ->
      Error
        (Printf.sprintf "the kinds %s and %s have one identification" a.name
           b.name)
    | None, Some (kind, parameter, left_at, ends) ->
      Error
        (Printf.sprintf "the kind %s: its pad %s is left at %s, which is none of the ends of %s: %s"
           kind parameter left_at Device_kind.pad_kind (String.concat ", " ends))
    | None, None ->
      let compared a b = String.compare a.Kind.structure b.Kind.structure in
      Ok (List.sort compared structures))
