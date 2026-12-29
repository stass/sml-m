(* Entry_refusal: see entry_refusal.mli. *)

type handed = By_a_spawn | Devices | Nothing

(* What an entry takes first, as a program writes it. *)
let argument = function
  | By_a_spawn -> "argument"
  | Devices -> "{led : Pin.output}"
  | Nothing -> "()"

let forms handed name =
  let pair other = Printf.sprintf "`fun %s (%s, %s) = ...`" name (argument handed) other in
  match handed with
  | By_a_spawn ->
      Printf.sprintf
        "write %s, where Process.spawn gives the argument, or %s for a process that receives \
         no messages"
        (pair "inbox") (pair "_")
  | Devices | Nothing ->
      Printf.sprintf "write `fun %s %s = ...`, or %s for a process that receives messages%s" name
        (argument handed) (pair "inbox")
        (match handed with
        | Devices -> "; name each device as the project file does under [devices], and give its type"
        | By_a_spawn | Nothing -> "")

let text ~handed ~curried ~name ty =
  let forms = forms handed name in
  match Process_entry.fault ~spawned:(handed = By_a_spawn) ~curried ty with
  | Other_argument -> Printf.sprintf "has type %s; %s" (Types.describe_one ty) forms
  | Open_field field ->
      Printf.sprintf "takes %s, and nothing says what kind of device it is; %s" field forms
  | No_device { field; field_ty } ->
      Printf.sprintf "takes %s of type %s, which is no kind of device; %s" field
        (Types.describe_one field_ty) forms
  | Open_argument ->
      Printf.sprintf
        "has type %s, and nothing says what its argument is; write the type of the argument, as \
         in `fun %s (argument : int, inbox) = ...`"
        (Types.describe_one ty) name
  | Open_messages ->
      Printf.sprintf
        "has type %s, and nothing says what its messages are; write their type, as in `fun %s \
         (%s, inbox : int Process.mailbox) = ...`"
        (Types.describe_one ty) name (argument handed)
  | Ends_in_function given ->
      Printf.sprintf
        "ends in a function, of type %s, where its work belongs: the function runs once it is \
         given its argument, as in `%s`"
        (Types.describe_one given)
        (match Types.view given with
        | Function { domain; _ } when Process_entry.is_plain_unit domain -> "f ()"
        | Function _ | Variable _ | Tuple _ | Record _ | Constructed _ -> "f x")
  | Returns result ->
      Printf.sprintf
        "returns a value of type %s, which nothing takes; end it with (), as in `(...; ())`"
        (Types.describe_one result)
