(* Project_places: see project_places.mli. *)

let number = Option.value ~default:0

let need ~line_of ~name_of (need : Container.need) =
  let line = number (line_of need) in
  let asked = Option.fold ~none:"-" ~some:(fun (r : Container.request) -> r.device) need.request in
  Printf.sprintf "need %d %s %s %s\n" line (name_of need) need.name asked

let process_class ~shared_heap (stated : Manifest.process_class) (built : Container.process_class) =
  let size key bytes =
    Printf.sprintf "size %d %d %s\n" (number (Toml_table.line_of_key stated.table key)) bytes key
  in
  String.concat ""
    [ Printf.sprintf "class %d %d %s\n" (number (Toml_table.line stated.table)) built.slots
        stated.name;
      size "stack_bytes" built.stack_bytes;
      size "heap_space_bytes" (Shared_heap.most shared_heap built);
      size "scratch_bytes" built.scratch_bytes;
      (if built.mailbox_bytes > 0 then size "mailbox_bytes" built.mailbox_bytes else "") ]

let text (manifest : Manifest.t) ~name_of ~settings ~shared_heap classes =
  let of_field ({ name; _ } : Container.need) =
    match Device_table.line manifest.devices name with
    | Some _ as line -> line
    | None -> Bluetooth_needs.line_of_field manifest.bluetooth name
  in
  let of_setting (_ : Container.need) = Bluetooth_needs.line_of_settings manifest.bluetooth in
  let needs = List.concat_map (fun (built : Container.process_class) -> built.needs) classes in
  String.concat "" (List.map (need ~line_of:of_field ~name_of) needs)
  ^ String.concat "" (List.map (need ~line_of:of_setting ~name_of) settings)
  ^ String.concat "" (List.map2 (process_class ~shared_heap) manifest.classes classes)
