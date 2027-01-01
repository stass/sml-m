(* The structure of a project's sound files, as a build makes it: what a program sees of
   it, what the image holds, and what is refused.  Each project is a list of files over
   a stand-in for the library of sounds.  What a program reads of a sound is held to the
   evaluator by the differential test of apps. *)

let bell = Sound_project.every_level 1_000
let tune = Sound_project.every_level ~first:5_000 700
let two_files = [ ("bell.wav", bell); ("tune.wav", tune) ]
let two_lines = "bell = \"bell.wav\"\ntune = \"tune.wav\"\n"

let manifest_of text =
  match Manifest.read ~path:"p.toml" text with Ok manifest -> manifest | Error { Toml_table.text = text; _ } -> failwith text

(* The app of the program [text] with the project file [project], or why it is
   refused. *)
let app ?(kinds = Basis.kinds ()) ?shipped ?(files = two_files) ~project text =
  let manifest = manifest_of project in
  Result.bind (Sound_project.read ?shipped ~files manifest) (fun (libraries, sounds) ->
      match
        Driver.app ~sounds Driver.chosen ~kinds ~libraries ~manifest ~path:"p.sml" text
      with
      | Ok app -> Ok app
      | Error (Driver.Refused refused) -> Error (String.concat "\n" (Driver.texts refused))
      | Error (Internal text) -> failwith ("internal: " ^ text))

let built ?files ~project text =
  match app ?files ~project text with Ok app -> app | Error text -> Alcotest.failf "refused: %s" text

let refused ?kinds ?shipped ?files ~project what text reason =
  match app ?kinds ?shipped ?files ~project text with
  | Ok _ -> Alcotest.failf "%s: built" what
  | Error text -> Alcotest.(check string) what reason text

let image app =
  match Driver.image app with
  | Ok image -> image
  | Error _ -> Alcotest.fail "no image of an app that was built"

(* How often [part] stands in [text]. *)
let times ~part text =
  let length = String.length part in
  let rec from at count =
    if at + length > String.length text then count
    else from (at + 1) (if String.equal (String.sub text at length) part then count + 1 else count)
  in
  from 0 0

let names_bell = "fun main () = Log.line (Int.toString (Sound.length Sounds.bell))\n"
let names_none = "fun main () = Log.line (Int.toString (Sound.length (Sound.rest 5)))\n"
let with_two = Sound_project.project_file two_lines
let with_none = "libraries = [\"sound\"]\n"

let bytes_of app name =
  let of_name ({ sound; _ } : Driver.built_sound) = String.equal sound.name name in
  (List.find of_name (Driver.sounds app)).sound.bytes

let in_image app = List.map (fun ({ in_image; _ } : Driver.built_sound) -> in_image) (Driver.sounds app)

let what_the_image_holds () =
  let app = built ~project:with_two names_bell in
  let printed app =
    List.map (fun ({ sound; in_image } : Driver.built_sound) -> Sound_table.described sound ~in_image) (Driver.sounds app)
  in
  Alcotest.(check (list string)) "what the build prints"
    [ "bell: 0.1 seconds, 1000 bytes";
      "tune: 0.1 seconds, 700 bytes, not in the image: nothing that runs on the board reads it" ]
    (printed app);
  Alcotest.(check int) "the named sound once" 1 (times ~part:(bytes_of app "bell") (image app));
  Alcotest.(check int) "the other not at all" 0 (times ~part:(bytes_of app "tune") (image app));
  Alcotest.(check bool) "two builds are one" true
    (String.equal (image app) (image (built ~project:with_two names_bell)));
  Alcotest.(check bool) "and one with the named file alone" true
    (String.equal (image app)
       (image (built ~project:(Sound_project.project_file "bell = \"bell.wav\"\n") names_bell)))

(* A value that the build computes is in the image, and not what it was computed from. *)
let read_by_the_build_alone () =
  let app =
    built ~project:with_two
      "val n = Sound.length Sounds.bell\nfun main () = Log.line (Int.toString n)\n"
  in
  Alcotest.(check (list bool)) "neither is in the image" [ false; false ] (in_image app)

let what_is_not_named_costs_nothing () =
  let of_project project = image (built ~project names_none) in
  Alcotest.(check bool) "the image of a project without the table" true
    (String.equal (of_project with_none) (of_project with_two));
  ignore (built ~project:"[sounds]\n" "fun main () = ()\n")

let named_twice () =
  let text =
    "val all = [Sounds.bell, Sounds.bell, Sound.rest 3]\n\
     fun total sounds = List.foldl (fn (sound, sum) => Sound.length sound + sum) 0 sounds\n\
     fun main () = Log.line (Int.toString (total all + Sound.length Sounds.bell))\n"
  in
  let app = built ~project:with_two text in
  Alcotest.(check int) "its bytes are there once" 1 (times ~part:(bytes_of app "bell") (image app))

