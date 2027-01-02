(* Type_error: the problems typing reports and their text.  Entry point:
   [describe].  Callers: Infer (raises the problems), the front end and
   tests (print them). *)

type role =
  | Applied_function
  | Application_argument of Clash.applied
  | Read_ref
  | Spawned_entry
  | Spawned_messages
  | If_condition
  | If_branches
  | While_condition
  | Guard
  | Andalso_operand
  | Orelse_operand
  | Match_patterns
  | Match_bodies
  | Parse_arms
  | List_elements
  | Val_pattern
  | Val_star_definition
  | Val_star_pattern
  | Val_star_rest
  | Clause_parameter
  | Clause_result
  | Constructor_argument
  | Annotation
  | Selected_record
  | At_region
  | Region_limit
  | Bit_layout_name
  | Build_target
  | Builder_term

type float_name = Float_compare | Float_sign | Float_from_large

type region_problem =
  | At_no_object
  | At_not_region of string
  | Val_rec_at
  | Region_as_value of string
  | Region_out_of_scope of string
  | Not_innermost of { named : string; innermost : string }
  | Partial_application of string
  | Region_parameters
  | Type_holds_region of Types.t
  | Instance_holds_region of Types.t

type not_replicable =
  | Hidden_constructors
  | Abbreviation
  | No_datatype

type problem =
  | Mismatch of {
      role : role;
      expected : Types.t;
      found : Types.t;
      fixed_by : Types.fixer option;
      conversions : string list;
    }
  | Not_a_function of { found : Types.t; argument : Span.t }
  | Not_admitted of {
      use : Types.use;
      ty : Types.t;
      equality : Types.use option;
    }
  | No_common_type of { first : Types.use; second : Types.use }
  | Cyclic of { role : role; expected : Types.t; found : Types.t }
  | Beyond_bound of Types.bound
  | Unbound of Unbound.t
  | Unbound_print
  | Unbound_time_now
  | Unbound_from_large
  | Unbound_vector_max_len
  | Unbound_float_name of { structure : string; name : float_name }
  | Not_a_constructor
  | Constructor_needs_argument
  | Constructor_takes_no_argument
  | Operator_not_constructor of Infix.t
  | Constructor_rebound
  | Capital_binder of string
  | Duplicate_binder
  | Clause_name_differs
  | Clause_arity_differs
  | Val_rec_not_variable
  | Val_rec_not_fn
  | Stray_builder
  | Build_function_misused of {
      name : string;
      destination : unit Build_form.destination;
    }
  | Spawn_misused of { name : string }
  | Bit_layout of Bit_layout_check.finding list
  | Bit_subject_open
  | Literal_out_of_range of Types.integer
  | Float_literal_infinite of Types.float_format
  | Float_literal_pattern
  | Equality_open
  | Undetermined_binding of { ty : Types.t; kept_application : bool }
  | Service_type_open of { class_name : string; entry : Ast.long_name }
  | Entry_messages of {
      class_name : string;
      entry : Ast.long_name;
      argument : Types.t;
      found : Types.t;
      expected : Types.t;
      fixed_at : Span.t;
    }
  | Entry_without_mailbox of {
      class_name : string;
      entry : Ast.long_name;
      devices : Process_entry.device list;
      expected : Types.t;
      fixed_at : Span.t;
    }
  | Services_declared
  | Sounds_declared
  | Sounds_of_a_library of { library : string }
  | Sounds_of_a_kind
  | Type_arity of { takes : int; given : int }
  | Unbound_type_variable of string
  | Type_variable_not_generalized of string
  | Duplicate_type_variable
  | Duplicate_type_name
  | Qualified_variable
  | Duplicate_structure_name
  | Nested_structure
  | Library_without_structure of { library : string; structure : string; has_main : bool }
  | Library_structure_taken of { library : string; structure : string }
  | Library_without_recordings of { is_shipped : bool }
  | Duplicate_signature_name
  | Duplicate_specification
  | Equality_type_not_admitted of { name : string; declared : Types.t }
  | Missing_value of string
  | Missing_type of string
  | Missing_structure of string
  | Not_replicable of {
      name : string;
      means : Types.t;
      reason : not_replicable;
    }
  | Not_the_datatype of {
      name : string;
      own_name : string;
      declared : Types.t;
      original : string;
      namesake : bool;
    }
  | Not_a_datatype of { name : string; declared : Types.t }
  | Built_in_datatype of {
      name : string;
      own_name : string;
      built_in : string;
      hidden : bool;
    }
  | Missing_constructor of { datatype : string; constructor : string }
  | Hidden_constructor of { datatype : string; constructor : string }
  | Other_constructor of { datatype : string; constructor : string }
  | Unspecified_constructor of { datatype : string; constructor : string }
  | Constructor_not_matching of {
      name : string;
      specified : Types.t;
      declared : Types.t;
    }
  | Constructor_value_pattern of string
  | Value_not_matching of {
      name : string;
      specified : Types.t;
      declared : Types.t;
    }
  | Value_not_generalized of {
      name : string;
      specified : Types.t;
      declared : Types.t;
    }
  | Type_not_matching of {
      name : string;
      specified : Types.t;
      declared : Types.t;
    }
  | Type_arity_not_matching of {
      name : string;
      specified : int;
      declared : int;
    }
  | Duplicate_constructor
  | Initial_constructor_rebound
  | Not_regular of {
      parameters : (string * Types.t) list;
      use : Types.t;
      parameter : Types.t;
    }
  | Duplicate_label
  | Record_unknown of Types.selector
  | Val_star_not_result of Types.t
  | Val_star_error_types of { passed : Types.t; found : Types.t }
  | Val_star_rest_not_result of Types.t
  | Region of region_problem
  | Local_not_at_position
  | Marks_differ of {
      position : Types.t;
      expected_mark : Types.mark;
      found_mark : Types.mark;
      variable_typed : bool;
    }
  | Val_marks_not_matching of {
      name : string;
      position : Types.t;
      specified_mark : Types.mark;
      binding_mark : Types.mark;
    }
  | Val_marks_fixed_before of {
      name : string;
      position : Types.t;
      specified_mark : Types.mark;
      binding_mark : Types.mark;
      fixed_at : Span.t option;
    }

