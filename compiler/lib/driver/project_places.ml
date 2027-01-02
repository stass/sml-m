(* Project_places: see project_places.mli. *)

let number = Option.value ~default:0

(* A string of bytes can hold a space or a line's end, so its bytes are digits. *)
let stated_value (parameter : Device_kind.parameter) (asked : Container.value) =
  Printf.sprintf " %s=%s" parameter.parameter
    (match asked with
     | Number number -> Int64.to_string number
     | Text bytes when Device_kind.is_string parameter -> Bluetooth_identifier.digits_of bytes
     | Text pad -> pad)

let need ~line_of ~kind_of (need : Container.need) =
  let kind : Device_kind.t = kind_of need in
  let asked, values =
    match need.request with
    | None -> ("-", [])
    | Some { device; values; _ } -> (device, List.map2 stated_value kind.parameters values)
  in
  Printf.sprintf "need %d %s %s %s%s\n" (number (line_of need)) kind.name need.name asked
    (String.concat "" values)

let process_class ~shared_heap (stated : Manifest.process_class) (built : Container.process_class) =
  let size key bytes =
    Printf.sprintf "size %d %Ld %s\n" (number (Toml_table.line_of_key stated.table key)) bytes key
  in
  String.concat ""
    [ Printf.sprintf "class %d %d %s\n" (number (Toml_table.line stated.table)) built.slots
        stated.name;
      size "stack_bytes" built.stack_bytes;
      size "heap_space_bytes" (Shared_heap.most shared_heap built);
      size "scratch_bytes" built.scratch_bytes;
      (if built.mailbox_bytes > 0L then size "mailbox_bytes" built.mailbox_bytes else "") ]

let text (manifest : Manifest.t) ~kind_of ~settings ~shared_heap classes =
  let of_field ({ name; _ } : Container.need) =
    match Device_table.line manifest.devices name with
    | Some _ as line -> line
    | None ->
      (match Bluetooth_needs.line_of_field manifest.bluetooth name with
       | Some _ as line -> line
       | None -> Store_needs.line_of_field manifest.store name)
  in
  let of_setting (_ : Container.need) = Bluetooth_needs.line_of_settings manifest.bluetooth in
  let needs = List.concat_map (fun (built : Container.process_class) -> built.needs) classes in
  String.concat "" (List.map (need ~line_of:of_field ~kind_of) needs)
  ^ String.concat "" (List.map (need ~line_of:of_setting ~kind_of) settings)
  ^ String.concat "" (List.map2 (process_class ~shared_heap) manifest.classes classes)