(* One sound of the most samples, which leaves the table room for a few more. *)
let the_largest () =
  let files =
    [ ("long.wav", Sound_project.every_level Sound_table.most_samples);
      ("rest.wav", Sound_project.every_level (Slot.greatest_capacity - Sound_table.most_samples)) ]
  in
  let project = Sound_project.project_file "long = \"long.wav\"\nrest = \"rest.wav\"\n" in
  let text =
    "fun main () = Log.line (Int.toString (Sound.length Sounds.long + Sound.length Sounds.rest))\n"
  in
  let app = built ~files ~project text in
  Alcotest.(check (list bool)) "both are in the image" [ true; true ] (in_image app);
  Alcotest.(check bool) "which holds all their bytes" true (String.length (image app) > Slot.greatest_capacity)

(* Any name that a value can have, also one of the Basis or of the library. *)
let names () =
  let project = Sound_project.project_file "map = \"bell.wav\"\nlength = \"bell.wav\"\n\"sound'\" = \"bell.wav\"\n" in
  let text =
    "fun main () = Log.line (Int.toString (List.foldl (fn (s, n) => Sound.length s + n) 0 [Sounds.map, \
     Sounds.length, Sounds.sound']))\n"
  in
  ignore (built ~project text)

let own_structure = "structure Sounds = struct val bell = 1 end\nfun main () = Log.line (Int.toString Sounds.bell)\n"
let line_to_write = "`doorbell = \"doorbell.wav\"` under [sounds]"

let library_of source = { Sound_project.library with source }

let refusals () =
  refused "a name that no line has" ~project:with_two
    "fun main () = Log.line (Int.toString (Sound.length Sounds.bel))\n"
    "p.sml:1:52: `Sounds` has no `bel`: did you mean `Sounds.bell`?";
  refused "no table" ~project:with_none names_bell
    ("p.sml:1:52: there is no structure `Sounds` here; the project file makes it of sound files, each named \
      by a line such as " ^ line_to_write);
  refused "a structure of the program's own" ~project:with_two own_structure
    "p.sml:1:1: the name Sounds is taken: [sounds] of the project file makes the structure that holds each \
     of its files; give this structure another name";
  ignore (built ~project:with_none own_structure);
  refused "the library is not named" ~project:("[sounds]\n" ^ two_lines) names_bell
    "p.toml:1:1: [sounds] needs the library sound, which plays its files: add the line libraries = \
     [\"sound\"] to p.toml, above every table";
  refused "nobody has the library" ~shipped:[] ~project:("[sounds]\n" ^ two_lines) names_bell
    "p.toml:1:1: [sounds] needs the library sound, which plays its files, and this smlmc does not have \
     it: take [sounds] and its lines out";
  refused "the library is named, and nobody has it" ~shipped:[] ~project:with_two names_bell
    "p.toml:1:1: libraries names sound, and there is no such library: the project has no file \
     sound/sound.sml, smlmc ships no library, and nothing is fetched";
  let no_recordings =
    "sound/sound.sml:1:1 (library of the project): [sounds] of the project file makes a value of the type \
     `Sound.sound` of each file, and this library has no type for it: write `type sound` in its signature \
     and `datatype sound = Recording of bytes` in its structure, with more cases if you like"
  in
  List.iter
    (fun (what, source) ->
      let files = ("sound/sound.sml", source) :: two_files in
      refused what ~shipped:[] ~files ~project:with_two "fun main () = ()\n" no_recordings)
    [ ("a library without the type", "structure Sound = struct fun length () = 1 end\n");
      ("a type that is no datatype", "structure Sound = struct type sound = bytes end\n");
      ("a type with a parameter", "structure Sound = struct datatype 'a sound = Recording of bytes | Of of 'a end\n");
      ("no such case", "structure Sound = struct datatype sound = Record of bytes end\n");
      ("a case of another type", "structure Sound = struct datatype sound = Recording of string end\n");
      ("a case of nothing", "structure Sound = struct datatype sound = Recording end\n") ];
  refused "the library that ships" ~shipped:Shipped_libraries.all ~project:with_two "fun main () = ()\n"
    "sound/sound.sml:1:1 (library shipped with smlmc): [sounds] of the project file is for recorded sound, and \
     this library plays effects alone: take [sounds] and its lines out, and make sounds with Sound.tone, \
     Sound.sweep and Sound.row";
  let sounds_too : Libraries.shipped =
    { name = "sounds"; source = "structure Sounds = struct val x = 1 end\n"; project_file = None }
  in
  refused "a library of the name" ~shipped:[ Sound_project.library; sounds_too ]
    ~project:("libraries = [\"sound\", \"sounds\"]\n[sounds]\n" ^ two_lines) names_none
    "sounds/sounds.sml:1:1 (library shipped with smlmc): the library sounds gives the structure `Sounds`, \
     and [sounds] of the project file makes one of that name: take the library out of the list, or give it \
     another name"

