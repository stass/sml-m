(* Clash: what to write where a value of one type stands in the place of another.
   Entry points: [place], [conversions], [advice], [number].  Callers: Infer, which has the
   functions in scope at hand; Type_error, which prints the text.

   The advice rests on the two types and on what was applied to the value.  A function
   of several values takes them as one tuple, so two tuples of one length are compared
   part by part.  Its work is linear in the parts of the two. *)

type argument = Unit | Named | Computed

type called = { name : Ast.long_name; earlier : int }

type applied =
  | Function of { called : called option; range : Types.t; argument : argument }
  | Operator of { symbol : string; range : Types.t; left_call : (Ast.long_name * Types.t) option }

type number = Integer_number | Float_number | Not_a_number

let integer : Types.tycon -> Types.integer option = function
  | Builtin (Integer integer) -> Some integer
  | Builtin
      ( Float _ | Bool | Char | String | List | Option | Result | Ref | Array | Vector | Bytes
      | Bits | Pid | Mailbox | Service | Reply_to | Device | Kind _ )
  | Datatype _ | Abstract _ ->
      None

let number : Types.tycon -> number = function
  | Builtin (Integer _) -> Integer_number
  | Builtin (Float _) -> Float_number
  | Builtin
      ( Bool | Char | String | List | Option | Result | Ref | Array | Vector | Bytes | Bits
      | Pid | Mailbox | Service | Reply_to | Device | Kind _ )
  | Datatype _ | Abstract _ ->
      Not_a_number

(* Whether only a structure of its own makes values of the type, such as [Time.duration]:
   of an [int] or a [string] many functions give one that is no other form of what they
   took. *)
let is_made_by_its_structure : Types.tycon -> bool = function
  | Datatype _ | Abstract _ -> true
  | Builtin
      ( Integer _ | Float _ | Bool | Char | String | List | Option | Result | Ref | Array | Vector
      | Bytes | Bits | Pid | Mailbox | Service | Reply_to | Device | Kind _ ) ->
      false

