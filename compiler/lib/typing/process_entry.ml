type device = { field : string; kind : string }

type form =
  | Process of { argument : Types.t; devices : device list; message : Types.t option }
  | Spawned_process of { argument : Types.t; message : Types.t }
  | Unit_function
  | Curried
  | Other_type
type t = { var : Value_var.t; ty : Types.t; form : form }

type declaration = { free_messages : bool }

type refusal =
  | Unbound
  | Not_function
  | Polymorphic of { var : Value_var.t; ty : Types.t }

let unit = Types.tuple []
let mailbox_of message = Types.constructed (Builtin Mailbox) [ message ]

let spelled (name : Ast.long_name) = String.concat "." (name.qualifiers @ [ name.name ])

let is_plain_unit ty =
  match Types.view ty with
  | Tuple [] -> true
  | Tuple (_ :: _) | Variable _ | Record _ | Function _ | Constructed _ -> false

let is_unit ty =
  match Types.revealed_view ty with
  | Tuple [] -> true
  | Tuple (_ :: _) | Variable _ | Record _ | Function _ | Constructed _ -> false

(* The type of the messages of the mailbox [ty] is, its seals kept. *)
let messages_of ty =
  match Types.view ty with
  | Constructed { tycon; args = [ message ] }
    when Types.same_tycon tycon (Builtin Mailbox) ->
      Some message
  | Constructed _ | Variable _ | Tuple _ | Record _ | Function _ -> None

let kind_of ty =
  match Types.view ty with
  | Constructed { tycon; args = [ kind ] } when Types.same_tycon tycon (Builtin Device) -> (
      match Types.view kind with
      | Constructed { tycon; args = _ } -> Types.kind_name tycon
      | Variable _ | Tuple _ | Record _ | Function _ -> None)
  | Constructed _ | Variable _ | Tuple _ | Record _ | Function _ -> None

let device_of ({ label; field_ty } : Types.field) =
  Option.map (fun kind -> { field = label; kind }) (kind_of field_ty)

(* The devices of a record of nothing else, or of a unit, which has none. *)
let devices_of ty =
  match Types.revealed_view ty with
  | Tuple [] -> Some []
  | Record fields ->
      let devices = List.filter_map device_of fields in
      if List.compare_lengths devices fields = 0 then Some devices else None
  | Tuple (_ :: _) | Variable _ | Function _ | Constructed _ -> None

let form ty =
  match Types.view ty with
  | Function { domain; range } -> (
      match devices_of domain with
      | Some devices when is_unit range ->
          Process { argument = domain; devices; message = None }
      | Some [] -> Unit_function
      | Some (_ :: _) -> Other_type
      | None -> (
          match Types.view domain with
          | Tuple [ argument; mailbox ] when is_unit range -> (
              match (devices_of argument, messages_of mailbox) with
              | Some devices, (Some _ as message) -> Process { argument; devices; message }
              | None, Some message -> Spawned_process { argument; message }
              | _, None -> Other_type)
          | Tuple _ | Variable _ | Record _ | Function _ | Constructed _ -> Other_type))
  | Variable _ | Tuple _ | Record _ | Constructed _ -> Other_type

let bound environment (name : Ast.long_name) =
  Option.bind (Env.find_structure environment name.qualifiers) (fun structure ->
      Env.find structure name.name)

let is_free quantified ty =
  match Types.view ty with
  | Variable variable -> List.exists (Types.same_variable variable) quantified
  | Constructed _ | Tuple _ | Record _ | Function _ -> false

let same_variable a b =
  match (Types.view a, Types.view b) with
  | Variable a, Variable b -> Types.same_variable a b
  | (Variable _ | Constructed _ | Tuple _ | Record _ | Function _), _ -> false

(* Whether [holds] is true of [ty] or of a type that it is made of. *)
let rec has_part holds ty =
  holds ty
  ||
  match Types.view ty with
  | Variable _ -> false
  | Constructed { args = parts; _ } | Tuple parts -> List.exists (has_part holds) parts
  | Record fields ->
      List.exists (fun ({ field_ty; _ } : Types.field) -> has_part holds field_ty) fields
  | Function { domain; range } -> has_part holds domain || has_part holds range

let mentions quantified ty = has_part (is_free quantified) ty

(* The type of an entry's mailbox: of units, where [ty] leaves its messages, or
   all of it, free. *)
