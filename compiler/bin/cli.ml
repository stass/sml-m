(* Cli: what an smlmc argument list asks for, and smlmc's answer.

   Input: the arguments after the program name, and [read], the one way to
   read a file, which Smlmc supplies.  Output: an [outcome]: the file to
   write if any, the text for standard output and standard error, and the
   exit status, which Smlmc applies in that order.  Cli does no I/O of its
   own, so the answer is tested without running the binary or touching a
   file.

   [commands] lists every subcommand the compiler is to have.  build,
   kinds, asm and dis are implemented; each other command names the plan item that
   provides it and answers "not implemented yet" with a nonzero status, so
   no caller mistakes a stub for success.  An unknown or missing command,
   or the wrong count of arguments, gets the usage text.  No argument and
   no byte of an input is echoed as it is: none is text smlmc vouches for.
   A diagnostic names the path of a source or of a declaration of kinds
   escaped, as it shows a name of theirs.

   Exit statuses: 0 done; 1 the input is refused; 2 the request cannot be
   carried out as asked; 3 an internal error, a defect of the compiler.

   Entry point: [run], at the end.  Caller: Smlmc. *)

type input =
  | Contents of string
  | Too_large
  | Unreadable of string
  | Absent of string

type role = Image | Code | Listing | Places | Kinds_table | Generated of string

let role_word = function
  | Kinds_table -> "the verifier's table of kinds"
  | Image -> "IMAGE"
  | Code -> "CODE"
  | Listing -> "LISTING"
  | Places -> "PLACES"
  | Generated name -> name

type file = { role : role; path : string; contents : string }

type output =
  | Nothing
  | File of file
  | Image of {
      sources : string list;
      libraries : string list;
      image : file;
      kinds : file option;
      beside : file list;
    }
  | Files of { sources : string list; files : file list }

type outcome = {
  status : int;
  stdout : string;
  stderr : string;
  places : Span.t list;
  output : output;
}

type action =
  | Build
  | Kinds
  | Assemble
  | Disassemble
  | Provided_by of string

type command = { name : string; summary : string; action : action }

let commands =
  [ { name = "build";
      summary = "compile a program into an image";
      action = Build };
    { name = "kinds";
      summary = "write the C of a firmware's kinds of device";
      action = Kinds };
    { name = "asm";
      summary = "assemble instruction text into a code section";
      action = Assemble };
    { name = "dis";
      summary = "print a code section as instruction text";
      action = Disassemble };
    { name = "plan";
      summary = "print the planning report of a firmware build";
      action = Provided_by "M9d.6" } ]

(* The status of a request smlmc cannot carry out as asked: an unknown or
   missing command, one not implemented yet, or the wrong arguments. *)
let refused_status = 2

(* The status of a request carried out whose input smlmc refuses: a file
   it cannot read, text that does not assemble, code that does not
   decode. *)
let input_refused_status = 1

(* The status of a defect of the compiler: a check of its own output
   failed. *)
let internal_status = 3

let usage =
  let line command =
    Printf.sprintf "  %-6s %s\n" command.name command.summary
  in
  "usage: smlmc COMMAND [ARGUMENT...]\ncommands:\n"
  ^ String.concat "" (List.map line commands)

let answer ~status ~stdout ~stderr =
  { status; stdout; stderr; places = []; output = Nothing }

let refuse message = answer ~status:refused_status ~stdout:"" ~stderr:message

