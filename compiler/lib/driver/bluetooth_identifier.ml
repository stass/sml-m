(* Bluetooth_identifier: see bluetooth_identifier.mli. *)

type t = string

(* The bytes that hexadecimal digits write, two digits each; [None] for text that
   holds something else. *)
let bytes_of digits =
  match Seq.init (String.length digits / 2) (fun at -> String.sub digits (2 * at) 2) with
  | pairs
    when String.length digits mod 2 = 0 && String.for_all Char.Ascii.is_hex_digit digits ->
    Some
      (String.of_seq (Seq.map (fun pair -> Char.chr (int_of_string ("0x" ^ pair))) pairs))
  | _ -> None

let digits_of bytes =
  String.concat ""
    (List.map (fun byte -> Printf.sprintf "%02x" (Char.code byte)) (List.of_seq (String.to_seq bytes)))

(* The characters of each group of a long identifier, a dash between each two. *)
let groups = [ 8; 4; 4; 4; 12 ]

let read text =
  match String.split_on_char '-' text with
  | [ short ] when String.length short = 2 * Bluetooth.short_bytes ->
    bytes_of ("0000" ^ short ^ Bluetooth.base_end)
  | parts when List.map String.length parts = groups -> bytes_of (String.concat "" parts)
  | _ -> None

(* The name-based identifier of version 5: the first bytes of the digest of the
   namespace and the text, with the version in the high half of byte 6 and the
   variant in the two high bits of byte 8. *)
let of_text text =
  let namespace = Option.get (read Bluetooth.namespace) in
  let digest = Sha1.digest (namespace ^ text) in
  String.init Bluetooth.identifier_bytes (fun at ->
      let byte = Char.code digest.[at] in
      Char.chr
        (match at with
        | 6 -> 0x50 lor (byte land 0x0F)
        | 8 -> 0x80 lor (byte land 0x3F)
        | _ -> byte))

let of_service name = of_text name
let of_characteristic ~service name = of_text (service ^ Bluetooth.separator ^ name)

let holds_separator name =
  let size = String.length Bluetooth.separator in
  let is_at at = String.equal (String.sub name at size) Bluetooth.separator in
  List.exists is_at (List.init (max 0 (String.length name - size + 1)) Fun.id)

(* The bytes of a short identifier in its long form. *)
let short_at = 2

let short identifier =
  let number = String.get_uint16_be identifier short_at in
  if Option.equal String.equal (read (Printf.sprintf "%04x" number)) (Some identifier) then
    Some number
  else None

type place = Service | Characteristic

let is_kept identifier place =
  let keeps number kept =
    let { Bluetooth_types.first; last; service; characteristic; _ } = Bluetooth.kept_info kept in
    let from_place = match place with Service -> service | Characteristic -> characteristic in
    from_place && first <= number && number <= last
  in
  (* Of the console that is a service of the firmware's own on one board. *)
  let of_console part =
    let from_place = match (place, part) with
      | Service, Bluetooth_types.Console_identifier_service -> true
      | Characteristic, (Console_identifier_to_board | Console_identifier_to_host) -> true
      | Service, (Console_identifier_to_board | Console_identifier_to_host)
      | Characteristic, Console_identifier_service -> false
    in
    let info : Bluetooth_types.console_identifier_info = Bluetooth.console_identifier_info part in
    from_place && String.equal info.identifier (digits_of identifier)
  in
  match short identifier with
  | Some number -> List.exists (keeps number) Bluetooth.kept_list
  | None ->
    List.exists of_console Bluetooth.console_identifier_list
    || (place = Service && String.equal (digits_of identifier) Bluetooth.message_identifier)

let on_air identifier =
  let bytes =
    if Option.is_some (short identifier) then
      String.sub identifier short_at Bluetooth.short_bytes
    else identifier
  in
  let length = String.length bytes in
  String.init length (fun at -> bytes.[length - 1 - at])

let written identifier =
  match short identifier with
  | Some number -> Printf.sprintf "%04X" number
  | None ->
    let digits = digits_of identifier in
    let group at size = (at + size, String.sub digits at size) in
    String.concat "-" (snd (List.fold_left_map group 0 groups))
