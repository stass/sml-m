(* Bluetooth_lines: see bluetooth_lines.mli. *)

open Toml_table

type characteristic = {
  name : string;
  line : Toml_table.t;
  identifier : Bluetooth_identifier.t;
  bytes : int;
  first : string;
  phone : Bluetooth.right list;
  place : int;
}

type service = {
  service_name : string;
  table : Toml_table.t;
  service_identifier : Bluetooth_identifier.t;
  characteristics : characteristic list;
}

type data = {
  data_name : string;
  data_line : Toml_table.t;
  key : Bluetooth_advertisement.key;
  data_bytes : int;
}

type t = {
  top : Toml_table.t;
  board_name : string option;
  services : service list;
  listed : service list;
  advertisement : Toml_table.t option;
  data : data option;
}

let key = "bluetooth"
let header = "[bluetooth]"
let services_header = "[bluetooth.service]"
let service_header name = Printf.sprintf "[bluetooth.service.%s]" (spelled_key name)
let advertisement_header = "[bluetooth.advertisement]"

(* The table at [key], where the table states it. *)
let subtable parent key ~header =
  if not (states parent key) then None
  else
    match table parent key ~header with
    | Some _ as found -> found
    | None -> refuse_key parent key " is not a table: write %s and its lines under it" header

let refuse_others table known ~what =
  List.iter
    (fun key ->
      if not (List.mem key known) then
        refuse_key table key ": %s has no such key, only %s" what (listed known))
    (keys table)

(* {1 Identifiers} *)

let id_key = "id"

(* What the line [id] of [table] states, held to its [place]; [derived] where it
   states none. *)
let identifier table (place : Bluetooth_identifier.place) ~derived =
  if not (states table id_key) then derived
  else
    let text = text table id_key in
    let instead =
      Printf.sprintf "or remove the line, and the build derives %s from the name"
        (Bluetooth_identifier.written derived)
    in
    match Bluetooth_identifier.read text with
    | None ->
      refuse_key table id_key
        ": \"%s\" is no identifier: write the four hexadecimal digits of one of \
         Bluetooth's own, as in \"180F\", or the 36 characters of a long one, %s"
        (shown text) instead
    | Some identifier when Bluetooth_identifier.is_kept identifier place ->
      refuse_key table id_key
        ": the firmware keeps %s for what it serves itself, so no line of a %s \
         states it: write another, %s"
        (Bluetooth_identifier.written identifier)
        (match place with Service -> "service or of data" | Characteristic -> "characteristic")
        instead
    | Some identifier -> identifier

(* {1 A characteristic} *)

let bytes_key = "bytes"
let phone_key = "phone"
let first_key = "first"
let example = "{ bytes = 1, phone = [\"read\"] }"

let right_name right = (Bluetooth.right_info right).name
let rights = List.map right_name Bluetooth.right_list
let quoted = List.map (Printf.sprintf "\"%s\"")

let phone table =
  let right word =
    match List.find_opt (fun right -> String.equal (right_name right) word) Bluetooth.right_list with
    | Some right -> right
    | None ->
      refuse_key table phone_key ": \"%s\" is nothing that a phone may do: write of %s those that it may"
        (shown word)
        (listed (quoted rights))
  in
  match texts table phone_key with
  | [] ->
    refuse_key table phone_key " is empty, so a phone may do nothing: write of %s those that it may"
      (listed (quoted rights))
  | words ->
    let stated = List.map right words in
    List.filter (fun right -> List.mem right stated) Bluetooth.right_list

let first table ~bytes =
  if not (states table first_key) then ""
  else
    let is_byte number = Int64.unsigned_compare number 0xFFL <= 0 in
    match numbers_or_none table first_key with
    | Some numbers when List.for_all is_byte numbers ->
      let count = List.length numbers in
      if count > bytes then
        refuse_key table first_key
          " has %d bytes, and the value has at most %d: write fewer, or raise bytes" count bytes;
      String.of_seq (Seq.map (fun number -> Char.chr (Int64.to_int number)) (List.to_seq numbers))
    | Some _ | None ->
      refuse_key table first_key
        " is not an array of bytes, each a number from 0 to 255: write it as in first = [100]"

