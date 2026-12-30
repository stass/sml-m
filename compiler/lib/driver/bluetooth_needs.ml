(* Bluetooth_needs: see bluetooth_needs.mli. *)

type line =
  | Characteristic of Bluetooth_lines.service * Bluetooth_lines.characteristic
  | Data of Toml_table.t * Bluetooth_lines.data

let characteristic_kind = "Bluetooth.characteristic"
let advertisement_kind = "Bluetooth.advertisement"

let is_stated_here ({ kind; _ } : Taken_device.t) =
  List.mem kind.name [ characteristic_kind; advertisement_kind ]

(* The lines of which a program takes each by its name, in the file's order but for
   the line of data, which comes last. *)
let lines ({ services; advertisement; data; _ } : Bluetooth_lines.t) =
  let of_service (service : Bluetooth_lines.service) =
    List.map (fun one -> Characteristic (service, one)) service.characteristics
  in
  let of_data =
    match (advertisement, data) with
    | Some table, Some data -> [ Data (table, data) ]
    | None, _ | _, None -> []
  in
  List.concat_map of_service services @ of_data

let name_of = function
  | Characteristic (_, { name; _ }) -> name
  | Data (_, { data_name; _ }) -> data_name

let table_of = function
  | Characteristic ({ table; _ }, _) -> table
  | Data (table, _) -> table

let kind_of = function
  | Characteristic _ -> characteristic_kind
  | Data _ -> advertisement_kind

(* {1 Requests} *)

