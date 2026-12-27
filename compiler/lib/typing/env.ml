(* Env: the environment, four maps from a name to its meaning, one each for
   values, types, structures and signatures, as SML keeps the name spaces apart.
   A structure's meaning is the environment its body made: what its
   declarations bound, and nothing of the scope around it.  Opening one
   merges its maps into the scope's, so an [open] costs its structure's
   size once and keeps no copy of its names.  Entry points: [find],
   [find_type], [find_structure], [find_signature], [abbreviation], [constructor_scope],
   [constructors], [extend], [bindings], [names], [binds], [structures],
   [without_second_names], [size].  Callers: Initial, Infer. *)

module Names = Map.Make (String)

type entry =
  | Value of { var : Value_var.t; scheme : Types.scheme }
  | Constructor of { con : Constructor.t; scheme : Types.scheme }
  | Constructor_value of { con : Constructor.t; scheme : Types.scheme }
  | Primitive of Primitive.reference
  | Build of unit Build_form.destination
  | Spawn

type t = {
  values : entry Names.t;
  types : type_meaning Names.t;
  structures : t Names.t;
  signatures : signature Names.t;
}

and type_meaning = { definition : Types.scheme; constructors : t }
and signature = { written_in : t; specifications : Ast.specification Ast.node list }

type binding =
  | Value_name of { name : string; entry : entry }
  | Type_name of { name : string; meaning : type_meaning }
  | Structure_name of { name : string; structure : t }
  | Signature_name of { name : string; signature : signature }
  | Opened of t

let empty =
  { values = Names.empty; types = Names.empty; structures = Names.empty; signatures = Names.empty }

let find env name = Names.find_opt name env.values

let find_type env name = Names.find_opt name env.types

let abbreviation name definition =
  Type_name { name; meaning = { definition; constructors = empty } }

let constructor_scope constructors =
  let bind values ((con : Constructor.t), scheme) =
    Names.add con.name (Constructor { con; scheme }) values
  in
  { empty with values = List.fold_left bind Names.empty constructors }

let constructors env =
  List.filter_map
    (function
      | _, Constructor { con; scheme } -> Some (con, scheme)
      | _, (Value _ | Constructor_value _ | Primitive _ | Build _ | Spawn) -> None)
    (Names.bindings env.values)

let find_structure env path =
  List.fold_left
    (fun found name ->
      Option.bind found (fun structure ->
          Names.find_opt name structure.structures))
    (Some env)
    path

let find_signature env name = Names.find_opt name env.signatures

let add env = function
  | Value_name { name; entry } ->
      { env with values = Names.add name entry env.values }
  | Type_name { name; meaning } ->
      { env with types = Names.add name meaning env.types }
  | Structure_name { name; structure } ->
      { env with structures = Names.add name structure env.structures }
  | Signature_name { name; signature } ->
      { env with signatures = Names.add name signature env.signatures }
  | Opened structure ->
      let opened _ _ inner = Some inner in
      { env with
        values = Names.union opened env.values structure.values;
        types = Names.union opened env.types structure.types;
        structures = Names.union opened env.structures structure.structures;
      }

let extend env bindings = List.fold_left add env bindings

let bindings env =
  List.map (fun (name, entry) -> Value_name { name; entry })
    (Names.bindings env.values)
  @ List.map
      (fun (name, meaning) -> Type_name { name; meaning })
      (Names.bindings env.types)
  @ List.map
      (fun (name, structure) -> Structure_name { name; structure })
      (Names.bindings env.structures)
  @ List.map
      (fun (name, signature) -> Signature_name { name; signature })
      (Names.bindings env.signatures)

type space = Values | Constructors | Types | Structures | Signatures

let keys names = List.map fst (Names.bindings names)

let names env = function
  | Values -> keys env.values
  | Constructors -> List.map (fun ((con : Constructor.t), _) -> con.name) (constructors env)
  | Types -> keys env.types
  | Structures -> keys env.structures
  | Signatures -> keys env.signatures

let binds env space name =
  match space with
  | Values -> Names.mem name env.values
  | Constructors -> (
      match find env name with
      | Some (Constructor _) -> true
      | Some (Value _ | Constructor_value _ | Primitive _ | Build _ | Spawn) | None -> false)
  | Types -> Names.mem name env.types
  | Structures -> Names.mem name env.structures
  | Signatures -> Names.mem name env.signatures

let structures env = Names.bindings env.structures

let rec without_second_names = function
  | [] -> []
  | (_, members) :: rest when List.exists (fun (_, same) -> members == same) rest ->
      without_second_names rest
  | structure :: rest -> structure :: without_second_names rest

let size env =
  Names.cardinal env.values + Names.cardinal env.types
  + Names.cardinal env.structures
