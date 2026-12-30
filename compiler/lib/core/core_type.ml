(* Core_type: leaf types of the core IR and the identities of datatype
   instances, numbered from a supply in the order monomorphization meets
   them, so the numbering is deterministic.  Callers: Core_name (a
   variable's type), Core_ir, Core_check, Core_print. *)

type datatype = { id : int; name : string; at : Span.t; enumeration : bool }

type supply = { mutable next_id : int }

let supply () = { next_id = 0 }

let datatype supply name span ~enumeration =
  let id = supply.next_id in
  supply.next_id <- id + 1;
  { id; name; at = span; enumeration }

(* Identity is the value itself: numbers from two supplies can collide. *)
let same_datatype (a : datatype) b = a == b

let compare_datatype a b = Int.compare a.id b.id

let datatype_span datatype = datatype.at

let datatype_name datatype = datatype.name
let datatype_text datatype = Printf.sprintf "%s.%d" datatype.name datatype.id

type mark = Types.mark = Local | Plain

type marks = { parameter_marks : mark list; result_marks : mark list }

type leaf =
  | Integer of Types.integer
  | Float of Types.float_format
  | Bool
  | Char
  | Datatype of datatype
  | Ref of leaf list
  | Array of leaf list
  | Vector of leaf list
  | Owner
  | Writer
  | Function of function_type

and function_type = {
  passes_region : bool;
  parameters : leaf list;
  results : leaf list;
  marks : marks;
}

let borrows = function
  | Integer _ | Float _ | Bool | Char -> false
  | Datatype datatype -> not datatype.enumeration
  | Ref _ | Array _ | Vector _ | Owner | Writer | Function _ -> true

(* The one place a leaf meets its mark: [Plain] wherever the leaf does
   not borrow, so a mark there can make no two types differ. *)
let position (leaf, mark) = if borrows leaf then mark else Plain

let function_type ~passes_region ~parameters ~results =
  {
    passes_region;
    parameters = List.map fst parameters;
    results = List.map fst results;
    marks =
      {
        parameter_marks = List.map position parameters;
        result_marks = List.map position results;
      };
  }

let unmarked_function ~parameters ~results =
  let plain leaf = (leaf, Plain) in
  function_type ~passes_region:false ~parameters:(List.map plain parameters)
    ~results:(List.map plain results)

let unmarked ~parameters ~results =
  {
    parameter_marks = List.map (Fun.const Plain) parameters;
    result_marks = List.map (Fun.const Plain) results;
  }

(* One value is equal to itself without a walk of it: the types of a chain of
   instances share what each holds of the one before. *)
let rec equal a b =
  a == b
  ||
  match (a, b) with
  | Integer x, Integer y -> x = y
  | Float x, Float y -> x = y
  | Bool, Bool | Char, Char | Owner, Owner | Writer, Writer -> true
  | Datatype x, Datatype y -> same_datatype x y
  | Ref x, Ref y | Array x, Array y | Vector x, Vector y ->
      List.equal equal x y
  | Function x, Function y ->
      Bool.equal x.passes_region y.passes_region
      && List.equal equal x.parameters y.parameters
      && List.equal equal x.results y.results
      && x.marks = y.marks
  | ( ( Integer _ | Float _ | Bool | Char | Datatype _ | Ref _ | Array _
      | Vector _ | Owner | Writer | Function _ ),
      _ ) ->
      false

(* A datatype by its number, which its one instance holds, so equal
   leaves hash alike.  Every leaf of a list counts: Hashtbl.hash reads a few of
   a list's and no more, so types that differ in a later one would meet in one
   bucket. *)
let rec hash leaf =
  match leaf with
  | Integer integer -> Hashtbl.hash (0, integer)
  | Float format -> Hashtbl.hash (1, format)
  | Bool -> 2
  | Char -> 3
  | Datatype datatype -> Hashtbl.hash (4, datatype.id)
  | Ref leaves -> hash_list 5 leaves
  | Array leaves -> hash_list 6 leaves
  | Vector leaves -> hash_list 7 leaves
  | Owner -> 9
  | Writer -> 10
  | Function { passes_region; parameters; results; marks } ->
      Hashtbl.hash (passes_region, hash_list 8 parameters, hash_list 11 results, marks)

and hash_list tag leaves =
  List.fold_left (fun found leaf -> Hashtbl.hash (found, hash leaf)) tag leaves

let integer_rank : Types.integer -> int = function
  | I8 -> 0
  | I16 -> 1
  | I32 -> 2
  | I64 -> 3
  | U8 -> 4
  | U16 -> 5
  | U32 -> 6
  | U64 -> 7

(* The order between leaf types of different constructors.  The match
   names every constructor, so a new leaf type gets a rank of its own. *)
let rank = function
  | Integer _ -> 0
  | Float _ -> 1
  | Bool -> 2
  | Char -> 3
  | Datatype _ -> 4
  | Ref _ -> 5
  | Array _ -> 6
  | Vector _ -> 7
  | Function _ -> 8
  | Owner -> 9
  | Writer -> 10

let mark_rank = function Plain -> 0 | Local -> 1

(* Leaf types of one constructor compare by what they carry; any other
   pair by rank, which differs between different constructors. *)
let rec compare a b =
  if a == b then 0
  else
    match (a, b) with
    | Integer x, Integer y -> Int.compare (integer_rank x) (integer_rank y)
    | Float x, Float y -> Int.compare (Float_pattern.width x) (Float_pattern.width y)
    | Datatype x, Datatype y -> compare_datatype x y
    | Ref x, Ref y | Array x, Array y | Vector x, Vector y ->
        List.compare compare x y
    | Function x, Function y -> (
        let marks a b = List.compare (fun x y -> Int.compare (mark_rank x) (mark_rank y)) a b in
        let first_nonzero orders = Option.value ~default:0 (List.find_opt (( <> ) 0) orders) in
        first_nonzero
          [
            Bool.compare x.passes_region y.passes_region;
            List.compare compare x.parameters y.parameters;
            List.compare compare x.results y.results;
            marks x.marks.parameter_marks y.marks.parameter_marks;
            marks x.marks.result_marks y.marks.result_marks;
          ])
    | ( ( Integer _ | Float _ | Bool | Char | Datatype _ | Ref _ | Array _
        | Vector _ | Owner | Writer | Function _ ),
        _ ) ->
        Int.compare (rank a) (rank b)

(* Into one buffer, so the text of a type of n nodes copies its bytes once
   and not once for each level around them. *)
let rec add_text buffer leaf =
  let word = Buffer.add_string buffer in
  let object_of held kind =
    add_product buffer (List.map (Fun.flip add_text) held);
    word kind
  in
  match leaf with
  | Integer integer -> word (Types.integer_name integer)
  | Float F32 -> word "f32"
  | Float F64 -> word "real"
  | Bool -> word "bool"
  | Char -> word "char"
  | Datatype datatype -> word (datatype_text datatype)
  | Ref held -> object_of held " ref"
  | Array element -> object_of element " array"
  | Vector element -> object_of element " vector"
  | Owner -> word "owner"
  | Writer -> word "writer"
  | Function { passes_region; parameters; results; marks } ->
      (* The region a function type passes comes first, as the source writes it. *)
      let region = if passes_region then [ Fun.flip Buffer.add_string "region" ] else [] in
      word "(";
      add_product buffer (region @ List.map2 add_marked parameters marks.parameter_marks);
      word " -> ";
      add_product buffer (List.map2 add_marked results marks.result_marks);
      word ")"

(* A leaf of a function type's argument or result, marked [local] written
   so. *)
and add_marked leaf mark buffer =
  (match mark with Local -> Buffer.add_string buffer "local " | Plain -> ());
  add_text buffer leaf

(* The leaves an object holds, written before [ref], [array] or [vector], or
   a function type's argument or result, each part added by its function:
   [unit], one part, or a parenthesized product. *)
and add_product buffer = function
  | [] -> Buffer.add_string buffer "unit"
  | [ add ] -> add buffer
  | first :: others ->
      Buffer.add_char buffer '(';
      first buffer;
      List.iter
        (fun add ->
          Buffer.add_string buffer " * ";
          add buffer)
        others;
      Buffer.add_char buffer ')'

let text leaf =
  let buffer = Buffer.create 64 in
  add_text buffer leaf;
  Buffer.contents buffer
