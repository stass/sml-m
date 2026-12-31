(* Page_compiler: see page_compiler.mli.  What it computes is Cli's. *)

open Js_of_ocaml

let files (output : Cli.output) =
  match output with
  | Nothing -> []
  | File file -> [ file ]
  | Image { sources = _; libraries = _; image; kinds; beside } -> (image :: Option.to_list kinds) @ beside
  | Files { sources = _; files } -> files

let text value = Js.Unsafe.inject (Js.string value)

let file ({ role; path; contents } : Cli.file) =
  let bytes = Typed_array.Bytes.to_uint8Array (Bytes.of_string contents) in
  Js.Unsafe.obj
    [| ("role", text (Cli.role_word role)); ("path", text path); ("contents", Js.Unsafe.inject bytes) |]

let libraries (output : Cli.output) =
  match output with Image { libraries; _ } -> libraries | Nothing | File _ | Files _ -> []

let list make values = Js.Unsafe.inject (Js.array (Array.of_list (List.map make values)))

(* A place that goes on past its line's end ends there. *)
let place ({ file; start; stop } : Span.t) =
  let last = if stop.line > start.line then 0 else max start.column (stop.column - 1) in
  Js.Unsafe.obj
    [| ("path", text (Source_text.escaped_path file)); ("line", Js.Unsafe.inject start.line);
       ("from", Js.Unsafe.inject start.column); ("to", Js.Unsafe.inject last) |]

let answer ({ status; stdout; stderr; places; output } : Cli.outcome) =
  Js.Unsafe.obj
    [| ("status", Js.Unsafe.inject status); ("stdout", text stdout); ("stderr", text stderr);
       ("places", list place places); ("libraries", list text (libraries output));
       ("files", list file (files output)) |]

let smlmc words read =
  let read ~path ~limit : Cli.input =
    match Js.Opt.to_option (Js.Unsafe.fun_call read [| text path |]) with
    | None -> Absent "No such file or directory"
    | Some bytes ->
      let contents = Typed_array.String.of_uint8Array bytes in
      if String.length contents > limit then Too_large else Contents contents
  in
  let words = List.map Js.to_string (Array.to_list (Js.to_array words)) in
  answer (Cli.run ~read ~shipped:Shipped_libraries.all words)

let () =
  Js.export "smlmc" (Js.wrap_callback smlmc);
  Js.export "smlmcTooDeep" (answer Cli.too_deep)