(* What was refused, on lines after the command's name. *)
let input_refused command message =
  answer ~status:input_refused_status ~stdout:""
    ~stderr:(Printf.sprintf "smlmc %s: %s\n" command message)

(* The same of a file of TOML, at its place there. *)
let toml_refused command ({ text; place } : Toml_table.refused) =
  { (input_refused command text) with places = Option.to_list place }

let not_implemented command item =
  refuse
    (Printf.sprintf
       "smlmc %s: not implemented yet: provided by plan item %s\n"
       command.name
       item)

let assembled ~code text =
  match Asm.assemble text with
  | Error error -> input_refused "asm" (Asm.describe error)
  | Ok bytes ->
    { (answer ~status:0 ~stdout:"" ~stderr:"") with
      output = File { role = Code; path = code; contents = bytes } }

let assemble_file ~read ~source ~code =
  match read ~path:source ~limit:Asm.max_source_bytes with
  | Contents text -> assembled ~code text
  | Too_large ->
    input_refused
      "asm"
      (Printf.sprintf
         "the source is larger than %d bytes"
         Asm.max_source_bytes)
  | Unreadable reason | Absent reason ->
    input_refused "asm" ("cannot read the source: " ^ reason)

let assemble ~read arguments =
  match arguments with
  | [ source; code ] -> assemble_file ~read ~source ~code
  | _ -> refuse "usage: smlmc asm SOURCE CODE\n"

let disassembled bytes =
  match Dis.disassemble bytes with
  | Error refusal -> input_refused "dis" (Dis.describe refusal)
  | Ok text -> answer ~status:0 ~stdout:text ~stderr:""

let disassemble_file ~read ~code =
  match read ~path:code ~limit:Image.max_code_bytes with
  | Contents bytes -> disassembled bytes
  | Too_large -> input_refused "dis" (Dis.describe Code_section_size)
  | Unreadable reason | Absent reason -> input_refused "dis" ("cannot read the code: " ^ reason)

let disassemble ~read arguments =
  match arguments with
  | [ code ] -> disassemble_file ~read ~code
  | _ -> refuse "usage: smlmc dis CODE\n"

let internal command message =
  answer
    ~status:internal_status
    ~stdout:""
    ~stderr:(Printf.sprintf "smlmc %s: internal error: %s\n" command message)

(* The diagnostics of one build whose lines of the source are shown: each reads the
   source again, and a build may have thousands. *)
let most_excerpts = 20

(* What the driver refused, each diagnostic on one line, which editors read, and
   after it the lines that [excerpt] makes of its place. *)
let driver_refused ~excerpt (refusal : Driver.refusal) =
  match refusal with
  | Refused refused ->
    let shown index ({ text; place } : Driver.refused) =
      let place = if index < most_excerpts then place else None in
      Printf.sprintf "smlmc build: %s\n%s" text (Option.fold ~none:"" ~some:excerpt place)
    in
    { (answer ~status:input_refused_status ~stdout:""
         ~stderr:(String.concat "" (List.mapi shown refused))) with
      places = List.filter_map (fun ({ place; _ } : Driver.refused) -> place) refused }
  | Internal message -> internal "build" message

(* The stages after the program is accepted refuse it as a whole, at no place. *)
let no_excerpt (_ : Span.t) = ""

(* The table of the kinds that an image needs, for the verifier, or none. *)
let kinds_table ~kinds ~image compiled =
  match Driver.device_kinds ~kinds compiled with
  | [] -> None
  | needed ->
    Some
      { role = Kinds_table; path = image ^ ".kinds"; contents = Kinds_c.verifier_table needed }

let image ~sources ~libraries ~kinds ~debug ~image ~beside compiled =
  match Driver.image ~debug compiled with
  | Ok contents ->
    let warnings =
      List.map (Printf.sprintf "smlmc build: warning: %s\n") (Driver.warnings compiled)
    in
    let sounds =
      List.map
        (fun ({ sound; in_image } : Driver.built_sound) -> Sound_table.described sound ~in_image ^ "\n")
        (Driver.sounds compiled)
    in
    { (answer ~status:0 ~stdout:(String.concat "" sounds) ~stderr:(String.concat "" warnings)) with
      output =
        Image { sources; libraries; image = { role = Image; path = image; contents };
          kinds = kinds_table ~kinds ~image compiled; beside }
    }
  | Error refusal -> driver_refused ~excerpt:no_excerpt refusal

(* The image, once each of the files [asked] for beside it is made. *)
let rec with_beside ~sources ~libraries ~kinds ~debug ~image:path ~made asked compiled =
  match asked with
  | [] -> image ~sources ~libraries ~kinds ~debug ~image:path ~beside:(List.rev made) compiled
  | (role, file) :: asked -> (
    let text =
      if role = Places then Ok (Driver.places ~kinds compiled) else Driver.listing compiled
    in
    match text with
    | Ok contents ->
      let made = { role; path = file; contents } :: made in
      with_beside ~sources ~libraries ~kinds ~debug ~image:path ~made asked compiled
    | Error refusal -> driver_refused ~excerpt:no_excerpt refusal)

let compiled ~excerpt ~sources ~libraries ~kinds ~debug ~image ~beside program =
  match program with
  | Ok compiled -> with_beside ~sources ~libraries ~kinds ~debug ~image ~made:[] beside compiled
  | Error refusal -> driver_refused ~excerpt refusal

(* The bytes of one input of [command], as [word] calls it, and what [next]
   makes of them. *)
let input command ~read ~word ~path ~limit next =
  match read ~path ~limit with
  | Contents text -> next text
  | Too_large ->
    input_refused command (Printf.sprintf "%s is larger than %d bytes" word limit)
  | Unreadable reason | Absent reason ->
    input_refused command (Printf.sprintf "cannot read %s: %s" word reason)

(* What a build reads besides its source: the paths of the declarations of a
   product's kinds, and of the manifest, if any. *)
type build = {
  kinds : string list;
  manifest : string option;
  source : string;
  image : string;
  beside : (role * string) list;  (* a listing or places, each once at most *)
  debug : bool;  (* the image keeps the places of its instructions *)
}

let inputs { kinds; manifest; source; _ } = kinds @ Option.to_list manifest @ [ source ]

(* The structures of the release's kinds and of those that a product's files
   [kinds] declare, all judged before anything is made of one. *)
let with_kinds_judged command ~read kinds next =
  let rec texts read_so_far = function
    | [] -> (
      match Kinds.with_product (List.rev read_so_far) with
      | Ok kinds -> next kinds
      | Error reason -> input_refused command reason)
    | path :: paths ->
      input command ~read
        ~word:(Source_text.escaped_path (Source_text.path path))
        ~path ~limit:Toml_table.max_bytes
        (fun text -> texts ((path, text) :: read_so_far) paths)
  in
  texts [] kinds

let with_manifest ~read { manifest; _ } next =
  match manifest with
  | None -> next Manifest.none
  | Some path ->
    input "build" ~read ~word:"the manifest" ~path
      ~limit:Toml_table.max_bytes (fun text ->
        match Manifest.read ~path text with
        | Error refused -> toml_refused "build" refused
        | Ok manifest -> next manifest)

(* The libraries that the manifest names, its sounds, and the files of both in the
   project, which is the directory of the manifest. *)
let with_project_files ~read ~shipped { manifest = path; _ } (manifest : Manifest.t) next =
  match path with
  | None -> next (Libraries.none shipped) [] []
  | Some path -> (
    let in_project file = Filename.concat (Filename.dirname path) file in
    let reader ~path ~limit : Libraries.file =
      match read ~path:(in_project path) ~limit with
      | Contents text -> Contents text
      | Absent _ -> Absent
      | Too_large -> Refused (Printf.sprintf "it is larger than %d bytes" limit)
      | Unreadable reason -> Refused reason
    in
    match Libraries.read reader ~shipped manifest.libraries with
    | Error refused -> toml_refused "build" refused
    | Ok libraries -> (
      match Sound_table.converted ~libraries reader manifest.sounds with
      | Error refused -> toml_refused "build" refused
      | Ok sounds ->
        let files = Libraries.project_files libraries @ Sound_table.files manifest.sounds in
        next libraries sounds (List.map in_project files)))

(* The line that a place of the program or of a library is on, marked; of a place in
   the Basis nothing, whose lines no program changes. *)
let excerpt_of ~path ~text libraries (place : Span.t) =
  let source =
    if Source_text.equal_path place.file (Source_text.path path) then Some text
    else Libraries.source_of libraries place.file
  in
  Option.fold ~none:"" ~some:(fun text -> Excerpt.lines ~text place) source

let build_files ~read ~shipped ({ source; image; beside; debug; _ } as build) =
  with_kinds_judged "build" ~read build.kinds (fun kinds ->
      with_manifest ~read build (fun manifest ->
          with_project_files ~read ~shipped build manifest (fun libraries sounds files ->
              input "build" ~read ~word:"the source" ~path:source
                ~limit:Parse.max_source_bytes (fun text ->
                  let excerpt = excerpt_of ~path:source ~text libraries in
                  compiled ~excerpt ~sources:(inputs build @ files)
                    ~libraries:(Library_names.names manifest.libraries) ~kinds ~debug ~image ~beside
                    (Driver.app ~sounds Driver.chosen ~kinds ~libraries ~manifest ~path:source text)))))

let too_many_kinds command =
  refuse
    (Printf.sprintf "smlmc %s: more than %d files of kinds\n" command
       Kinds.max_files)

let outputs_overlap =
  refuse
    "smlmc build: two of KINDS, MANIFEST, SOURCE, IMAGE, LISTING, PLACES and the files of \
     libraries and sounds name the same file, or one names another's .partial file\n"

(* The words of a build: its options anywhere, [--listing LISTING] and
   [--places PLACES] at most once each, [--kinds KINDS] for each file of a
   product's kinds and [--debug], which may repeat, and the other words in their
   order; [None] when one of the first two repeats, an option has no path, or
   another word starts with [--]. *)
let rec build_words ~beside ~kinds ~debug others words =
  let asked role path words =
    if List.mem_assoc role beside then None
    else build_words ~beside:((role, path) :: beside) ~kinds ~debug others words
  in
  match words with
  | [] -> Some (List.rev beside, List.rev kinds, debug, List.rev others)
  | "--listing" :: path :: words -> asked Listing path words
  | "--places" :: path :: words -> asked Places path words
  | "--kinds" :: path :: words -> build_words ~beside ~kinds:(path :: kinds) ~debug others words
  | "--debug" :: words -> build_words ~beside ~kinds ~debug:true others words
  | word :: _ when String.starts_with ~prefix:"--" word -> None
  | word :: words -> build_words ~beside ~kinds ~debug (word :: others) words

let build_asked arguments =
  match build_words ~beside:[] ~kinds:[] ~debug:false [] arguments with
  | Some (beside, kinds, debug, [ source; image ]) ->
    Some { kinds; manifest = None; source; image; beside; debug }
  | Some (beside, kinds, debug, [ manifest; source; image ]) ->
    Some { kinds; manifest = Some manifest; source; image; beside; debug }
  | Some _ | None -> None

let rec spelled_twice = function
  | [] -> false
  | path :: paths -> List.exists (String.equal path) paths || spelled_twice paths

(* Two of the files spelled alike are one file: an output written twice,
   or the source written over.  Smlmc finds the ones spelled differently,
   and an output that is another's or the source's partial file. *)
let build ~read ~shipped arguments =
  match build_asked arguments with
  | None ->
    refuse
      "usage: smlmc build [--kinds KINDS]... [--listing LISTING] [--places PLACES] \
       [--debug] [MANIFEST] SOURCE IMAGE\n"
  | Some { kinds; _ } when List.length kinds > Kinds.max_files ->
    too_many_kinds "build"
  | Some build ->
    let outputs = build.image :: List.map snd build.beside in
    if spelled_twice (inputs build @ outputs) then outputs_overlap
    else build_files ~read ~shipped build

let generated_overlap =
  refuse
    "smlmc kinds: a file to write in DIRECTORY, or its .partial file, is one of \
     KINDS\n"

let kinds_files ~read ~kinds ~directory =
  with_kinds_judged "kinds" ~read kinds (fun structures ->
      let file { Kinds_c.name; contents } =
        { role = Generated name; path = Filename.concat directory name; contents }
      in
      { (answer ~status:0 ~stdout:"" ~stderr:"") with
        output =
          Files { sources = kinds; files = List.map file (Kinds_c.files structures) }
      })

let kinds ~read arguments =
  match build_words ~beside:[] ~kinds:[] ~debug:false [] arguments with
  | Some ([], kinds, false, [ _ ]) when List.length kinds > Kinds.max_files ->
    too_many_kinds "kinds"
  | Some ([], kinds, false, [ directory ]) -> kinds_files ~read ~kinds ~directory
  | Some _ | None -> refuse "usage: smlmc kinds [--kinds KINDS]... DIRECTORY\n"

let verifier_refused refusal =
  internal "build" ("the verifier refused the image: " ^ refusal)

let no_verdict reason = refuse ("smlmc build: " ^ reason ^ "\n")

let too_deep =
  refuse
    "smlmc: the program is nested or chained more deeply than smlmc can follow here, so nothing is \
     written: break it into smaller functions\n"

(* Nothing in a program that a board can hold needs such a number, but a size that a
   program states may. *)
let too_wide =
  refuse
    "smlmc: a number of this build has more than the 31 bits that smlmc computes with, so nothing \
     is written: look for a very great size or count in the program, and if it has none, this is \
     a defect of smlmc\n"

let find_command word =
  List.find_opt (fun command -> String.equal command.name word) commands

let answer_command ~read ~shipped word arguments =
  match find_command word with
  | None -> refuse ("smlmc: unknown command\n" ^ usage)
  | Some ({ action = Provided_by item; _ } as command) ->
    not_implemented command item
  | Some { action = Build; _ } -> build ~read ~shipped arguments
  | Some { action = Kinds; _ } -> kinds ~read arguments
  | Some { action = Assemble; _ } -> assemble ~read arguments
  | Some { action = Disassemble; _ } -> disassemble ~read arguments

let run ~read ~shipped args =
  match args with
  | [] -> refuse ("smlmc: missing command\n" ^ usage)
  | word :: arguments -> (
    match answer_command ~read ~shipped word arguments with
    | outcome -> outcome
    | exception Int_too_wide -> too_wide
    | exception Stack_overflow -> too_deep)