type t = { span : Span.t; problem : problem }

let role_text = function
  | Applied_function -> "the applied expression, which must be a function"
  | Application_argument applied -> Clash.place applied
  | Read_ref -> "the argument of `!`, which reads what a `ref` holds"
  | Spawned_entry ->
      "the function that a new process starts at, which takes the pair of its argument \
       and its mailbox and returns ()"
  | Spawned_messages ->
      "the messages of a process that this declaration starts, which are of one type, unit \
       where the program leaves it free: write that type in place of a type variable"
  | If_condition -> "the condition of `if`"
  | If_branches -> "the branches of `if`"
  | While_condition -> "the condition of `while`"
  | Guard -> "a guard"
  | Andalso_operand -> "an operand of `andalso`"
  | Orelse_operand -> "an operand of `orelse`"
  | Match_patterns -> "the patterns of a match"
  | Match_bodies -> "the bodies of a match"
  | Parse_arms -> "the arms of `parse`"
  | List_elements -> "the elements of a list"
  | Val_pattern -> "a `val` pattern and its definition"
  | Val_star_definition -> "the definition of a `val*`, which is a `result`"
  | Val_star_pattern -> "a `val*` pattern and the value its `Ok` holds"
  | Val_star_rest ->
      "the declarations and body after a `val*`, which give a `result`"
  | Clause_parameter -> "a parameter of a function's clauses"
  | Clause_result -> "the results of a function's clauses"
  | Constructor_argument -> "the argument of a constructor pattern"
  | Annotation -> "a type annotation"
  | Selected_record -> "the record a field selector applies to"
  | At_region -> "the name after `at`, which is a region"
  | Region_limit -> "the limit of a `region` block, a count of bytes"
  | Bit_layout_name ->
      "a variable a pin names and the type its field binds"
  | Build_target ->
      "the place a build writes to, a region or a writer"
  | Builder_term -> "a builder's term or size and the type it takes"

let applied_of = function
  | Application_argument applied -> Some applied
  | Applied_function | Read_ref | Spawned_entry | Spawned_messages | If_condition | If_branches
  | While_condition | Guard | Andalso_operand | Orelse_operand | Match_patterns | Match_bodies
  | Parse_arms | List_elements | Val_pattern | Val_star_definition | Val_star_pattern
  | Val_star_rest | Clause_parameter | Clause_result | Constructor_argument | Annotation
  | Selected_record | At_region | Region_limit | Bit_layout_name | Build_target | Builder_term ->
      None

let region_text = function
  | At_no_object ->
      "`at` places the object that a constructor, `ref` or `fn` builds \
       where it is written, and this expression builds none: a tuple, \
       record, literal or name needs no placement, so write it without \
       `at`; to place what a call builds, pass the region to a function \
       that allocates in it"
  | At_not_region name ->
      Printf.sprintf
        "`%s` after `at` is not a region in scope: name the `region` block \
         that encloses this, or the function's region parameter"
        name
  | Val_rec_at ->
      "the right-hand side of a `val rec` builds nothing to place: declare \
       the function with `fun`, as `fun walk () = ...`, and place a closure \
       over it in a binding of its own, as `val w = (fn () => walk ()) at r`"
  | Region_as_value name ->
      Printf.sprintf
        "the region `%s` is used here as a value; a region name stands only \
         after `at` and as an argument of a call: pass the region at the \
         call that allocates"
        name
  | Region_out_of_scope name ->
      Printf.sprintf
        "the region `%s` belongs to an enclosing function, and a `fn` or \
         `fun` written inside it does not see it: give this function a \
         region parameter and pass the region at its call"
        name
  | Not_innermost { named; innermost } ->
      Printf.sprintf
        "`%s` is not the innermost region open here, `%s` is: an object \
         placed in an outer region while an inner one is open would be \
         freed with the inner one; allocate in `%s`, or end its block first"
        named innermost innermost
  | Partial_application func ->
      Printf.sprintf
        "`%s` takes its region before its last parameter, so a use of it \
         without all its arguments builds a closure that could hold the \
         region: pass every argument in one call, or write a `fn` that \
         takes the region as its parameter"
        func
  | Region_parameters ->
      "a function takes at most one region parameter: allocate in the \
       innermost region and pass that one alone"
  | Type_holds_region ty ->
      Printf.sprintf
        "the type %s holds `region`, which stands only as the type of a \
         region name and as the argument, or one component of the argument \
         tuple, of a function type: bind the region to a name of its own"
        (Types.describe_one ty)
  | Instance_holds_region ty ->
      Printf.sprintf
        "a type variable is instantiated here with %s, which holds \
         `region`: a polymorphic function or datatype does not take a \
         region; write a function that takes the region as a parameter of \
         its own"
        (Types.describe_one ty)