let a_kind_of_the_name () =
  let kind =
    "structure = \"Sounds\"\n[kind.device]\nends = [\"low\"]\ndefault_end = \"low\"\n\
     [kind.device.operations]\nlow = { form = \"call\", price = 0 }\n"
  in
  match Kinds.with_product [ ("sounds.toml", kind) ] with
  | Error text -> Alcotest.fail text
  | Ok kinds ->
    Alcotest.(check bool) "without the table" true (Result.is_ok (app ~kinds ~project:with_none names_none));
    refused "a kind of the name" ~kinds ~project:with_two names_none
      "the manifest:1:1: [sounds] of the project file makes a structure `Sounds`, and a kind of device that \
       this build was given has one of that name: give the kind's another name"

(* A type that nothing seals, or a signature seals twice, is made as well. *)
let other_libraries () =
  let made source =
    match
      app ~shipped:[ library_of source ] ~project:with_two
        "fun main () = Log.line (Int.toString (Sound.length Sounds.bell))\n"
    with
    | Ok app -> Alcotest.(check (list bool)) "in the image" [ true; false ] (in_image app)
    | Error text -> Alcotest.failf "refused: %s" text
  in
  let body = "datatype sound = Recording of bytes fun length (Recording b) = Bytes.length b" in
  let signature = "sig type sound val length : sound -> int end" in
  made (Printf.sprintf "structure Sound = struct %s end\n" body);
  made (Printf.sprintf "structure Sound : %s = struct %s end\n" signature body);
  made
    (Printf.sprintf "structure Inner :> %s = struct %s end\nstructure Sound :> %s = struct type sound = \
                     Inner.sound val length = Inner.length end\n" signature body signature)

(* The command, over the same files in a directory. *)
let the_command () =
  let in_project (path, text) = ("home/" ^ path, text) in
  let files =
    List.map in_project
      (("p.toml", with_two) :: ("p.sml", names_bell)
       :: ("sound/sound.sml", Sound_project.library.source) :: two_files)
  in
  let build files =
    let read ~path ~limit : Cli.input =
      match List.assoc_opt path files with
      | None -> Absent "No such file or directory"
      | Some text when String.length text > limit -> Too_large
      | Some text -> Contents text
    in
    Cli.run ~read ~shipped:[] [ "build"; "home/p.toml"; "home/p.sml"; "p.img" ]
  in
  let outcome = build files in
  Alcotest.(check string) "nothing is wrong" "" outcome.stderr;
  Alcotest.(check string) "what is printed"
    "bell: 0.1 seconds, 1000 bytes\n\
     tune: 0.1 seconds, 700 bytes, not in the image: nothing that runs on the board reads it\n"
    outcome.stdout;
  (match outcome.output with
  | Image { sources; _ } ->
    Alcotest.(check (list string)) "no output may be one of them"
      [ "home/p.toml"; "home/p.sml"; "home/sound/sound.sml"; "home/sound/sound.toml"; "home/bell.wav";
        "home/tune.wav" ]
      sources
  | Nothing | File _ | Files _ -> Alcotest.fail "no image to write");
  let outcome = build (List.remove_assoc "home/tune.wav" files) in
  Alcotest.(check int) "a build without a file it names" 1 outcome.status;
  Alcotest.(check string) "says which"
    "smlmc build: home/p.toml:4:1: [sounds] tune: the file tune.wav is not there: a path begins at the \
     directory of the project file\n"
    outcome.stderr

let () =
  Alcotest.run "sounds"
    [ ( "sounds",
        [ Alcotest.test_case "the image" `Quick what_the_image_holds;
          Alcotest.test_case "read by the build alone" `Quick read_by_the_build_alone;
          Alcotest.test_case "a table that nothing names" `Quick what_is_not_named_costs_nothing;
          Alcotest.test_case "named twice" `Quick named_twice;
          Alcotest.test_case "the largest table" `Quick the_largest;
          Alcotest.test_case "the command" `Quick the_command;
          Alcotest.test_case "names" `Quick names;
          Alcotest.test_case "refusals" `Quick refusals;
          Alcotest.test_case "a kind of the name" `Quick a_kind_of_the_name;
          Alcotest.test_case "other libraries" `Quick other_libraries ] ) ]