(* A type may be an open variable, or a literal's, which is one number type or another. *)
let is_open ty =
  match Types.view ty with
  | Variable _ -> Option.is_none (Types.constant ty)
  | Constructed _ | Function _ | Tuple _ | Record _ -> false

let is_literal ty =
  match Types.view ty with
  | Variable _ -> Option.is_some (Types.constant ty)
  | Constructed _ | Function _ | Tuple _ | Record _ -> false

(* Whether a literal, or what only literals gave a type, can be of the type [other], where
   [default] is what it is without a reason to be another. *)
let literal_fits ~default other =
  let is_signed integer = (Types.integer_range integer).negative_limit <> 0L in
  match (integer default, integer other) with
  | Some default, Some other -> is_signed default || not (is_signed other)
  | Some _, None | None, Some _ -> false
  | None, None -> number default = Float_number && number other = Float_number

let same_constants one other =
  match (Types.constant one, Types.constant other) with
  | Some one_tycon, Some other_tycon ->
      Types.same_tycon one_tycon other_tycon
      || (is_literal one && literal_fits ~default:one_tycon other_tycon)
      || (is_literal other && literal_fits ~default:other_tycon one_tycon)
  | Some _, None | None, Some _ -> is_open one || is_open other
  | None, None -> true

(* Whether the two can still be one type, as far as their outermost form tells and the
   types without arguments below it, which tell one kind of device from another. *)
let may_be_one one other =
  is_open one || is_open other
  ||
  match (Types.view one, Types.view other) with
  | Tuple one, Tuple other -> List.compare_lengths one other = 0
  | Function _, Function _ | Record _, Record _ -> true
  | Constructed one, Constructed other ->
      Types.same_tycon one.tycon other.tycon && List.equal same_constants one.args other.args
  | Variable _, (Variable _ | Constructed _) | Constructed _, Variable _ -> same_constants one other
  | (Tuple _ | Constructed _ | Variable _ | Function _ | Record _), _ -> false

(* A part of the value, the first at 0. *)
type part = { at : int; expected : Types.t; found : Types.t }

(* The parts of two tuples of one length side by side, or nothing. *)
let parts ~expected ~found =
  match (Types.view expected, Types.view found) with
  | Tuple expected, Tuple found when List.compare_lengths expected found = 0 ->
      List.mapi (fun at (expected, found) -> { at; expected; found }) (List.combine expected found)
  | (Tuple _ | Constructed _ | Variable _ | Function _ | Record _), _ -> []

let differs { expected; found; at = _ } = not (may_be_one expected found)

(* The two types that keep one from the other, looking into tuples. *)
let rec innermost ~expected ~found =
  if not (may_be_one expected found) then Some (expected, found)
  else
    List.find_map
      (fun { expected; found; at = _ } -> innermost ~expected ~found)
      (parts ~expected ~found)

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

(* Whether a function of the type takes another argument after [earlier] of them. *)
let rec takes_after earlier ty =
  match Types.view ty with
  | Function { range; _ } -> earlier = 0 || takes_after (earlier - 1) range
  | Tuple _ | Constructed _ | Variable _ | Record _ -> false

let scheme_of : Env.entry -> Types.scheme option = function
  | Value { scheme; _ } -> Some scheme
  | Primitive (Named_reference named) -> Some (Initial.primitive_scheme named)
  | Primitive (Overload_reference _ | Service_reference _ | Spawn_reference _)
  | Constructor _ | Constructor_value _ | Build _ | Spawn ->
      None

(* Whether the two are one type without arguments, or with such types as its arguments,
   as a device's kind is.  A literal's type is the one it defaults to. *)
let is_exactly wanted ty =
  let same one other =
    match (Types.constant one, Types.constant other) with
    | Some one, Some other -> Types.same_tycon one other
    | (Some _ | None), _ -> false
  in
  same wanted ty
  ||
  match (Types.view wanted, Types.view ty) with
  | Constructed one, Constructed other ->
      Types.same_tycon one.tycon other.tycon && List.equal same one.args other.args
  | (Constructed _ | Variable _ | Tuple _ | Function _ | Record _), _ -> false

let takes_more_than earlier entry =
  Option.fold ~none:false
    ~some:(fun (scheme : Types.scheme) -> takes_after earlier scheme.body)
    (scheme_of entry)

let converts ~expected ~found (scheme : Types.scheme) =
  match (scheme.quantified, Types.view scheme.body) with
  | [], Function { domain; range } -> is_exactly found domain && is_exactly expected range
  | [], (Tuple _ | Constructed _ | Variable _ | Record _) | _ :: _, _ -> false

(* More than these are no advice. *)
let most_conversions = 4

(* A program can open one large structure in thousands of others: past so many structures
   and names in them none is looked at, which no program that a person writes meets. *)
let most_structures = 300

let most_names = 20_000

let is_searched structures =
  let rec fit names = function
    | [] -> true
    | (_, members) :: rest ->
        let names = names - Env.size members in
        names >= 0 && fit names rest
  in
  List.compare_length_with structures most_structures <= 0 && fit most_names structures

let conversions env ~expected ~found =
  let structures = Env.structures env in
  match innermost ~expected ~found with
  | None -> []
  | Some _ when not (is_searched structures) -> []
  | Some (expected, found) ->
      let any_name =
        Option.fold ~none:false ~some:is_made_by_its_structure (Types.constant expected)
      in
      let of_structure (structure, members) =
        List.filter_map
          (fun name ->
            let scheme = Option.bind (Env.find members name) scheme_of in
            if
              (any_name || names_conversion name)
              && Option.fold ~none:false ~some:(converts ~expected ~found) scheme
            then Some (structure ^ "." ^ name)
            else None)
          (Env.names members Values)
      in
      let names = List.concat_map of_structure (Env.without_second_names structures) in
      if List.compare_length_with names most_conversions > 0 then [] else names

let named ty = Prose.with_article (Types.describe_one ty)

(* What a value of the type expected is, and what makes one of the type found. *)
let conversion_text ~conversions (expected, found) =
  let written =
    match (Types.constant expected, Types.constant found) with
    | Some expected_tycon, Some found_tycon -> (
        match (number expected_tycon, number found_tycon) with
        | Integer_number, Float_number ->
            Printf.sprintf "; %s is a whole number, written without a point" (named expected)
        | Float_number, Integer_number ->
            Printf.sprintf "; %s is written with a point, as 2.0" (named expected)
        | (Integer_number | Float_number | Not_a_number), _ ->
            if Types.same_tycon expected_tycon (Builtin Bool) then
              "; a bool is `true` or `false`, or what a comparison gives, as `n > 0` does"
            else "")
    | (Some _ | None), _ -> ""
  in
  match conversions with
  | [] -> written
  | _ :: _ ->
      let names = List.map (fun name -> "`" ^ Types.printed_name name ^ "`") conversions in
      Printf.sprintf "%s; %s makes %s of %s" written (Prose.joined ~last:"or" names) (named expected)
        (named found)

let fits ~expected ~found = Option.is_none (innermost ~expected ~found)

let written (name : Ast.long_name) =
  Types.printed_name (String.concat "." (name.qualifiers @ [ name.name ]))

let subject = function Some name -> "`" ^ written name ^ "`" | None -> "the function"

let head name = Option.fold ~none:"f" ~some:written name

let letters count = if count <= 4 then List.take count [ "a"; "b"; "c"; "d" ] else [ "a"; "b"; "..." ]

let takes_together name count =
  Printf.sprintf "%s takes %d values together, as in `%s (%s)`" (subject name) count (head name)
    (String.concat ", " (letters count))

let result_of ty =
  match Types.view ty with
  | Function { range; _ } -> Some range
  | Tuple _ | Constructed _ | Variable _ | Record _ -> None

(* Whether the value is a function whose result is of the type expected. *)
let awaits_argument ~expected ~found =
  Option.is_none (result_of expected)
  && Option.fold ~none:false ~some:(fun found -> fits ~expected ~found) (result_of found)

let is_unit ty =
  match Types.view ty with
  | Tuple [] -> true
  | Tuple (_ :: _) | Constructed _ | Variable _ | Function _ | Record _ -> false

(* Of a function that takes another number of values than stand here, if it does. *)
let count_text name ~range ~argument ~expected ~found =
  let text format = Printf.ksprintf Option.some format in
  match (Types.view expected, Types.view found) with
  | Tuple expected, Tuple found when List.compare_lengths expected found = 0 -> None
  | Tuple (_ :: _ as expected), other ->
      let here =
        match (other, argument) with
        | Tuple [], Unit -> "none stands here"
        | Tuple [], (Named | Computed) -> "what stands here gives none"
        | Tuple (_ :: _ as found), (Unit | Named | Computed) ->
            Printf.sprintf "%d stand here" (List.length found)
        | (Constructed _ | Variable _ | Function _ | Record _), (Unit | Named | Computed) ->
            "only one stands here"
      in
      text "; %s, and %s" (takes_together name (List.length expected)) here
  | Tuple [], _ -> text "; %s takes no value, as in `%s ()`" (subject name) (head name)
  | (Constructed _ | Variable _ | Function _ | Record _), Tuple [] -> (
      match argument with
      | Unit -> text "; %s takes a value, and `()` is none" (subject name)
      | Named | Computed -> text "; what stands here gives no value, only `()`")
  | (Constructed _ | Variable _ | Function _ | Record _), Tuple found ->
      if Option.is_some (result_of range) then
        text "; %s takes its values one after the other, as in `%s a b`" (subject name) (head name)
      else text "; %s takes one value, and %d stand here" (subject name) (List.length found)
  | ( (Constructed _ | Variable _ | Function _ | Record _),
      (Constructed _ | Variable _ | Function _ | Record _) ) ->
      None

(* The part whose place the value of [first] has, where each of the two is wrong in its own
   place and right in the other's, and every other part is right. *)
let exchanged first parts =
  let is_right part = fits ~expected:part.expected ~found:part.found in
  let takes_its_place other =
    other.at <> first.at
    && (not (is_right other))
    && not (is_open other.expected || is_open other.found)
    && fits ~expected:other.expected ~found:first.found
    && fits ~expected:first.expected ~found:other.found
  in
  Option.bind (List.find_opt takes_its_place parts) (fun other ->
      let stays part = part.at <> first.at && part.at <> other.at in
      if List.for_all is_right (List.filter stays parts) then Some other else None)

(* The function that takes the value as its first argument: after `f a`, what takes the
   next one is what `f a` gives, which has no name. *)
let alone = function
  | Some { name; earlier = 0 } -> Some name
  | Some { earlier = _; name = _ } | None -> None

let place = function
  | Operator { symbol; _ } -> Printf.sprintf "the two sides of `%s`" symbol
  | Function { called = None; _ } -> "the argument of a function"
  | Function { called = Some { name; earlier }; range; argument = _ } ->
      let which =
        match earlier with
        | 0 when Option.is_none (result_of range) -> "argument"
        | 0 -> "first argument"
        | 1 -> "second argument"
        | 2 -> "third argument"
        | _ -> "argument"
      in
      Printf.sprintf "the %s of `%s`" which (written name)

let ordinal = function
  | 0 -> "the first value"
  | 1 -> "the second value"
  | 2 -> "the third value"
  | at -> Printf.sprintf "value %d" (at + 1)

(* Whether [found] is the whole tuple of values that a function takes. *)
let is_all_of ~expected found =
  match parts ~expected ~found with
  | [] -> false
  | parts ->
      let is_right part = (not (is_open part.found)) && not (differs part) in
      List.for_all is_right parts

let side applied at =
  match applied with
  | Some (Operator { symbol; _ }) ->
      Printf.sprintf "the %s side of `%s`" (if at = 0 then "left" else "right") symbol
  | Some (Function _) | None -> ordinal at

(* Of two tuples of one length whose part [first] is the first that differs, where no
   value is out of its place. *)
let type_text applied ~conversions ({ at; expected; found } as first) =
  let judged = innermost ~expected:first.expected ~found:first.found in
  if awaits_argument ~expected ~found then
    Printf.sprintf "; %s is a function that still awaits its argument" (side applied at)
  else
    match Option.fold ~none:"" ~some:(conversion_text ~conversions) judged with
    | "" ->
        let found = named found and expected = named expected in
        if String.equal found expected then
          Printf.sprintf "; %s is of another type with the same name" (side applied at)
        else Printf.sprintf "; %s is %s, where %s belongs" (side applied at) found expected
    | text -> text

let part_text applied ~conversions ~expected first parts =
  let otherwise () = type_text applied ~conversions first in
  match applied with
  | Some (Operator { symbol; range; left_call = Some (name, domain) })
    when first.at = 0 && is_unit first.found
         && (not (is_open domain))
         && fits ~expected:domain ~found:range ->
      let call = written name in
      Printf.sprintf "; `%s x %s y` is read as `(%s x) %s y`: write `%s (x %s y)`" call symbol call
        symbol call symbol
  | Some (Function { called; _ }) -> (
      match exchanged first parts with
      | Some other ->
          Printf.sprintf "; %s and %s are in each other's place" (ordinal first.at)
            (ordinal other.at)
      | None when is_all_of ~expected first.found ->
          Printf.sprintf
            "; %s is itself all that the function takes, perhaps since it stands alone in a call \
             above: %s"
            (ordinal first.at)
            (takes_together (alone called) (List.length parts))
      | None -> otherwise ())
  | Some (Operator _) | None -> otherwise ()

(* Of a value that is no tuple, or one that is not judged part by part. *)
let whole_text applied ~conversions ~expected ~found =
  if awaits_argument ~expected ~found then
    match applied with
    | Some (Function { called; argument = Named; _ }) ->
        Printf.sprintf
          "; a function stands here without its argument: write the two in parentheses, as in `%s \
           (%s)`"
          (head (alone called))
          (match Types.view found with
          | Function { domain; _ } when is_unit domain -> "g ()"
          | Function _ | Tuple _ | Constructed _ | Variable _ | Record _ -> "g x")
    | Some (Function { argument = Unit | Computed; _ } | Operator _) | None ->
        "; what stands here is a function that still awaits its argument"
  else Option.fold ~none:"" ~some:(conversion_text ~conversions) (innermost ~expected ~found)

let advice ~applied ~expected ~found ~conversions =
  let counted =
    match applied with
    | Some (Function { called; range; argument }) ->
        count_text (alone called) ~range ~argument ~expected ~found
    | Some (Operator _) | None -> None
  in
  let parts = parts ~expected ~found in
  let is_wrong part = not (fits ~expected:part.expected ~found:part.found) in
  match (counted, List.find_opt is_wrong parts) with
  | Some text, _ -> text
  | None, Some first -> part_text applied ~conversions ~expected first parts
  | None, None -> whole_text applied ~conversions ~expected ~found