(* The board's name of its radio, which no line states. *)
let entry = "BLUETOOTH"

(* The request that gives each parameter of [kind], which the Basis declares, the
   value that [value_of] has for its name. *)
let request (kind : Device_kind.t) value_of : Container.request =
  { device = entry;
    values =
      List.map
        (fun ({ parameter; _ } : Device_kind.parameter) -> value_of parameter)
        kind.parameters;
    end_policy = Option.get (Device_kind.end_number kind kind.default_end) }

let unknown kind parameter =
  Internal_error.unlocated
    (Printf.sprintf "no line of [bluetooth] gives a value for %s of %s" parameter kind)

let of_characteristic (service : Bluetooth_lines.service)
    ({ name; identifier; bytes; first; phone; place; _ } : Bluetooth_lines.characteristic) =
  let may (right : Bluetooth.right) = Container.Number (if List.mem right phone then 1L else 0L) in
  function
  | "service" -> Container.Text (service.service_identifier :> string)
  | "identifier" -> Text (identifier :> string)
  | "bytes" -> Number (Int64.of_int bytes)
  | "first" -> Text first
  | "description" -> Text name
  | "read" -> may Read
  | "write" -> may Write
  | "notify" -> may Notify
  | "place" -> Number (Int64.of_int place)
  | parameter -> unknown characteristic_kind parameter

let of_advertisement ({ board_name; listed; data; _ } : Bluetooth_lines.t) = function
  | "name" -> Container.Text (Option.value board_name ~default:"")
  | "listed" ->
    let identifier ({ service_identifier; _ } : Bluetooth_lines.service) =
      (service_identifier :> string)
    in
    Text (String.concat "" (List.map identifier listed))
  | "key" ->
    let key ({ key; _ } : Bluetooth_lines.data) = Bluetooth_advertisement.key_bytes key in
    Text (Option.fold data ~none:"" ~some:key)
  | "bytes" ->
    Number (Option.fold data ~none:0L
              ~some:(fun ({ data_bytes; _ } : Bluetooth_lines.data) -> Int64.of_int data_bytes))
  | parameter -> unknown advertisement_kind parameter

let request_of lines kind = function
  | Characteristic (service, characteristic) ->
    request kind (of_characteristic service characteristic)
  | Data _ -> request kind (of_advertisement lines)

(* {1 The lines against what the program takes} *)

let refuse_untaken line ~others =
  let name = name_of line in
  let has_name ({ field; _ } : Taken_device.t) = String.equal field name in
  match List.find_opt has_name others with
  | Some { kind; process_class; _ } ->
    Toml_table.refuse_key (table_of line) name
      ": the entry of the class %s takes %s as a %s, and the line makes it a %s: write another name for \
       one of the two"
      process_class (Toml_table.shown name) kind.name (kind_of line)
  | None ->
    Toml_table.refuse_key (table_of line) name
      ": no entry of the program takes a %s of this name: %s" (kind_of line)
      (if Initial.bindable name then
         Printf.sprintf
           "remove the line, or add %s : %s to the record of devices that an entry takes" name
           (kind_of line)
       else "remove the line, or write it under a name that a field of a program can have")

let least_line ({ field; kind; _ } : Taken_device.t) =
  let line = Printf.sprintf "%s = %s" (Toml_table.spelled_key field) in
  if String.equal kind.name characteristic_kind then
    (Bluetooth_lines.service_header "NAME", line Bluetooth_lines.example)
  else (Bluetooth_lines.advertisement_header, line Bluetooth_lines.data_example)

let refuse_unstated (lines : Bluetooth_lines.t) 
    ({ field; kind; process_class; process } as device : Taken_device.t) =
  let header, line = least_line device in
  match lines.advertisement with
  | Some table when String.equal kind.name advertisement_kind ->
    Toml_table.refuse table "has no line for %s, which the entry of the class %s takes as a %s: add %s" field
      process_class kind.name line
  | Some _ | None ->
    Toml_table.refuse process
      "the entry of the class %s takes %s, a %s, and no line of the project file states it: %s"
      process_class field kind.name
      (Toml_table.adding (Toml_table.absent lines.top ~header) line)

let requests lines_of_file ~taken ~others =
  let lines = lines lines_of_file in
  let is_of ({ field; kind; _ } : Taken_device.t) line =
    String.equal field (name_of line) && String.equal kind.name (kind_of line)
  in
  List.iter
    (fun line ->
      if not (List.exists (fun device -> is_of device line) taken) then
        refuse_untaken line ~others:(taken @ others))
    lines;
  List.map
    (fun (device : Taken_device.t) ->
      match List.find_opt (is_of device) lines with
      | Some line -> (device.field, request_of lines_of_file device.kind line)
      | None -> refuse_unstated lines_of_file device)
    taken

(* The name of the setting, by which a product's policy binds it. *)
let setting_name = "advertisement"

let settings (lines : Bluetooth_lines.t) ~kinds : Container.need list =
  match lines with
  | { data = Some _; _ } | { board_name = None; listed = []; data = None; _ } -> []
  | { data = None; _ } ->
    let kind = Device_kind.named kinds advertisement_kind in
    [ { kind = kind.identification; name = setting_name;
        request = Some (request kind (of_advertisement lines)) } ]

let line_of_field lines_of_file field =
  let is_its line = String.equal (name_of line) field in
  Option.bind
    (List.find_opt is_its (lines lines_of_file))
    (fun line -> Toml_table.line_of_key (table_of line) field)

let line_of_settings ({ top; _ } : Bluetooth_lines.t) =
  Toml_table.line_of_key top Bluetooth_lines.key

(* {1 The listing} *)

(* A line as the file states it or would, and what the build made up of it. *)
let listed_line key value ~of_build =
  Printf.sprintf "%-32s # %s\n" (key ^ " = " ^ value) of_build

let spelled_identifier identifier =
  Toml_table.spelled_text (Bluetooth_identifier.written identifier)

let origin table = if Toml_table.states table "id" then "stated" else "id derived from the name"
let array items = "[" ^ String.concat ", " items ^ "]"

let listed_characteristic
    ({ name; line; identifier; bytes; first; phone; _ } : Bluetooth_lines.characteristic) =
  let right right = Toml_table.spelled_text (Bluetooth.right_info right).name in
  let byte byte = string_of_int (Char.code byte) in
  let first =
    if first = "" then ""
    else ", first = " ^ array (List.map byte (List.of_seq (String.to_seq first)))
  in
  listed_line (Toml_table.spelled_key name)
    (Printf.sprintf "{ id = %s, bytes = %d, phone = %s%s }" (spelled_identifier identifier) bytes
       (array (List.map right phone))
       first)
    ~of_build:(origin line)

let listed_service
    ({ service_name; table; service_identifier; characteristics } : Bluetooth_lines.service) =
  Printf.sprintf "\n%s\n" (Bluetooth_lines.service_header service_name)
  ^ listed_line "id" (spelled_identifier service_identifier) ~of_build:(origin table)
  ^ String.concat "" (List.map listed_characteristic characteristics)

let listed_data ({ data_name; data_line; key; data_bytes } : Bluetooth_lines.data) =
  let under, of_build =
    match key with
    | Company number -> (Printf.sprintf "company = 0x%04X" number, "stated")
    | Identifier identifier -> ("id = " ^ spelled_identifier identifier, origin data_line)
  in
  listed_line (Toml_table.spelled_key data_name)
    (Printf.sprintf "{ %s, bytes = %d }" under data_bytes)
    ~of_build

let listing ({ top; board_name; services; listed; data; advertisement } : Bluetooth_lines.t) =
  if not (Toml_table.states top Bluetooth_lines.key) then ""
  else
    let name =
      match board_name with
      | Some name -> listed_line "name" (Toml_table.spelled_text name) ~of_build:"stated"
      | None ->
        Printf.sprintf "# name: none, so the board is %s and four characters of its address\n"
          Bluetooth.default_name_start
    in
    let list =
      if listed = [] then ""
      else
        let service ({ service_name; _ } : Bluetooth_lines.service) =
          Toml_table.spelled_text service_name
        in
        listed_line "services" (array (List.map service listed)) ~of_build:"stated"
    in
    let advertised =
      if Option.is_none advertisement then ""
      else
        Printf.sprintf "\n%s\n%s%s" Bluetooth_lines.advertisement_header list
          (Option.fold data ~none:"" ~some:listed_data)
    in
    "\n[bluetooth]\n" ^ name ^ String.concat "" (List.map listed_service services) ^ advertised
