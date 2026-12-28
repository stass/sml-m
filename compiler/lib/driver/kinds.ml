(* Kinds: see kinds.mli. *)

let max_files = 16

let same_identification structures =
  Kind.alike
    (fun { Kind.identification; _ } -> identification)
    (List.concat_map (fun { Kind.kinds; _ } -> kinds) structures)

(* Why a pad is refused that is left at no end of the kind of pads, or read with no
   pull of the kind of inputs. *)
let refused_pad structures =
  let kinds = List.concat_map (fun { Kind.kinds; _ } -> kinds) structures in
  let named kind = List.find_opt (fun { Kind.name; _ } -> String.equal name kind) kinds in
  let ends =
    match named Kind.pad_kind with
    | Some { ends; _ } -> ends
    | None -> []
  in
  (* The pull is the one parameter of an input, which the engine holds a table to. *)
  let pulls =
    match named Kind.input_kind with
    | Some { parameters = [ { parameter; values; _ } ]; _ }
      when String.equal parameter Kind.pull_parameter -> (
      match values with
      | Words words -> words
      | Flag | Integers _ | Bytes _ | Pad _ -> [])
    | Some _ | None -> []
  in
  let of_parameter kind ({ parameter; values; _ } : Kind.parameter) =
    let refused how whose words =
      Some
        (Printf.sprintf "the kind %s: its pad %s is %s of %s: %s" kind parameter how whose
           (String.concat ", " words))
    in
    match values with
    | Pad { left_at; _ } when not (List.mem left_at ends) ->
      refused (Printf.sprintf "left at %s, which is none of the ends" left_at) Kind.pad_kind ends
    | Pad { pull = Some pull; _ } when not (List.mem pull pulls) ->
      refused (Printf.sprintf "read with the pull %s, which is none of those" pull) Kind.input_kind
        pulls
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
    match (same_identification structures, refused_pad structures) with
    | Some (a, b), _ ->
      Error
        (Printf.sprintf "the kinds %s and %s have one identification" a.name
           b.name)
    | None, Some reason -> Error reason
    | None, None ->
      let compared a b = String.compare a.Kind.structure b.Kind.structure in
      Ok (List.sort compared structures))