let bound_text : Types.bound -> string = function
  | Too_deep ->
      Printf.sprintf
        "a type here is nested more than %d deep"
        Types.max_depth
  | Too_much_work ->
      Printf.sprintf
        "the types of this program take more than %d steps to check: a type \
         grows too large"
        Types.max_steps

let two_types expected found =
  match Types.describe [ expected; found ] with
  | [ expected; found ] -> (expected, found)
  | _ -> Internal_error.unlocated "describe answered the wrong count"

(* What an entry with [devices] takes beside its mailbox, as a program writes it. *)
let devices_text = function
  | [] -> "()"
  | _ :: _ as devices ->
      let field ({ field; kind } : Process_entry.device) = field ^ " : " ^ kind in
      Printf.sprintf "{%s}" (String.concat ", " (List.map field devices))

(* What follows "does not apply to" for [=] on a type it refuses. *)
let refused_text : Equality.refused -> string = function
  | On_float ->
      "floats; compare them with `Real.==` and `Real.!=` (`F32.==` and \
       `F32.!=` for f32), or their bit patterns with `toBits`"
  | On_list -> "lists; compare them with `List.collate`"
  | On_ref -> "ref cells; compare what they hold"
  | On_array ->
      "arrays, which have no identity comparison; compare their elements \
       with `Array.collate`"
  | On_vector -> "vectors; compare them with `Vector.collate`"
  | On_bit_string ->
      "`bytes` and `bits`, whose length varies; compare them with \
       `Bytes.equal` or `Bits.equal`"
  | On_device -> "devices, which have no comparison; a process tells its own apart by the \
       names of their fields"
  | On_mailbox ->
      "mailboxes, which have no comparison; compare the addresses that \
       Process.self gives"
  | On_reply_address ->
      "reply addresses, which have no comparison: compare the tokens that `Reply.expect` gave \
       beside them"
  | On_service -> "services, which have no comparison; a program knows each by its name"
  | On_function -> "functions, which have no comparison"
  | On_tuple -> "tuples; compare their components"
  | On_record -> "records; compare their fields"
  | On_datatype ->
      "a datatype with a constructor that takes an argument; compare these \
       with a function that matches both"
  | On_type_variable ->
      "a type variable, which stands for any type; pass a comparison as an \
       argument"
  | On_abstract ->
      "an abstract type its signature specifies with `type`; specify it \
       with `eqtype` if its representation admits `=`, or export a \
       comparison"

(* A use, named as "this" where the diagnostic stands, else with its
   place. *)
let use_text ~here (use : Types.use) =
  let place =
    if Span.equal use.span here then ""
    else Printf.sprintf " at %s" (Span.describe use.span)
  in
  match use.site with
  | Overloaded overload ->
      Printf.sprintf "`%s`%s" (Overload.spelling overload) place
  | Integer_literal ->
      if String.equal place "" then "this integer literal"
      else "the integer literal" ^ place
  | Word_literal ->
      if String.equal place "" then "this word literal"
      else "the word literal" ^ place
  | Float_literal ->
      if String.equal place "" then "this float literal"
      else "the float literal" ^ place
  | Region_limit ->
      if String.equal place "" then "the limit of this `region` block"
      else "the limit of the `region` block" ^ place
  | Bit_subject ->
      if String.equal place "" then "this bit pattern"
      else "the bit pattern" ^ place

let overload_note ~here (use : Types.use) (overload : Overload.t) =
  match overload with
  | Operator (Equality _) ->
      Printf.sprintf
        "; the operand type of %s is one type in its whole top-level \
         declaration: write one helper for each type, or pass the \
         comparison as an argument"
        (use_text ~here use)
  | Operator (Arithmetic _ | Ordering _) | Negate | Absolute ->
      Printf.sprintf
        "; %s is used at one type in its whole top-level declaration"
        (use_text ~here use)

(* A field selector or a pattern with [...], after [here_text] ("this" or
   "the"). *)
let selector_text ~here_text : Types.selector -> string = function
  | Field_selector label ->
      Printf.sprintf "the field selector `#%s`" (Types.printed_name label)
  | Flexible_pattern -> here_text ^ " record pattern with `...`"

let selection_note ~here ({ selector; selection_span } : Types.selection) =
  if Span.equal selection_span here then ""
  else
    Printf.sprintf
      "; the record type of %s at %s is one type in its whole top-level \
       declaration: write one helper for each record type, or annotate it"
      (selector_text ~here_text:"the" selector)
      (Span.describe selection_span)

(* An overload, the operand type of [=] and the record type of a
   selection are each one type in their top-level declaration; the
   operator or selection that fixed the clashing type is named, unless it
   stands right where the diagnostic does, whose own operands disagree. *)
let fixed_note ~here = function
  | None -> ""
  | Some (Types.Use use) -> (
      match use.site with
      | Overloaded overload ->
          if Span.equal use.span here then ""
          else overload_note ~here use overload
      | Integer_literal | Word_literal | Float_literal | Region_limit
      | Bit_subject ->
          "")
  | Some (Selection selection) -> selection_note ~here selection