(* Refuses a line that leaves out [key], which has no default. *)
let require table name line key ~means ~instead =
  if not (states line key) then
    refuse_key table name " states no %s, %s, which has no default: add %s" key means instead

let characteristic service ~service_name ~is_device place name =
  let line = Option.get (table service name ~header:(service_header service_name ^ " " ^ shown name)) in
  let length = String.length name in
  if length > Bluetooth.description_bytes then
    refuse_key service name
      ": the name of a characteristic is also its description on the air, which has at \
       most %d bytes, and this one has %d: write a shorter name here and in the program"
      Bluetooth.description_bytes length;
  if is_device name then
    refuse_key service name
      ": [devices] has a line of this name too, and a program takes each device by \
       its name: write another name for one of the two";
  refuse_others line [ bytes_key; phone_key; id_key; first_key ] ~what:"a characteristic";
  require service name line bytes_key ~means:"the most bytes of its value"
    ~instead:(Printf.sprintf "bytes = 1, or as many as it needs up to %d" Bluetooth.value_bytes);
  require service name line phone_key ~means:"what a phone may do with it"
    ~instead:(Printf.sprintf "phone = [\"read\"], or of %s those that it may" (listed (quoted rights)));
  let bytes = between line bytes_key ~least:1 ~most:Bluetooth.value_bytes in
  { name;
    line;
    identifier =
      identifier line Characteristic
        ~derived:(Bluetooth_identifier.of_characteristic ~service:service_name name);
    bytes;
    first = first line ~bytes;
    phone = phone line;
    place }

(* {1 The services} *)

(* Whether the key of a service names a characteristic, which a table does, or is
   the statement [id].  Any other key is refused. *)
let names_characteristic service service_header key =
  let is_table = Option.is_some (table service key ~header:service_header) in
  match (String.equal key id_key, is_table) with
  | true, false -> false
  | false, true -> true
  | true, true ->
    refuse_key service key
      ": the key is the identifier of the service, so no characteristic has the name: write another name"
  | false, false ->
    refuse_key service key
      ": of a service only id is stated so, and a characteristic is a table: write %s = %s"
      (spelled_key key) example

let refuse_repeated_identifier service =
  Taken_device.each_with_earlier (fun earlier { name; identifier; _ } ->
      let has_it other = String.equal (other.identifier :> string) (identifier :> string) in
      Option.iter
        (fun other ->
          refuse_key service name
            " has the identifier %s, which %s has in the same service: write another id for one of \
             the two"
            (Bluetooth_identifier.written identifier)
            (shown other.name))
        (List.find_opt has_it earlier))

(* The most places that a request can number. *)
let most_places = 0x100

let service services ~is_device service_name =
  let header = service_header service_name in
  let table =
    match table services service_name ~header with
    | Some table -> table
    | None ->
      refuse_key services service_name ": a service is a table: write %s and its lines under it" header
  in
  if Bluetooth_identifier.holds_separator service_name then
    refuse_key services service_name
      ": the name of a service has no %s in it, which stands between the names of a service and of a \
       characteristic where an identifier is derived from them: write a name without it"
      Bluetooth.separator;
  let names = List.filter (names_characteristic table header) (keys table) in
  let service_identifier =
    identifier table Service ~derived:(Bluetooth_identifier.of_service service_name)
  in
  if List.length names > most_places then
    refuse table "has %d characteristics, and a service has at most %d: write fewer"
      (List.length names) most_places;
  let characteristics =
    List.mapi (characteristic table ~service_name ~is_device) names
  in
  refuse_repeated_identifier table characteristics;
  { service_name; table; service_identifier; characteristics }

let refuse_shared_name =
  Taken_device.each_with_earlier (fun earlier ({ table; _ }, { name; _ }) ->
      Option.iter
        (fun (other, _) ->
          refuse_key table name
            ": the service %s has a characteristic of this name too, and a program takes each by its \
             name: write another name for one of the two"
            (shown other.service_name))
        (List.find_opt (fun (_, other) -> String.equal other.name name) earlier))

