(* Store_needs: see store_needs.mli. *)

let number_kind = "Store.number"
let bytes_kind = "Store.bytes"

(* The board's name of its memory, which no line states. *)
let entry = "STORE"

let kind_of : Store_lines.stated -> string = function Number _ -> number_kind | Bytes _ -> bytes_kind

let is_stated_here ({ kind; _ } : Taken_device.t) = List.mem kind.name [ number_kind; bytes_kind ]

let line_for ({ field; kind; _ } : Taken_device.t) =
  if String.equal kind.name bytes_kind then Store_lines.bytes_line field else Store_lines.number_line field

let least_line device = (Store_lines.header, line_for device)

let kept_under ~project name = project ^ Store.separator ^ name
let key ~project name = String.sub (Sha1.digest (kept_under ~project name)) 0 Store.key_bytes

let lines ({ table; lines; _ } : Store_lines.t) =
  let of_table table =
    List.map
      (fun ({ name; stated } : Store_lines.line) ->
        { Taken_line.table; name; kind = kind_of stated; stated })
      lines
  in
  Option.fold table ~none:[] ~some:of_table

(* A file states a line, so the project has one. *)
let project_of ({ top; _ } : Store_lines.t) = Option.get (Toml_table.name_untrusted top)

let value_of ~project name (stated : Store_lines.stated) parameter : Container.value =
  let own, number =
    match stated with Number first -> ("first", first) | Bytes most -> ("bytes", Int64.of_int most)
  in
  if String.equal parameter "key" then Text (key ~project name)
  else if String.equal parameter own then Number number
  else
    Internal_error.unlocated
      (Printf.sprintf "no line of %s gives a value for %s of %s" Store_lines.header parameter
         (kind_of stated))

(* A line that states a value of the other kind than the program takes: the line for the
   program's.  No two of [taken] have one name. *)
let refuse_other_kind { Taken_line.table; name; kind; _ } ~(taken : Taken_device.t list) =
  let is_other (device : Taken_device.t) =
    String.equal device.field name && not (String.equal device.kind.name kind)
  in
  let refuse (device : Taken_device.t) =
    Toml_table.refuse_key table name
      ": the entry of the class %s takes %s as a %s, and the line makes it a %s: write %s, or take it \
       as a %s"
      device.process_class (Toml_table.shown name) device.kind.name kind (line_for device) kind
  in
  Option.iter refuse (List.find_opt is_other taken)

let requests (stated : Store_lines.t) ~taken ~others =
  let unstated device =
    let header, line = least_line device in
    Taken_line.refuse_unstated stated.top device ~table:stated.table ~header ~line
  in
  let request ((device : Taken_device.t), ({ name; stated = of_value; _ } : Store_lines.stated Taken_line.t)) =
    (device.field,
     Taken_line.request device.kind ~entry (value_of ~project:(project_of stated) name of_value))
  in
  List.iter (refuse_other_kind ~taken) (lines stated);
  List.map request (Taken_line.matched (lines stated) ~taken ~others ~unstated)

let line_of_field stated = Taken_line.line_of_field (lines stated)

let listing (stated : Store_lines.t) =
  let line ({ name; stated = of_value } : Store_lines.line) =
    let value =
      match of_value with Number first -> Int64.to_string first | Bytes most -> Printf.sprintf "{ bytes = %d }" most
    in
    Printf.sprintf "%-32s # kept as %s\n"
      (Printf.sprintf "%s = %s" (Toml_table.spelled_key name) value)
      (Toml_table.shown (kept_under ~project:(project_of stated) name))
  in
  if stated.lines = [] then ""
  else Printf.sprintf "\n%s\n%s" Store_lines.header (String.concat "" (List.map line stated.lines))