let number_of ty =
  match Types.view ty with
  | Constructed { tycon; _ } -> Clash.number tycon
  | Variable _ | Function _ | Tuple _ | Record _ -> Clash.Not_a_number

let is_builtin builtin ty =
  Option.fold ~none:false ~some:(Types.same_tycon (Builtin builtin)) (Types.constant ty)

(* Where the other division would apply, how strings are joined, or what replaces [abs] on an
   unsigned type. *)
let overload_hint (overload : Overload.t) ty =
  match (overload, number_of ty) with
  | Operator (Arithmetic Float_divide), Integer_number ->
      "; `div` divides integers"
  | Operator (Arithmetic (Floor_divide | Floor_modulo)), Float_number ->
      "; `/` divides floats"
  | Operator (Arithmetic Add), Not_a_number when is_builtin String ty -> "; " ^ Other_language.text Joined_strings
  | Absolute, Integer_number ->
      "; an unsigned value is its own absolute value: use the value itself"
  | ( ( Operator
          ( Arithmetic
              ( Add | Subtract | Multiply | Float_divide | Floor_divide
              | Floor_modulo )
          | Equality (Equal_to | Not_equal_to)
          | Ordering
              ( Less_than | Greater_than | Less_or_equal
              | Greater_or_equal ) )
      | Negate | Absolute ),
      (Integer_number | Float_number | Not_a_number) ) ->
      ""

let overload_refused ~here (use : Types.use) (overload : Overload.t) ty =
  match overload with
  | Operator (Equality _) ->
      Printf.sprintf
        "%s does not apply to %s"
        (use_text ~here use)
        (refused_text (Equality.refusal ty))
  | Operator (Arithmetic _ | Ordering _) | Negate | Absolute ->
      Printf.sprintf
        "%s does not apply to %s%s"
        (use_text ~here use)
        (Types.describe_one ty)
        (overload_hint overload ty)

let not_admitted_text ~here (use : Types.use) ty =
  match use.site with
  | Overloaded overload -> overload_refused ~here use overload ty
  | Integer_literal | Word_literal | Float_literal | Region_limit
  | Bit_subject ->
      Printf.sprintf
        "%s cannot be of type %s"
        (use_text ~here use)
        (Types.describe_one ty)

let range_text integer =
  let { Types.negative_limit; positive_limit } = Types.integer_range integer in
  let low =
    if Int64.equal negative_limit 0L then "0"
    else Printf.sprintf "-%Lu" negative_limit
  in
  Printf.sprintf "%s to %Lu" low positive_limit

(* The Basis structure of a float format. *)
let float_structure : Types.float_format -> string = function
  | F64 -> "Real"
  | F32 -> "F32"