let refuse_shared_identifier table =
  Taken_device.each_with_earlier (fun earlier { service_name; service_identifier; _ } ->
      let has_it other =
        String.equal (other.service_identifier :> string) (service_identifier :> string)
      in
      Option.iter
        (fun other ->
          refuse_key table service_name
            " has the identifier %s, which the service %s has: write another id for one of the two"
            (Bluetooth_identifier.written service_identifier)
            (shown other.service_name))
        (List.find_opt has_it earlier))

let services_of bluetooth ~is_device =
  match subtable bluetooth "service" ~header:services_header with
  | None -> []
  | Some table ->
    let services = List.map (service table ~is_device) (keys table) in
    let of_service service =
      List.map (fun characteristic -> (service, characteristic)) service.characteristics
    in
    refuse_shared_name (List.concat_map of_service services);
    refuse_shared_identifier table services;
    services

(* {1 The advertisement} *)

let services_key = "services"
let company_key = "company"
let data_example = "{ bytes = 2 }"

(* The services of the list, each once, each one that the board will have. *)
let listed_services advertisement services =
  if not (states advertisement services_key) then []
  else begin
    if Option.is_some (table advertisement services_key ~header:advertisement_header) then
      refuse_key advertisement services_key
        ": the key is the list of the services, so no line of data has the name: write another name";
    let names = List.map (fun { service_name; _ } -> service_name) services in
    let listed_one name =
      match List.find_opt (fun service -> String.equal service.service_name name) services with
      | Some { characteristics = []; _ } ->
        refuse_key advertisement services_key
          ": the service \"%s\" has no characteristic, so the board does not have it: add one, or \
           take the service out of the list"
          (shown name)
      | Some service -> service
      | None ->
        refuse_key advertisement services_key ": \"%s\" is no service of this file%s" (shown name)
          (if names = [] then ", which states none: remove the line"
           else Printf.sprintf ": write of %s" (listed (quoted (List.map shown names))))
    in
    let stated = texts advertisement services_key in
    Taken_device.each_with_earlier
      (fun earlier name ->
        if List.mem name earlier then
          refuse_key advertisement services_key " has \"%s\" twice: remove one of the two" (shown name))
      stated;
    List.map listed_one stated
  end

let data_key line ~name : Bluetooth_advertisement.key =
  if states line company_key then begin
    if states line id_key then
      refuse_key line company_key
        " is stated beside id, and the data goes out under one of the two: remove the other";
    Company (between line company_key ~least:0 ~most:0xFFFF)
  end
  else Identifier (identifier line Service ~derived:(Bluetooth_identifier.of_service name))

let data_of advertisement ~is_device ~is_characteristic =
  let line_of name =
    match table advertisement name ~header:(advertisement_header ^ " " ^ shown name) with
    | Some line -> (name, line)
    | None ->
      refuse_key advertisement name
        ": only services is stated so, and the line of data is a table: write %s = %s"
        (spelled_key name) data_example
  in
  let is_list key = String.equal key services_key in
  match List.map line_of (List.filter (Fun.negate is_list) (keys advertisement)) with
  | [] -> None
  | (first, _) :: (second, _) :: _ ->
    refuse_key advertisement second
      ": the advertisement has one line of data, and %s is one: remove one of the two" (shown first)
  | [ (name, line) ] ->
    if is_device name || is_characteristic name then
      refuse_key advertisement name
        ": %s has a line of this name too, and a program takes each device by its name: write \
         another name for one of the two"
        (if is_device name then "[devices]" else "a service");
    refuse_others line [ bytes_key; id_key; company_key ] ~what:"the line of data";
    require advertisement name line bytes_key ~means:"the most bytes of the data"
      ~instead:"bytes = 2, or as many as it needs";
    Some
      { data_name = name;
        data_line = line;
        key = data_key line ~name;
        data_bytes = between line bytes_key ~least:1 ~most:Bluetooth.data_bytes }

(* {1 Whether the lines fit the advertisement} *)

let packet { services; listed; data; _ } : Bluetooth_advertisement.t =
  let identifiers = List.map (fun { service_identifier; _ } -> service_identifier) in
  let has_characteristic { characteristics; _ } = characteristics <> [] in
  { services = identifiers (List.filter has_characteristic services);
    listed = identifiers listed;
    data = Option.map (fun { key; data_bytes; _ } -> (key, data_bytes)) data }

