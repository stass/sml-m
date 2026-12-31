(* Libraries: see the interface.  [read] walks from the program's list through the
   list of each library, so that a library stands after those that it names: the
   order in which they are elaborated and evaluated. *)

type shipped = { name : string; source : string; project_file : string option }
type file = Contents of string | Absent | Refused of string
type reader = path:string -> limit:int -> file

type library = {
  name : string;
  place : Source_text.library_place;
  source : string;
  names : Library_names.t;
}

type t = {
  named : Library_names.t;  (* by the program *)
  loaded : library list;  (* each once, after those that it names *)
  is_there : string -> bool;  (* whether one of the two places has a library *)
}

(* A library's file is a path of the project and, whatever its place, what the build
   calls the file. *)
let source_file name = name ^ "/" ^ name ^ ".sml"
let project_file name = name ^ "/" ^ name ^ ".toml"

exception Stopped of Toml_table.refused

let is_shipped shipped name =
  List.exists (fun (library : shipped) -> String.equal library.name name) shipped

let none shipped =
  { named = Library_names.none ~file:"a project file"; loaded = []; is_there = is_shipped shipped }

let names_of name = function
  | None -> Library_names.none ~file:(project_file name)
  | Some text -> (
    match Library_names.of_library name ~path:(project_file name) text with
    | Ok names -> names
    | Error reason -> raise (Stopped reason))

let read_file (reader : reader) ~path ~limit =
  match reader ~path ~limit with
  | Contents text -> Some text
  | Absent -> None
  | Refused reason -> raise (Stopped { text = Printf.sprintf "cannot read %s: %s" path reason; place = None })

(* The library [name] whole from one place, or [None] where neither has it. *)
let found reader ~shipped name =
  match read_file reader ~path:(source_file name) ~limit:Parse.max_source_bytes with
  | Some source ->
    let own = read_file reader ~path:(project_file name) ~limit:Toml_table.max_bytes in
    Some { name; place = Project; source; names = names_of name own }
  | None ->
    List.find_opt (fun (library : shipped) -> String.equal library.name name) shipped
    |> Option.map (fun ({ source; project_file; _ } : shipped) ->
           { name; place = Shipped; source; names = names_of name project_file })

let nowhere ~shipped name =
  let ships =
    match shipped with
    | [] -> "smlmc ships no library"
    | _ :: _ ->
      "smlmc ships " ^ Toml_table.listed (List.map (fun (library : shipped) -> library.name) shipped)
  in
  Printf.sprintf
    " names %s, and there is no such library: the project has no file %s, %s, and nothing is fetched"
    name (source_file name) ships

let read reader ~shipped named =
  let refuse names text = raise (Stopped (Library_names.refusal names text)) in
  (* [chain] is the libraries that led here, the nearest first, none of them loaded. *)
  let rec with_named chain loaded names =
    List.fold_left
      (fun loaded name ->
        if List.exists (fun (library : library) -> String.equal library.name name) loaded then loaded
        else if List.mem name chain then
          refuse names
            (Printf.sprintf " names %s, which leads back to itself: %s" name
               (String.concat " names " (List.rev (name :: chain))))
        else if List.length chain + List.length loaded >= Library.most_libraries then
          refuse names
            (Printf.sprintf " names %s, one library more than the %d that a build may have" name
               Library.most_libraries)
        else
          match found reader ~shipped name with
          | None -> refuse names (nowhere ~shipped name)
          | Some library -> library :: with_named (name :: chain) loaded library.names)
      loaded (Library_names.names names)
  in
  let is_there name =
    is_shipped shipped name
    || match reader ~path:(source_file name) ~limit:0 with
       | Contents _ | Refused _ -> true
       | Absent -> false
  in
  match with_named [] [] named with
  | loaded -> Ok { named; loaded = List.rev loaded; is_there }
  | exception Stopped reason -> Error reason

let names_library t name = List.mem name (Library_names.names t.named)
let is_of t names = List.equal String.equal (Library_names.names t.named) (Library_names.names names)
let path_of library = Source_text.owned_path (Library library.place) (source_file library.name)

let source_of t file =
  List.find_opt (fun library -> Source_text.equal_path (path_of library) file) t.loaded
  |> Option.map (fun (library : library) -> library.source)

let structures names = List.map Library_names.structure (Library_names.names names)

let declarations t =
  let rec parsed made = function
    | [] -> Ok { Infer.libraries = List.rev made; named = structures t.named }
    | library :: rest -> (
      let file = path_of library in
      match Parse.source ~file library.source with
      | Error error -> Error error
      | Ok items ->
        let made_of : Infer.library =
          { library = library.name; structure = Library_names.structure library.name;
            named = structures library.names; file; items }
        in
        parsed (made_of :: made) rest)
  in
  parsed [] t.loaded

(* How a file with the list [names] adds the library [name], where one of the two
   places has it and the list does not. *)
let adding_to names t name =
  if t.is_there name && not (List.mem name (Library_names.names names)) then
    Some (Library_names.adding names name)
  else None

let adding t = adding_to t.named t

let line_in t names structure =
  let line name =
    Option.map (Printf.sprintf "%s is the structure of the library %s: %s" structure name)
      (adding_to names t name)
  in
  Option.bind (Library_names.of_structure structure) line

let line_for_program t structure = line_in t t.named structure

(* The loaded library [name] and those that name it, themselves or through others:
   each stands after those that it names, so one walk finds them. *)
let leading_to t name =
  let add leading (library : library) =
    let names_one = List.exists (fun named -> List.mem named leading) in
    if names_one (Library_names.names library.names) then library.name :: leading else leading
  in
  List.fold_left add [ name ] t.loaded

let line_for t file structure =
  let is_its library = Source_text.equal_path (path_of library) file in
  match (Source_text.owner file, List.find_opt is_its t.loaded) with
  | Program, _ -> line_for_program t structure
  | (Basis | Library _), None | Basis, Some _ -> None
  | Library _, Some { name; _ } when String.equal structure (Library_names.structure name) ->
    Some
      (Printf.sprintf "a structure is not seen inside its own body: write the names of %s without it"
         structure)
  | Library _, Some { name; names; _ } ->
    let leads_back other = List.mem other (leading_to t name) in
    if Option.fold ~none:false ~some:leads_back (Library_names.of_structure structure) then None
    else line_in t names structure

let project_files t =
  List.concat_map
    (fun library ->
      match library.place with
      | Project -> [ source_file library.name; project_file library.name ]
      | Shipped -> [])
    t.loaded

let listing t =
  let place library =
    match library.place with
    | Project -> Printf.sprintf "# %s is the project's own, %s\n" library.name (source_file library.name)
    | Shipped -> Printf.sprintf "# %s ships with smlmc\n" library.name
  in
  match Library_names.line t.named with
  | None -> ""
  | Some line -> line ^ "\n" ^ String.concat "" (List.map place t.loaded)
