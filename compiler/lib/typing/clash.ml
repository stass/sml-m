(* Clash: what to write where a value of one type stands in the place of another.
   Entry points: [between], [conversions], [advice], [number].  Callers: Infer, which has the
   functions of the Basis at hand; Type_error, which prints the text.

   The advice rests on the two types alone.  Only types without arguments are judged,
   such as [int], [bool] and [Time.duration]; of two tuples, since a function of
   several values takes them as one, the first two parts that are such types and
   differ. *)

type t = { expected : Types.tycon; found : Types.tycon }

let rec between ~expected ~found =
  match (Types.constant expected, Types.constant found) with
  | Some expected, Some found ->
      if Types.same_tycon expected found then None else Some { expected; found }
  | Some _, None | None, Some _ -> None
  | None, None -> (
      match (Types.view expected, Types.view found) with
      | Tuple expected, Tuple found when List.compare_lengths expected found = 0 ->
          List.find_map
            (fun (expected, found) -> between ~expected ~found)
            (List.combine expected found)
      | ( (Tuple _ | Constructed _ | Variable _ | Function _ | Record _),
          (Tuple _ | Constructed _ | Variable _ | Function _ | Record _) ) ->
          None)

(* A conversion by its name: `fromSeconds`, `toString`, and the four roundings.
   Other functions between two types, such as `String.size`, measure or look up. *)
let names_conversion name =
  let opens_with word =
    String.starts_with ~prefix:word name
    && String.length name > String.length word
    && Char.uppercase_ascii name.[String.length word] = name.[String.length word]
  in
  opens_with "from" || opens_with "to"
  || List.exists (String.equal name) [ "round"; "floor"; "ceil"; "trunc" ]

let scheme_of : Env.entry -> Types.scheme option = function
  | Value { scheme; _ } -> Some scheme
  | Primitive (Named_reference named) -> Some (Initial.primitive_scheme named)
  | Primitive (Overload_reference _ | Service_reference _ | Spawn_reference _)
  | Constructor _ | Constructor_value _ | Build _ | Spawn ->
      None

let converts { expected; found } (scheme : Types.scheme) =
  let is wanted ty = Option.fold ~none:false ~some:(Types.same_tycon wanted) (Types.constant ty) in
  match (scheme.quantified, Types.view scheme.body) with
  | [], Function { domain; range } -> is found domain && is expected range
  | [], (Tuple _ | Constructed _ | Variable _ | Record _) | _ :: _, _ -> false

(* More than these are no advice. *)
let most_conversions = 4

let conversions env clash =
  let of_structure (structure, members) =
    List.filter_map
      (fun name ->
        let scheme = Option.bind (Env.find members name) scheme_of in
        if names_conversion name && Option.fold ~none:false ~some:(converts clash) scheme then
          Some (structure ^ "." ^ name)
        else None)
      (Env.names members Values)
  in
  let names = List.concat_map of_structure (Env.without_second_names (Env.structures env)) in
  if List.compare_length_with names most_conversions > 0 then [] else names

type number = Integer_number | Float_number | Not_a_number

let number : Types.tycon -> number = function
  | Builtin (Integer _) -> Integer_number
  | Builtin (Float _) -> Float_number
  | Builtin
      ( Bool | Char | String | List | Option | Result | Ref | Array | Vector | Bytes | Bits
      | Pid | Mailbox | Service | Reply_to | Device | Kind _ )
  | Datatype _ | Abstract _ ->
      Not_a_number

let advice { expected; found } ~conversions =
  let named tycon = Prose.with_article (Types.printed_name (Types.tycon_name tycon)) in
  let written =
    match (number expected, number found) with
    | Integer_number, Float_number ->
        Printf.sprintf "; %s is a whole number, written without a point" (named expected)
    | Float_number, Integer_number ->
        Printf.sprintf "; %s is written with a point, as 2.0" (named expected)
    | (Integer_number | Float_number | Not_a_number), _ ->
        if Types.same_tycon expected (Builtin Bool) then
          "; a bool is `true` or `false`, or what a comparison gives, as `n > 0` does"
        else ""
  in
  match conversions with
  | [] -> written
  | _ :: _ ->
      let names = List.map (Printf.sprintf "`%s`") conversions in
      Printf.sprintf "%s; %s makes %s of %s" written (Prose.joined ~last:"or" names)
        (named expected) (named found)
