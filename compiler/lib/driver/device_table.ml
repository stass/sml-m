(* Device_table: see device_table.mli. *)

open Toml_table

(* The top level of the file. *)
type t = Toml_table.t

let key = "devices"
let header = "[devices]"

(* The table, where the file has one. *)
let table_of top =
  if not (states top key) then None
  else
    match table top key ~header with
    | Some _ as table -> table
    | None -> refuse_key top key " is not a %s table" header

let of_top top =
  let (_ : Toml_table.t option) = table_of top in
  top

(* {1 What a refusal says to write} *)

(* What a line shows for a parameter: a number that it admits, or the
   parameter's own name in capitals, in whose place one of its words or the name
   of a pad goes. *)
let shown_value ({ parameter; values; _ } : Device_kind.parameter) =
  match values with
  | Flag -> "false"
  | Integers { least; _ } -> Int64.to_string least
  | Words _ | Bytes _ | Pad _ -> Printf.sprintf "\"%s\"" (String.uppercase_ascii parameter)

let choice ({ parameter; values; _ } : Device_kind.parameter) =
  match values with
  | Flag | Integers _ | Bytes _ -> ""
  | Words words ->
    Printf.sprintf ", and %s is one of the words %s"
      (String.uppercase_ascii parameter)
      (listed words)
  | Pad _ ->
    Printf.sprintf ", and %s is such a name of the output pin that is wired to it"
      (String.uppercase_ascii parameter)

let is_required parameter = not (Device_kind.may_be_left_out parameter)

(* The line of a device, with each parameter that it cannot leave out and the one
   that [also] names. *)
let line ?also { Taken_device.field; kind; _ } =
  let is_shown (parameter : Device_kind.parameter) =
    is_required parameter || also = Some parameter.parameter
  in
  let required = List.filter is_shown kind.parameters in
  let stated (parameter : Device_kind.parameter) =
    Printf.sprintf ", %s = %s" parameter.parameter (shown_value parameter)
  in
  let device =
    match required with
    | [] -> "\"NAME\""
    | _ :: _ ->
      Printf.sprintf "{ %s = \"NAME\"%s }" Kind.name_key
        (String.concat "" (List.map stated required))
  in
  Printf.sprintf
    "%s = %s, where NAME is the name that the board prints beside it, such as \
     D7 or I2C0%s"
    (spelled_key field) device
    (String.concat "" (List.map choice required))

(* {1 One line} *)

(* A name that the request of an image can hold. *)
let is_name name =
  let is_name_byte c =
    Char.code c >= Image.least_name_byte
    && Char.code c <= Image.greatest_name_byte
  in
  name <> ""
  && String.length name <= Image.greatest_device_name
  && String.for_all is_name_byte name

(* [what] is named: a device, or the pad of one, which the line may leave out where
   it is [optional]. *)
let name_at ?(optional = false) table key taken ~what =
  let line =
    if optional then
      Printf.sprintf "%s, or leave %s out where the part has no such wire"
        (line ~also:key taken) key
    else line taken
  in
  match text_or_none table key with
  | None ->
    refuse_key table key " is not the name of %s: write %s" what line
  | Some name when is_name name -> name
  | Some name ->
    refuse_key table key
      ": \"%s\" is no name that a board prints, which has 1 to %d letters, \
       digits and marks of ASCII and no blank: write %s"
      (shown name) Image.greatest_device_name line

(* Refuses the first parameter that the line of the device cannot leave out and, as
   [is_stated] says of its name, has no value for. *)
let refuse_unstated table ({ Taken_device.field; kind; _ } as taken) ~is_stated =
  let is_missing (parameter : Device_kind.parameter) =
    is_required parameter && not (is_stated parameter.parameter)
  in
  Option.iter
    (fun ({ parameter; _ } : Device_kind.parameter) ->
      refuse_key table field
        " states no %s, a parameter without a default of %s: write %s" parameter
        kind.name (line taken))
    (List.find_opt is_missing kind.parameters)

let refuse_unknown stated (kind : Device_kind.t) =
  let name ({ parameter; _ } : Device_kind.parameter) = parameter in
  let known =
    (Kind.name_key :: List.map name kind.parameters) @ [ Kind.end_key ]
  in
  List.iter
    (fun key ->
      if not (List.mem key known) then
        refuse_key stated key ": the line of a %s has no such key, only %s"
          kind.name (listed known))
    (keys stated)

