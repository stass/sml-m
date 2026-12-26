(* Taken_device: see taken_device.mli. *)

type t = {
  field : string;
  kind : Device_kind.t;
  process_class : string;
  process : Toml_table.t;
}

let each_with_earlier judge items =
  let judged earlier item =
    judge earlier item;
    item :: earlier
  in
  let (_ : _ list) = List.fold_left judged [] items in
  ()

let refuse_shared_field =
  each_with_earlier (fun earlier { field; process; process_class; _ } ->
      let has_field other = String.equal other.field field in
      Option.iter
        (fun other ->
          Toml_table.refuse process
            "the entries of the classes %s and %s both take a device %s: each \
             class needs an entry of its own, whose field has a name of its \
             own, so that each has a line of its own"
            other.process_class process_class field)
        (List.find_opt has_field earlier))

let of_classes classes ~kinds =
  let of_class (process_class, process, devices) =
    List.map
      (fun ({ field; kind } : Process_entry.device) ->
        { field; kind = Device_kind.named kinds kind; process_class; process })
      devices
  in
  let taken = List.concat_map of_class classes in
  refuse_shared_field taken;
  taken
