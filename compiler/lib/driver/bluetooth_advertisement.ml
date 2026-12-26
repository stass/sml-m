(* Bluetooth_advertisement: see bluetooth_advertisement.mli. *)

type key = Identifier of Bluetooth_identifier.t | Company of int

(* A company's number has its high byte first in an image, as an identifier has,
   and its low byte first on the air. *)
let company number ~set =
  let bytes = Bytes.create Bluetooth.company_bytes in
  set bytes 0 number;
  Bytes.to_string bytes

let key_bytes = function
  | Identifier identifier -> (identifier :> string)
  | Company number -> company number ~set:Bytes.set_uint16_be

type t = {
  services : Bluetooth_identifier.t list;
  listed : Bluetooth_identifier.t list;
  data : (key * int) option;
}

let is_short identifier = Option.is_some (Bluetooth_identifier.short identifier)

let flags services =
  let sort : Bluetooth.sort = if services = [] then Broadcaster else Connectable in
  [ (Bluetooth_types.Flags, String.make 1 (Char.chr (Bluetooth.sort_info sort).flags)) ]

let data_field (key, length) =
  let field, sent =
    match key with
    | Company number ->
      (Bluetooth_types.Data_of_company, company number ~set:Bytes.set_uint16_le)
    | Identifier identifier ->
      ( (if is_short identifier then Data_of_short else Data_of_long),
        Bluetooth_identifier.on_air identifier )
  in
  (field, sent ^ String.make length '\000')

(* The list of one width, where it has a member.  It is complete where it names
   every service of its width. *)
let list_field { services; listed; _ } ~of_width ~complete ~incomplete =
  match List.filter of_width listed with
  | [] -> []
  | members ->
    let is_listed service = List.mem service members in
    let whole = List.for_all is_listed (List.filter of_width services) in
    [ ( (if whole then complete else incomplete),
        String.concat "" (List.map Bluetooth_identifier.on_air members) ) ]

let fields t =
  flags t.services
  @ Option.to_list (Option.map data_field t.data)
  @ list_field t ~of_width:is_short ~complete:Bluetooth_types.Short_list_complete
      ~incomplete:Short_list_incomplete
  @ list_field t
      ~of_width:(Fun.negate is_short)
      ~complete:Bluetooth_types.Long_list_complete ~incomplete:Long_list_incomplete

let field_bytes (_, content) = Bluetooth.field_header_bytes + String.length content
