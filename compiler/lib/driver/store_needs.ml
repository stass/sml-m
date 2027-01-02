(* Store_needs: see store_needs.mli. *)

let number_kind = "Store.number"

(* The board's name of its memory, which no line states. *)
let entry = "STORE"

let is_stated_here ({ kind; _ } : Taken_device.t) = String.equal kind.name number_kind

let least_line ({ field; _ } : Taken_device.t) =
  (Store_lines.header, Printf.sprintf "%s = %s" (Toml_table.spelled_key field) Store_lines.example)

let kept_under ~project name = project ^ Store.separator ^ name
let key ~project name = String.sub (Sha1.digest (kept_under ~project name)) 0 Store.key_bytes

let lines ({ table; numbers; _ } : Store_lines.t) =
  let of_table table =
    List.map
      (fun (number : Store_lines.number) ->
        { Taken_line.table; name = number.name; kind = number_kind; stated = number })
      numbers
  in
  Option.fold table ~none:[] ~some:of_table

(* A file states a line, so the project has one. *)
let project_of ({ top; _ } : Store_lines.t) = Option.get (Toml_table.name_untrusted top)

let value_of ~project ({ name; first } : Store_lines.number) = function
  | "key" -> Container.Text (key ~project name)
  | "first" -> Number first
  | parameter ->
    Internal_error.unlocated
      (Printf.sprintf "no line of %s gives a value for %s of %s" Store_lines.header parameter number_kind)

let requests (stated : Store_lines.t) ~taken ~others =
  let unstated device =
    let header, line = least_line device in
    Taken_line.refuse_unstated stated.top device ~table:stated.table ~header ~line
  in
  let request ((device : Taken_device.t), (line : Store_lines.number Taken_line.t)) =
    (device.field,
     Taken_line.request device.kind ~entry (value_of ~project:(project_of stated) line.stated))
  in
  List.map request (Taken_line.matched (lines stated) ~taken ~others ~unstated)

let line_of_field stated = Taken_line.line_of_field (lines stated)

let listing (stated : Store_lines.t) =
  let line ({ name; first } : Store_lines.number) =
    Printf.sprintf "%-32s # kept as %s\n"
      (Printf.sprintf "%s = %Ld" (Toml_table.spelled_key name) first)
      (Toml_table.shown (kept_under ~project:(project_of stated) name))
  in
  if stated.numbers = [] then ""
  else Printf.sprintf "\n%s\n%s" Store_lines.header (String.concat "" (List.map line stated.numbers))