(* The overload of [first] when [second] is a float literal (Types puts a
   literal second).  A float literal admits the floats alone, so the
   overload is refused as on [real], the literal's default, with that
   refusal's hint: [=] names [Real.==], [div] names [/]. *)
let refused_by_float_literal (first : Types.use) (second : Types.use) =
  match (first.site, second.site) with
  | Overloaded overload, Float_literal -> Some overload
  | ( Overloaded _,
      (Overloaded _ | Integer_literal | Word_literal | Region_limit | Bit_subject)
    )
  | ( (Integer_literal | Word_literal | Float_literal | Region_limit | Bit_subject),
      ( Overloaded _ | Integer_literal | Word_literal | Float_literal
      | Region_limit | Bit_subject ) ) ->
      None

(* How numbers with a point and without one come together. *)
let mixed_numbers_note (first : Types.use) (second : Types.use) =
  let with_a_point = "a whole number is written with a point there, as 3.0 for 3" in
  match (first.site, second.site) with
  | Integer_literal, Float_literal | Float_literal, Integer_literal -> "; " ^ with_a_point
  | Overloaded overload, Integer_literal -> (
      match overload_hint overload (Types.constructed (Builtin (Integer I32)) []) with
      | "" -> ""
      | hint -> "; " ^ with_a_point ^ hint)
  | ( ( Overloaded _ | Integer_literal | Word_literal | Float_literal | Region_limit
      | Bit_subject ),
      _ ) ->
      ""

(* The definition of a `val*` is a `result`.  An `option` is brought into
   the chain by naming the error its absence means, and any other value is
   matched by hand. *)
let val_star_not_result_text found =
  let replacement =
    match Types.view found with
    | Constructed { tycon; args = _ }
      when Types.same_tycon tycon (Builtin Option) ->
        "write `Result.fromOption err e`, which turns `NONE` into `Err err`"
    | Constructed _ | Variable _ | Function _ | Tuple _ | Record _ ->
        "match it with `case`"
  in
  Printf.sprintf
    "`val*` takes a `result`, and this is %s: %s"
    (Types.describe_one found)
    replacement

(* An argument stands after what is no function.  Where it begins on a line of its
   own, two expressions most likely stand there and nothing between them; on one line
   the values may as well be the arguments of the function before them. *)
let not_a_function_text ~here found (argument : Span.t) =
  let separator =
    match Types.view found with
    | Tuple [] -> "a `;`"
    | Tuple _ | Constructed _ | Variable _ | Function _ | Record _ -> "a `;` or an operator"
  in
  let advice =
    if argument.start.line > here.Span.stop.line then
      Printf.sprintf
        "%s is probably missing after it, or, between `let` and `in`, `val _ =` before what follows"
        separator
    else
      Printf.sprintf
        "%s is missing between the two, or the function takes its values together, as `f (a, b)`"
        separator
  in
  Printf.sprintf
    "what stands here is no function but a value of type %s, and what follows it at %s is read as \
     its argument: %s"
    (Types.describe_one found)
    (Span.describe_from ~here argument)
    advice

let arguments count =
  Printf.sprintf "%d argument%s" count (if count = 1 then "" else "s")

let problem_text ~line_to_add ~here = function
  | Mismatch { role; expected; found; fixed_by; conversions } ->
      let advice =
        match fixed_note ~here fixed_by with
        | "" ->
            if role = Read_ref && is_builtin Bool found then
              "; " ^ Other_language.text Negation
            else
              Clash.advice ~applied:(applied_of role) ~expected ~found ~conversions
        | note -> note
      in
      let expected, found = two_types expected found in
      Printf.sprintf
        "type mismatch in %s: expected %s, found %s%s"
        (role_text role)
        expected
        found
        advice
  | Not_a_function { found; argument } -> not_a_function_text ~here found argument
  | Not_admitted { use; ty; equality } ->
      not_admitted_text ~here use ty
      ^ fixed_note ~here (Option.map (fun use -> Types.Use use) equality)
  | No_common_type { first; second } -> (
      match refused_by_float_literal first second with
      | Some overload ->
          overload_refused
            ~here
            first
            overload
            (Types.constructed (Builtin (Float F64)) [])
      | None ->
          Printf.sprintf
            "no type admits both %s and %s%s"
            (use_text ~here first)
            (use_text ~here second)
            (mixed_numbers_note first second))
  | Cyclic { role; expected; found } ->
      let expected, found = two_types expected found in
      Printf.sprintf
        "cyclic type in %s: %s would have to equal %s, which contains it"
        (role_text role)
        expected
        found
  | Beyond_bound bound -> bound_text bound
  | Unbound unbound -> Unbound.text ~here ~line_to_add unbound
  | Unbound_print ->
      "`print` is not offered, since a program on a board has no terminal: `Log.line` says one \
       line of text, which needs no newline"
  | Unbound_from_large ->
      "an unsigned structure has no `fromLarge`, \
       because SML's keeps the low bits: `truncate` does that"
  | Unbound_vector_max_len ->
      Printf.sprintf
        "`Vector.maxLen` is not offered, since the \
         longest vector depends on its element: the elements of a vector \
         or array fill at most %d words, and a longer one faults with \
         `ObjectTooLarge` when it is built"
        Image.element_payload_words
  | Unbound_time_now ->
      "`Time.now` is not offered, since SML's reads the \
       calendar and `Time` counts on the engine's clock: write `Time.deadline \
       (Time.fromSeconds 5)` for the instant five seconds from now, and \
       `Time.reached` to ask whether an instant has come; calendar time comes \
       only from an import of the app"
  | Unbound_float_name { structure; name = Float_sign } ->
      Printf.sprintf
        "`%s.sign` is not offered, since it fails \
         on a NaN: `%s.compareReal (x, 0.0)` cannot, and gives `EQUAL` for \
         either zero and `UNORDERED` for a NaN; `%s.signBit` reads the sign \
         of the representation, which a zero has too"
        structure
        structure
        structure
  | Unbound_float_name { structure; name = Float_compare } ->
      Printf.sprintf
        "`%s.compare` is not offered, since it fails \
         on a NaN: `%s.compareReal` cannot, and its result includes \
         `IEEEReal.UNORDERED`"
        structure
        structure
  | Unbound_float_name { structure; name = Float_from_large } ->
      Printf.sprintf
        "`%s.fromLarge` is not offered, since SML's \
         takes a rounding mode and only rounding to nearest exists: \
         `F32.fromReal` rounds a `real` into `f32`"
        structure
  | Not_a_constructor -> "this pattern applies a name that is not a constructor"
  | Constructor_needs_argument -> "this constructor needs an argument"
  | Constructor_takes_no_argument -> "this constructor takes no argument"
  | Operator_not_constructor operator ->
      Printf.sprintf
        "`op %s` is not a constructor: only `::` is one"
        (Infix.spelling operator)
  | Constructor_rebound ->
      "this name is a constructor, which a binding cannot rebind"
  | Capital_binder name ->
      Printf.sprintf
        "`%s` begins with a capital, which is for constructors, and none can stand here: a \
         name for a value begins with a small letter"
        (Types.printed_name name)
  | Duplicate_binder -> "this name is bound twice in one binding"
  | Clause_name_differs ->
      "this clause names another function than the first clause of its \
       function"
  | Clause_arity_differs ->
      "this clause takes another number of parameters than the first clause \
       of its function"
  | Val_rec_not_variable -> "`val rec` binds a name, not a pattern"
  | Val_rec_not_fn -> "`val rec` binds a `fn` expression"
  | Stray_builder ->
      "a builder stands only as the argument of a build function: \
       `Bytes.buildIn (r, <<...>>)`, `Bits.buildIn (r, <<...>>)`, \
       `Bytes.buildHeap <<...>>` or `Buffer.buildInto (w, <<...>>)`"
  | Build_function_misused { name; destination } ->
      Printf.sprintf
        "`%s` is a build function, not a value: it stands only applied to \
         its builder, as in `%s`; for a function, write a `fn` around one \
         build, as `fn x => %s`"
        name
        (Build_form.call name destination ~builder:"<<...>>")
        (Build_form.call name destination ~builder:"<<x:u8>>")
  | Spawn_misused { name } ->
      Printf.sprintf
        "`%s` is not a value: it stands only applied to a pair, whose first part is the \
         plain name of the function that the new process starts at, as in `%s (drop, x)`"
        name name
  | Bit_layout [] -> Internal_error.unlocated "a bit layout with no finding"
  | Bit_layout (first :: _) -> Bit_layout_check.text first
  | Bit_subject_open ->
      "nothing fixes whether the subject of this bit pattern is `bytes` or \
       `bits`; an annotation is needed"
  | Literal_out_of_range integer ->
      Printf.sprintf
        "this literal is outside the range of %s, %s"
        (Types.describe_one (Types.constructed (Builtin (Integer integer)) []))
        (range_text integer)
  | Float_literal_infinite format ->
      let structure = float_structure format in
      Printf.sprintf
        "this literal rounds to an infinity in %s, which no literal \
         denotes; `%s.posInf` and `%s.negInf` name the infinities"
        (Types.describe_one (Types.constructed (Builtin (Float format)) []))
        structure
        structure
  | Float_literal_pattern ->
      "a float literal cannot be a pattern; compare with `Real.==` in the \
       clause body"
  | Equality_open ->
      "the operand type of this `=` or `<>` is not fixed by its declaration; \
       an annotation is needed"
  | Undetermined_binding { ty; kept_application } ->
      Printf.sprintf
        "the type %s of this top-level binding is not fixed by its \
         declaration; an annotation is needed%s"
        (Types.describe_one ty)
        (if kept_application then
           ", or a function written `fun f x = ...`, which generalizes"
         else "")
  | Service_type_open { class_name; entry } ->
      Printf.sprintf
        "the type of the messages of `Services.%s` is not fixed by this \
         declaration, nor by the class's entry %s before it; an annotation is needed, as in `(Services.%s : t \
         Service.service)`"
        class_name (Process_entry.spelled entry) class_name
  | Entry_messages { class_name; entry; argument; found; expected; fixed_at } ->
      let found, expected =
        two_types found (Process_entry.process_type ~argument ~message:expected)
      in
      Printf.sprintf
        "process class %s: its entry %s has type %s; expected %s, since \
         `Services.%s` has the messages of this type at %s"
        class_name (Process_entry.spelled entry) found expected class_name (Span.describe fixed_at)
  | Entry_without_mailbox { class_name; entry; devices; expected; fixed_at } ->
      Printf.sprintf
        "process class %s: its entry %s takes no mailbox, and `Services.%s` at %s is for \
         sending it messages; write `fun %s (%s, inbox) = ...`, and receive messages of type %s \
         from inbox"
        class_name (Process_entry.spelled entry) class_name (Span.describe fixed_at) entry.name
        (devices_text devices) (Types.describe_one expected)
  | Services_declared ->
      "the name Services is taken: it is kept for the structure that holds the \
       service of each process class of the app; give this structure another name"
  | Sounds_declared ->
      "the name Sounds is taken: [sounds] of the project file makes the structure that holds each \
       of its files; give this structure another name"
  | Sounds_of_a_library { library } ->
      Printf.sprintf
        "the library %s gives the structure `Sounds`, and [sounds] of the project file makes one of \
         that name: take the library out of the list, or give it another name"
        library
  | Sounds_of_a_kind ->
      "[sounds] of the project file makes a structure `Sounds`, and a kind of device that this \
       build was given has one of that name: give the kind's another name"
  | Type_arity { takes; given } ->
      Printf.sprintf
        "this type takes %s, not %d"
        (arguments takes)
        given
  | Unbound_type_variable name ->
      Printf.sprintf "the type variable '%s is not a parameter of its declaration"
        (Types.printed_name name)
  | Type_variable_not_generalized name ->
      Printf.sprintf
        "the type variable '%s cannot be generalized at the declaration \
         that binds it: the value restriction keeps the binding's type \
         fixed, or the type is also one of the scope around it; annotate \
         with the type itself, or write a function as `fun f x = ...`"
        (Types.printed_name name)
  | Duplicate_type_variable ->
      "this declaration lists a type variable twice"
  | Duplicate_type_name -> "this type name is bound twice in one declaration"
  | Qualified_variable ->
      "a qualified name in a pattern must name a constructor: a pattern \
       binds a variable only by a name without a structure"
  | Duplicate_structure_name ->
      "this structure name is bound twice in one declaration"
  | Nested_structure ->
      "a structure is declared only among the declarations of a program or \
       of a structure, or in a `local` among them, not inside `let`"
  | Library_without_structure { library; structure; has_main } ->
      Printf.sprintf
        "the library %s declares no structure `%s`, which is all that a program sees of it: \
         write what it gives as `structure %s = struct ... end`%s"
        library structure structure
        (if has_main then
           Printf.sprintf
             "; it declares `main`, as a program does, and if %s is a program of its own, it is \
              no library to name"
             library
         else "")
  | Library_structure_taken { library; structure } ->
      Printf.sprintf
        "the library %s gives the structure `%s`, and the programs of this build have a structure of \
         that name without it: take the library out of the list, or give it another name"
        library structure
  | Library_without_recordings { is_shipped = true } ->
      "[sounds] of the project file is for recorded sound, and this library plays effects alone: take \
       [sounds] and its lines out, and make sounds with Sound.tone, Sound.sweep and Sound.row"
  | Library_without_recordings { is_shipped = false } ->
      "[sounds] of the project file makes a value of the type `Sound.sound` of each file, and this \
       library has no type for it: write `type sound` in its signature and `datatype sound = \
       Recording of bytes` in its structure, with more cases if you like"
  | Duplicate_signature_name ->
      "this signature name is bound twice in one declaration"
  | Duplicate_specification ->
      "this name is specified twice in one signature"
  | Equality_type_not_admitted { name; declared } ->
      Printf.sprintf
        "the structure declares the type `%s` as %s, which `=` does not \
         admit, and its signature specifies `eqtype %s`: specify `type %s` \
         and a comparison function in the signature"
        name (Types.describe_one declared) name name
  | Missing_value name ->
      Printf.sprintf
        "the structure declares no value `%s`, which its signature \
         specifies"
        name
  | Missing_type name ->
      Printf.sprintf
        "the structure declares no type `%s`, which its signature \
         specifies"
        name
  | Missing_structure name ->
      Printf.sprintf
        "the structure declares no structure `%s`, which its signature \
         specifies"
        name
  | Not_replicable { name; means; reason } -> (
      match reason with
      | Hidden_constructors ->
          Printf.sprintf
            "`%s` is an abstract type, whose signature exports no constructor: \
             a datatype replication needs a type specified with `datatype`; \
             write `type` to give this one another name"
            name
      | Abbreviation ->
          Printf.sprintf
            "`%s` is a `type` name for %s, and brings none of its \
             constructors: name the datatype itself in the replication, \
             specify `%s` with `datatype` if a signature gives it, or write \
             `type`"
            name (Types.describe_one means) name
      | No_datatype ->
          Printf.sprintf
            "`%s` is not a datatype, and a datatype replication gives a \
             datatype another name: write `type` to give this type one"
            name)
  | Not_the_datatype { name; own_name; declared; original; namesake = true } ->
      Printf.sprintf
        "the structure declares the type `%s` as %s, another type of that name \
         than the datatype `%s` its signature names: where a later declaration \
         hides that datatype from the structure, rename one of the two, and \
         write `datatype %s = datatype ...`, naming that datatype"
        name (Types.describe_one declared) original own_name
  | Not_the_datatype { name; own_name; declared; original; namesake = false }
    ->
      Printf.sprintf
        "the structure declares the type `%s` as %s, which is not the \
         datatype `%s` its signature names, and a datatype declared again \
         with equal constructors is another type: write `datatype %s = \
         datatype ...` in the structure, naming that datatype"
        name (Types.describe_one declared) original own_name
  | Not_a_datatype { name; declared } ->
      Printf.sprintf
        "the structure declares the type `%s` as %s, and its signature \
         specifies a datatype: declare `%s` with `datatype` in the \
         structure, or specify it with `type`"
        name (Types.describe_one declared) name
  | Built_in_datatype { name; own_name; built_in; hidden = true } ->
      Printf.sprintf
        "the structure's type `%s` is the built-in datatype `%s`, whose \
         constructors a signature does not list, and another declaration of \
         `%s` hides it from the signature: rename that type, and specify `%s` \
         with `datatype %s = datatype %s`"
        name built_in built_in own_name own_name built_in
  | Built_in_datatype { name; own_name; built_in; hidden = false } ->
      Printf.sprintf
        "the structure's type `%s` is the built-in datatype `%s`, whose \
         constructors a signature does not list: specify it with \
         `datatype %s = datatype %s`"
        name built_in own_name built_in
  | Missing_constructor { datatype; constructor } ->
      Printf.sprintf
        "the structure declares no constructor `%s` of its datatype `%s`, \
         which its signature specifies"
        constructor datatype
  | Hidden_constructor { datatype; constructor } ->
      Printf.sprintf
        "a later declaration of `%s` in the structure hides the constructor \
         `%s` of its datatype `%s`, which its signature specifies: rename one \
         of the two"
        constructor constructor datatype
  | Other_constructor { datatype; constructor } ->
      Printf.sprintf
        "`%s` in the structure is not the constructor `%s` of its datatype \
         `%s`, which its signature specifies: another declaration has that \
         name"
        constructor constructor datatype
  | Unspecified_constructor { datatype; constructor } ->
      Printf.sprintf
        "the structure's datatype `%s` has the constructor `%s`, which its \
         signature does not list: a `datatype` specification lists every \
         constructor"
        datatype constructor
  | Constructor_not_matching { name; specified; declared } ->
      let specified, declared = two_types specified declared in
      Printf.sprintf
        "the structure declares the constructor `%s` with type %s, and its \
         signature specifies %s"
        name declared specified
  | Constructor_value_pattern name ->
      Printf.sprintf
        "`%s` is a constructor its signature exports as a value, which \
         builds as the constructor does but is no pattern: specify its \
         datatype with a `datatype` specification for clients to match \
         on, or export a function that tells its values apart"
        name
  | Value_not_matching { name; specified; declared } ->
      let specified, declared = two_types specified declared in
      Printf.sprintf
        "the structure declares `%s` with type %s, and its signature \
         specifies %s, which is not an instance of it"
        name declared specified
  | Type_not_matching { name; specified; declared } ->
      let specified, declared = two_types specified declared in
      Printf.sprintf
        "the structure declares the type `%s` as %s, and its signature \
         specifies %s"
        name declared specified
  | Type_arity_not_matching { name; specified; declared } ->
      Printf.sprintf
        "the structure declares the type `%s` with %d type %s, and its \
         signature specifies %d"
        name declared
        (if declared = 1 then "parameter" else "parameters")
        specified
  | Value_not_generalized { name; specified; declared } ->
      let specified, declared = two_types specified declared in
      Printf.sprintf
        "the structure declares `%s` with type %s, which the value \
         restriction keeps at one type, and its signature specifies %s, \
         which is polymorphic: specify the one type the program uses \
         `%s` at"
        name declared specified name
  | Duplicate_constructor ->
      "this constructor name is bound twice in one declaration"
  | Initial_constructor_rebound ->
      "a datatype cannot declare a constructor of `bool` or `list` \
       again"
  | Not_regular { parameters; use; parameter } ->
      let named = List.map (fun (name, t) -> ("'" ^ name, t)) parameters in
      let use, parameter =
        match Types.describe_named named [ use; parameter ] with
        | [ use; parameter ] -> (use, parameter)
        | _ -> Internal_error.unlocated "describe answered the wrong count"
      in
      Printf.sprintf
        "this datatype is not regular: %s passes the parameter %s on inside \
         a larger type, and the uses of the declaration's datatypes pass it \
         back to %s, so each instance makes a larger one and they never \
         close; use the declaration's datatypes with their parameters \
         unchanged, and hold a larger element in a regular datatype, such \
         as a list of pairs"
        use parameter parameter
  | Duplicate_label -> "this label appears twice in one record"
  | Record_unknown selector ->
      Printf.sprintf
        "the record type of %s is not fixed by its declaration; an \
         annotation is needed"
        (selector_text ~here_text:"this" selector)
  | Val_star_not_result found -> val_star_not_result_text found
  | Val_star_error_types { passed; found } ->
      let passed, found = two_types passed found in
      Printf.sprintf
        "the `val*` before this passes on errors of type %s, and this \
         result's errors are of type %s: the error type is one through a \
         `let`, so convert the error where it arises with `Result.mapErr`"
        passed
        found
  | Val_star_rest_not_result found ->
      Printf.sprintf
        "the declarations and body after a `val*` give its `let`'s value, \
         which is a `result`, and this is %s: wrap the value in `Ok`"
        (Types.describe_one found)
  | Region problem -> region_text problem
  | Local_not_at_position ->
      "`local` stands only on a function type's parameter or result, or on a \
       tuple or record component of one: for a type argument or a \
       constructor field, mark the function's parameter instead, as in \
       `local (string list)`; for an abbreviation, write `type t = string` \
       and mark the function type, `local t`; for a value annotation, drop \
       the mark, since a value's origin is inferred"
  | Marks_differ { position; expected_mark; found_mark; variable_typed } ->
      Printf.sprintf
        "two function types differ in a `local` mark: one has %s where the \
         other has %s, and %s"
        (Types.describe_marked expected_mark position)
        (Types.describe_marked found_mark position)
        (if variable_typed then
           "a parameter or result whose type is a type variable has one \
            mark at every use, so write a tuple pattern or tuple type on \
            the parameter to give each component its own mark, write `fn x \
            => g x` at the use, or write `local (string * string)` when \
            every component may be promised"
         else
           "marks must be equal wherever a type can hold a reference: write \
            the same marks on both")
  | Val_marks_not_matching { name; position; specified_mark; binding_mark } ->
      Printf.sprintf
        "the signature specifies `%s` with %s where its `val` binding has \
         %s, and a `val` meets its specification only with equal marks: \
         write the specification's marks in the binding's type, write no \
         type and the specification gives the marks, or declare `%s` with \
         `fun`"
        name
        (Types.describe_marked specified_mark position)
        (Types.describe_marked binding_mark position)
        name
  | Val_marks_fixed_before
      { name; position; specified_mark; binding_mark; fixed_at } ->
      let fixed, there =
        match fixed_at with
        | Some span ->
            (Printf.sprintf "fixed at %s" (Span.describe span), "there")
        | None ->
            ( "fixed when an earlier declaration it names closed",
              "in that declaration" )
      in
      Printf.sprintf
        "the signature specifies `%s` with %s where its `val` binding has \
         %s, %s, and a `val` meets its specification only with equal \
         marks: write the specification's marks %s, or declare `%s` with \
         `fun`"
        name
        (Types.describe_marked specified_mark position)
        (Types.describe_marked binding_mark position)
        fixed there name

let describe_with ~line_to_add { span; problem } =
  Printf.sprintf
    "%s: %s"
    (Span.describe span)
    (problem_text ~line_to_add ~here:span problem)

let describe = describe_with ~line_to_add:(Fun.const None)