let settled_mailbox quantified ty =
  if is_free quantified ty then mailbox_of unit
  else
    match messages_of ty with
    | Some message when is_free quantified message -> mailbox_of unit
    | Some _ | None -> ty

(* The type at which an entry of the type [body] starts, [quantified] being
   free in it: with unit for its messages and for its result where they are
   free, or none where a free type is left.  A type that is both the mailbox's
   and the result's cannot be unit, and is left. *)
let settled_type ~quantified body =
  let result range = if is_free quantified range then unit else range in
  let ty =
    match (Types.view body, Types.function_marks body) with
    | Function { domain; range }, Some (domain_marks, range_marks) ->
        let domain, range =
          match Types.view domain with
          | Tuple [ argument; mailbox ] ->
              ( Types.tuple [ argument; settled_mailbox quantified mailbox ],
                if same_variable mailbox range then range else result range )
          | Tuple _ | Variable _ | Record _ | Function _ | Constructed _ ->
              (domain, result range)
        in
        Types.marked_arrow ~domain:(domain, domain_marks) ~range:(range, range_marks)
    | (Function _ | Variable _ | Tuple _ | Record _ | Constructed _), _ -> body
  in
  if mentions quantified ty then None else Some ty

(* Whether a function of the type [ty], [quantified] being free in it, leaves the
   type of the messages of its mailbox free. *)
let leaves_messages_free quantified ty =
  match Types.view ty with
  | Function { domain; range = _ } -> (
      match Types.view domain with
      | Tuple [ _; mailbox ] ->
          is_free quantified mailbox
          || Option.fold ~none:false ~some:(is_free quantified) (messages_of mailbox)
      | Tuple _ | Variable _ | Record _ | Function _ | Constructed _ -> false)
  | Tuple _ | Variable _ | Record _ | Constructed _ -> false

let settled ({ quantified; body } : Types.scheme) = settled_type ~quantified body

let binder environment name =
  match bound environment name with
  | Some (Value { var; scheme = _ }) -> Some var
  | Some (Constructor _ | Constructor_value _ | Primitive _ | Build _ | Spawn) | None -> None

let declared environment name =
  match bound environment name with
  | Some (Value { var; scheme }) ->
      Option.map (fun ty -> { var; ty; form = form ty }) (settled scheme)
  | Some (Constructor _ | Constructor_value _ | Primitive _ | Build _ | Spawn) | None -> None

(* The function [var] of a top-level [fun] group: a structure's declarations
   stand among the program's. *)
let rec top_level_function var (dec : Typed_tree.dec) =
  match dec.desc with
  | Fun { functions; generalized } ->
      List.find_opt
        (fun (binding : Typed_tree.function_binding) -> Value_var.equal binding.var var)
        functions
      |> Option.map (fun binding -> (binding, generalized))
  | Local { hidden; visible } -> List.find_map (top_level_function var) (hidden @ visible)
  | Val _ | Datatype _ -> None

(* A curried function starts no process at its first argument. *)
let has_one_parameter (binding : Typed_tree.function_binding) =
  match binding.clauses with
  | clause :: _ -> List.compare_length_with clause.desc.params 1 = 0
  | [] -> false

let declaration program var =
  List.find_map (top_level_function var) program
  |> Option.map (fun ((binding : Typed_tree.function_binding), quantified) ->
         let ty = binding.function_ty in
         match settled_type ~quantified ty with
         | Some _ -> Ok { free_messages = leaves_messages_free quantified ty }
         | None -> Error ty)

let path environment var =
  let rec search seen = function
    | [] -> None
    | (_, structure) :: rest when List.memq structure seen -> search seen rest
    | (qualifiers, structure) :: rest -> (
        let bindings = Env.bindings structure in
        let named : Env.binding -> Ast.long_name option = function
          | Value_name { name; entry = _ }
            when Option.fold ~none:false ~some:(Value_var.equal var)
                   (binder structure { qualifiers = []; name }) ->
              Some { qualifiers; name }
          | Value_name _ | Type_name _ | Structure_name _ | Signature_name _ | Opened _ -> None
        in
        let inner : Env.binding -> _ = function
          | Structure_name { name; structure } -> Some (qualifiers @ [ name ], structure)
          | Opened structure -> Some (qualifiers, structure)
          | Value_name _ | Type_name _ | Signature_name _ -> None
        in
        match List.find_map named bindings with
        | Some _ as found -> found
        | None -> search (structure :: seen) (rest @ List.filter_map inner bindings))
  in
  search [] [ ([], environment) ]

let find environment program name =
  match bound environment name with
  | None -> Error Unbound
  | Some (Constructor _ | Constructor_value _ | Primitive _ | Build _ | Spawn) -> Error Not_function
  | Some (Value { var; scheme }) -> (
      match (List.find_map (top_level_function var) program, settled scheme) with
      | None, _ -> Error Not_function
      | Some (binding, _), _ when not (has_one_parameter binding) ->
          Ok { var; ty = scheme.body; form = Curried }
      | Some _, None -> Error (Polymorphic { var; ty = scheme.body })
      | Some _, Some ty -> Ok { var; ty; form = form ty })

let messages ty =
  match form ty with
  | Process { message; argument = _; devices = _ } -> message
  | Spawned_process { message; argument = _ } -> Some message
  | Unit_function | Curried | Other_type -> None

let argument { form; var = _; ty = _ } =
  match form with
  | Process { argument; devices = _; message = _ }
  | Spawned_process { argument; message = _ } ->
      argument
  | Unit_function -> unit
  | Curried | Other_type -> invalid_arg "Process_entry.argument: no process starts at the entry"

let process_type ~argument ~message =
  Types.arrow ~domain:(Types.tuple [ argument; mailbox_of message ]) ~range:unit

let is_variable ty =
  match Types.view ty with
  | Variable _ -> true
  | Constructed _ | Tuple _ | Record _ | Function _ -> false

let is_open = has_part is_variable

(* The argument and the mailbox of a function of [domain], one that takes no
   mailbox having its whole [domain] for an argument. *)
let parts_of domain =
  match Types.view domain with
  | Tuple [ argument; mailbox ] when is_variable mailbox || Option.is_some (messages_of mailbox) ->
      (argument, Some mailbox)
  | Tuple _ | Variable _ | Record _ | Function _ | Constructed _ -> (domain, None)

let fields ty =
  match Types.view ty with
  | Function { domain; range = _ } -> (
      match Types.revealed_view (fst (parts_of domain)) with
      | Record fields -> List.map (fun ({ label; _ } : Types.field) -> label) fields
      | Tuple _ | Variable _ | Function _ | Constructed _ -> [])
  | Variable _ | Tuple _ | Record _ | Constructed _ -> []

let asks_for_devices ty =
  let is_device ty =
    match Types.view ty with
    | Constructed { tycon; args = _ } -> Types.same_tycon tycon (Builtin Device)
    | Variable _ | Tuple _ | Record _ | Function _ -> false
  in
  match Types.view ty with
  | Function { domain; range = _ } -> fields ty <> [] || has_part is_device domain
  | Variable _ | Tuple _ | Record _ | Constructed _ -> false

type fault =
  | Other_argument
  | Open_argument
  | Open_field of string
  | No_device of { field : string; field_ty : Types.t }
  | Returns of Types.t
  | Ends_in_function of Types.t
  | Open_messages

(* What is wrong with an [argument] that a process is handed as it starts, if
   anything is. *)
let started_argument_fault argument =
  if Option.is_some (devices_of argument) then None
  else
    match Types.revealed_view argument with
    | Record fields ->
        List.find_opt (fun field -> Option.is_none (device_of field)) fields
        |> Option.map (fun ({ label; field_ty } : Types.field) ->
               if is_open field_ty then Open_field label
               else No_device { field = label; field_ty })
    | Tuple _ | Variable _ | Function _ | Constructed _ -> Some Other_argument

let fault ~spawned ~curried ty =
  match Types.view ty with
  | Variable _ | Tuple _ | Record _ | Constructed _ -> Other_argument
  | Function { domain; range } -> (
      let argument, mailbox = parts_of domain in
      let argument_fault =
        if not spawned then started_argument_fault argument
        else if Option.is_none mailbox then Some Other_argument
        else if is_open argument then Some Open_argument
        else None
      in
      let is_own_result = Option.fold ~none:false ~some:(same_variable range) mailbox in
      match (argument_fault, Types.view range) with
      | Some fault, _ -> fault
      | None, Function _ -> if curried then Other_argument else Ends_in_function range
      | None, Variable _ when not is_own_result -> Open_messages
      | None, (Variable _ | Tuple _ | Record _ | Constructed _) ->
          if is_unit range then Open_messages else Returns range)