(* Names each line that has a part in the packet, with its bytes, and says what to
   change.  The packet is measured as it is sent, with the flags, which no line
   states. *)
let refuse_unfitting advertisement ({ listed = in_list; data; _ } as t) =
  let bytes_of fields =
    List.fold_left (fun sum field -> sum + Bluetooth_advertisement.field_bytes field) 0 fields
  in
  let of_kinds kinds = List.partition (fun (field, _) -> List.mem field kinds) in
  let fields = Bluetooth_advertisement.fields (packet t) in
  let flags, stated = of_kinds Bluetooth_types.[ Flags ] fields in
  let of_data, of_list =
    of_kinds Bluetooth_types.[ Data_of_company; Data_of_long; Data_of_short ] stated
  in
  let of_long, _ =
    of_kinds Bluetooth_types.[ Data_of_long; Long_list_complete; Long_list_incomplete ] stated
  in
  if bytes_of fields > Bluetooth.packet_bytes then begin
    let list_part =
      if in_list = [] then []
      else
        let names = List.map (fun { service_name; _ } -> spelled_text service_name) in_list in
        [ ( services_key,
            Printf.sprintf "%s = [%s] %d" services_key (String.concat ", " names) (bytes_of of_list) ) ]
    in
    let data_part { data_name; _ } =
      (data_name, Printf.sprintf "%s %d" (shown data_name) (bytes_of of_data))
    in
    let parts = list_part @ List.map data_part (Option.to_list data) in
    let advice =
      match (in_list, data) with
      | [], _ -> "lower the bytes of the data"
      | _ :: _, None -> "take a service out of the list"
      | _ :: _, Some { data_bytes; _ } when bytes_of fields - data_bytes >= Bluetooth.packet_bytes ->
        "take a service out of the list"
      | _ :: _, Some _ -> "take a service out of the list, or lower the bytes of the data"
    in
    refuse_key advertisement
      (fst (List.hd parts))
      ": the advertisement has %d bytes for its list and its data, and the file needs %d: %s%s: %s"
      (Bluetooth.packet_bytes - bytes_of flags)
      (bytes_of stated)
      (listed (List.map snd parts))
      (if of_long = [] then ""
       else Printf.sprintf ", where each long identifier takes %d" Bluetooth.identifier_bytes)
      advice
  end

(* {1 The table} *)

(* A name of no bytes asks for the board's own, as a file without one does.  The
   reader of the file has seen to it that the name is UTF-8. *)
let board_name bluetooth =
  let key = "name" in
  if not (states bluetooth key) then None
  else begin
    let name = text bluetooth key in
    let length = String.length name in
    if String.contains name '\000' then
      refuse_key bluetooth key " has a zero byte, at which a name ends: write it without one";
    if length > Bluetooth.name_bytes then
      refuse_key bluetooth key
        " has %d bytes, and an answer to a scan has room for %d: write a shorter one" length
        Bluetooth.name_bytes;
    if name = "" then None else Some name
  end

let of_top top ~is_device =
  match subtable top key ~header with
  | None ->
    { top; board_name = None; services = []; listed = []; advertisement = None; data = None }
  | Some bluetooth ->
    refuse_others bluetooth [ "name"; "service"; "advertisement" ] ~what:"the table";
    let board_name = board_name bluetooth in
    let services = services_of bluetooth ~is_device in
    let advertisement = subtable bluetooth "advertisement" ~header:advertisement_header in
    let is_characteristic name =
      let has_it { characteristics; _ } =
        List.exists (fun (one : characteristic) -> String.equal one.name name) characteristics
      in
      List.exists has_it services
    in
    let listed, data =
      match advertisement with
      | None -> ([], None)
      | Some table ->
        let listed = listed_services table services in
        (listed, data_of table ~is_device ~is_characteristic)
    in
    let t = { top; board_name; services; listed; advertisement; data } in
    Option.iter (fun table -> refuse_unfitting table t) advertisement;
    t
