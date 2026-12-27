(* Shipped_libraries: see the interface.  A library is each source among the files,
   with the project file of its name where there is one. *)

let library_of (path, source) : Libraries.shipped option =
  if String.equal (Filename.extension path) ".sml" then
    let stem = Filename.remove_extension path in
    Some
      { name = Filename.basename stem; source;
        project_file = List.assoc_opt (stem ^ ".toml") Shipped_text.files }
  else None

let all = List.filter_map library_of Shipped_text.files