(* The number of what the device does when the app ends, which counts from 1:
   what its line states or, where that states nothing, the kind's default. *)
let end_policy stated ({ ends; default_end; name; _ } as kind : Device_kind.t) =
  let numbered = Device_kind.end_number kind in
  match stated with
  | Some stated when states stated Kind.end_key -> (
    match Option.bind (text_or_none stated Kind.end_key) numbered with
    | Some number -> number
    | None ->
      refuse_key stated Kind.end_key
        " is not what a %s can do when the app ends: write one of %s" name
        (String.concat ", " (List.map (Printf.sprintf "\"%s\"") ends)))
  | Some _ | None -> Option.get (numbered default_end)

(* The value that a line states: a pad's by its name, which the board looks up. *)
let stated_value stated parameter (values : Device_kind.values) taken : Container.value =
  match values with
  | Pad { optional; _ } -> Text (name_at stated parameter taken ~optional ~what:"a pad")
  | Flag | Integers _ | Words _ | Bytes _ -> Number (Kind.value_at stated parameter values)

(* What the line of a device asks for: the name alone, or a table. *)
let request table ({ Taken_device.field; kind; _ } as taken) : Container.request =
  let device, stated =
    match Toml_table.table table field ~header:(header ^ " " ^ shown field) with
    | None ->
      let device = name_at table field taken ~what:"a device" in
      refuse_unstated table taken ~is_stated:(fun _ -> false);
      (device, None)
    | Some stated ->
      refuse_unknown stated kind;
      if not (states stated Kind.name_key) then
        refuse stated "has no key %s, the name of the device: write %s"
          Kind.name_key (line taken);
      let device = name_at stated Kind.name_key taken ~what:"a device" in
      refuse_unstated table taken ~is_stated:(states stated);
      (device, Some stated)
  in
  (* What a line leaves out is an optional pad, whose name is then of no bytes, or has
     a default: [refuse_unstated] saw to it. *)
  let left_out default : Device_kind.values -> Container.value = function
    | Pad _ -> Text ""
    | Flag | Integers _ | Words _ | Bytes _ -> Number (Option.get default)
  in
  let value ({ parameter; values; default } : Device_kind.parameter) : Container.value =
    match stated with
    | Some stated when states stated parameter -> stated_value stated parameter values taken
    | Some _ | None -> left_out default values
  in
  let values = List.map value kind.parameters in
  { device; values; end_policy = end_policy stated kind }

(* {1 The table} *)

let refuse_untaken table taken =
  let is_taken key =
    List.exists (fun { Taken_device.field; _ } -> String.equal field key) taken
  in
  let told { Taken_device.field; kind; _ } = Printf.sprintf "%s (%s)" field kind.name in
  List.iter
    (fun key ->
      if not (is_taken key) then
        if taken = [] then
          refuse_key table key
            ": no entry of the program takes a device: remove the line"
        else
          refuse_key table key
            ": no entry of the program takes a device of this name, only %s"
            (listed (List.map told taken)))
    (keys table)

let refuse_unnamed table ({ Taken_device.field; _ } as taken) =
  if not (states table field) then
    refuse table "has no line for %s, which the program takes: add %s" field
      (line taken)

(* The values of the parameters that make the kind's identity. *)
let identity (kind : Device_kind.t) (request : Container.request) =
  let is_of_it ({ parameter; _ } : Device_kind.parameter) =
    List.mem parameter kind.identity
  in
  List.filter
    (fun (parameter, _) -> is_of_it parameter)
    (List.combine kind.parameters request.values)
  |> List.map snd

(* A name, the kind it is used as and the identity tell one device of the board
   from another. *)
let refuse_repeated table =
  Taken_device.each_with_earlier
    (fun earlier ({ Taken_device.field; kind; _ }, (request : Container.request)) ->
      let is_same ((other : Taken_device.t), (asked : Container.request)) =
        String.equal asked.device request.device
        && String.equal other.kind.name kind.name
        && identity kind asked = identity kind request
      in
      let others = List.map (fun name -> "another " ^ name) kind.identity in
      Option.iter
        (fun ((other : Taken_device.t), _) ->
          refuse_key table field
            ": %s has the device \"%s\" already: write %s for one of the two"
            other.field request.device
            (String.concat " or " ("another name" :: others)))
        (List.find_opt is_same earlier))

(* A line has no way to state a string of bytes, and no default stands for one.
   So no device that is asked for has a parameter of that form. *)
let refuse_string { Taken_device.field; kind; process_class; process } =
  Option.iter
    (fun ({ parameter; _ } : Device_kind.parameter) ->
      refuse process
        "the entry of the class %s takes a device %s of the kind %s, whose parameter \
         %s is a string of bytes, which no line of %s can state"
        process_class field kind.name parameter header)
    (List.find_opt Device_kind.is_string kind.parameters)

(* The lines are judged in the file's order, so that of two that name one device
   the later is refused. *)
let requests_of table taken =
  refuse_untaken table taken;
  List.iter (refuse_unnamed table) taken;
  let asked =
    List.map
      (fun key ->
        let device =
          List.find (fun { Taken_device.field; _ } -> String.equal field key) taken
        in
        (device, request table device))
      (keys table)
  in
  refuse_repeated table asked;
  List.map (fun ({ Taken_device.field; _ }, request) -> (field, request)) asked

let requests top taken =
  List.iter refuse_string taken;
  match (table_of top, taken) with
  | Some table, _ -> requests_of table taken
  | None, [] -> []
  | None, ({ process; process_class; field; _ } as first) :: _ ->
    let table = absent top ~header in
    refuse process "the entry of the class %s takes a device %s, and %s: %s"
      process_class field (without table field) (adding table (line first))

let refuse_misplaced top field ~kind ~header ~line =
  Option.iter
    (fun table ->
      if Toml_table.states table field then
        refuse_key table field ": a %s is stated under %s: write %s there, and remove this line" kind
          header line)
    (table_of top)

let fields top = Option.fold ~none:[] ~some:keys (table_of top)

let states top field =
  match table_of top with
  | Some table -> Toml_table.states table field
  | None -> false

let line top field =
  Option.bind (table_of top) (fun table -> Toml_table.line_of_key table field)
