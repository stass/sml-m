(* Taken_line: see taken_line.mli. *)

type 'a t = { table : Toml_table.t; name : string; kind : string; stated : 'a }

let refuse_untaken { table; name; kind; _ } ~others =
  let has_name ({ field; _ } : Taken_device.t) = String.equal field name in
  match List.find_opt has_name others with
  | Some other ->
    Toml_table.refuse_key table name
      ": the entry of the class %s takes %s as a %s, and the line makes it a %s: write another name for \
       one of the two"
      other.process_class (Toml_table.shown name) other.kind.name kind
  | None ->
    Toml_table.refuse_key table name ": no entry of the program takes a %s of this name: %s" kind
      (if Initial.bindable name then
         Printf.sprintf "remove the line, or add %s : %s to the record of devices that an entry takes"
           name kind
       else "remove the line, or write it under a name that a field of a program can have")

let is_of ({ field; kind = taken; _ } : Taken_device.t) { name; kind; _ } =
  String.equal field name && String.equal taken.name kind

let matched lines ~taken ~others ~unstated =
  List.iter
    (fun line ->
      if not (List.exists (fun device -> is_of device line) taken) then
        refuse_untaken line ~others:(taken @ others))
    lines;
  List.map
    (fun device ->
      ( device,
        match List.find_opt (is_of device) lines with
        | Some line -> line
        | None -> unstated device ))
    taken

let refuse_unstated top ({ field; kind; process_class; process } : Taken_device.t) ~table ~header ~line =
  match table with
  | Some table ->
    Toml_table.refuse table "has no line for %s, which the entry of the class %s takes as a %s: add %s"
      field process_class kind.name line
  | None ->
    Toml_table.refuse process
      "the entry of the class %s takes %s, a %s, and no line of the project file states it: %s"
      process_class field kind.name
      (Toml_table.adding (Toml_table.absent top ~header) line)

let line_of_field lines field =
  Option.bind
    (List.find_opt (fun { name; _ } -> String.equal name field) lines)
    (fun { table; _ } -> Toml_table.line_of_key table field)

let request (kind : Device_kind.t) ~entry value_of : Container.request =
  { device = entry;
    values =
      List.map
        (fun ({ parameter; _ } : Device_kind.parameter) -> value_of parameter)
        kind.parameters;
    end_policy = Option.get (Device_kind.end_number kind kind.default_end) }
