(* The libraries that a project file names: where each is found, what a source sees
   of it, what a build refuses, and that the image follows from the sources alone.
   Each project is a list of files. *)

let shipped name source : Libraries.shipped = { name; source; project_file = None }
let one = shipped "one" "structure One = struct fun value () = List.length [1, 2] end\n"

let failing = function
  | Ok made -> made
  | Error (Driver.Refused refused) -> failwith (String.concat "\n" (Driver.texts refused))
  | Error (Internal text) -> failwith ("internal: " ^ text)

(* The app of the project [files], whose project file is p.toml and whose program is
   at [path], or the text of its refusal. *)
let app ?(path = "p.sml") ?(shipped = [ one ]) files =
  let manifest = App_fixture.manifest_at "p.toml" (List.assoc "p.toml" files) in
  match App_fixture.libraries_of ~files ~shipped manifest with
  | Error reason -> Error reason
  | Ok libraries -> (
    match
      Driver.app Driver.chosen ~kinds:(Basis.kinds ()) ~libraries ~manifest ~path
        (List.assoc path files)
    with
    | Ok app -> Ok app
    | Error (Driver.Refused refused) -> Error (String.concat "\n" (Driver.texts refused))
    | Error (Internal text) -> failwith ("internal: " ^ text))

let project ?(libraries = {|["a"]|}) ?(program = "fun main () = A.x\n") files =
  ("p.toml", "libraries = " ^ libraries ^ "\n") :: ("p.sml", program) :: files

let library ?names name source =
  let file extension = name ^ "/" ^ name ^ extension in
  (file ".sml", source)
  :: Option.fold ~none:[] ~some:(fun names -> [ (file ".toml", "libraries = " ^ names ^ "\n") ]) names

let refused ?path ?shipped name files reason =
  match app ?path ?shipped files with
  | Ok _ -> Alcotest.failf "%s: built" name
  | Error text -> Alcotest.(check string) name reason text

let built ?path ?shipped name files =
  match app ?path ?shipped files with
  | Ok app -> app
  | Error text -> Alcotest.failf "%s: %s" name text

let image ?(debug = true) app = failing (Driver.image ~debug app)

let same_bytes what a b = Alcotest.(check bool) what true (String.equal a b)

let holds text part =
  let length = String.length part in
  List.exists
    (fun at -> String.equal part (String.sub text at length))
    (List.init (max 0 (String.length text - length + 1)) Fun.id)

let names () =
  let of_line what libraries reason =
    let manifest = Manifest.read ~path:"p.toml" ("libraries = " ^ libraries ^ "\n") in
    match manifest with
    | Ok _ -> Alcotest.failf "%s: read" what
    | Error { Toml_table.text = text; _ } -> Alcotest.(check string) what ("p.toml:1:1: libraries " ^ reason) text
  in
  let form = ", and the name of a library is lower-case letters and digits, a letter first" in
  of_line "a capital" {|["Servo"]|} ({|names "Servo"|} ^ form ^ {|: write "servo"|});
  List.iter
    (fun name -> of_line name (Printf.sprintf "[\"%s\"]" name) (Printf.sprintf "names \"%s\"" name ^ form))
    [ "../decoy"; "a/b"; "a_b"; ""; "1a"; "."; "a.b" ];
  of_line "one name" {|"servo"|} {|is a list of names: write libraries = ["servo"]|};
  of_line "a number" "[1]" "is not an array of strings";
  let many count = "[" ^ String.concat ", " (List.init count (Printf.sprintf "\"l%d\"")) ^ "]" in
  of_line "too many" (many (Library.most_libraries + 1))
    "names more than 64 libraries, the most that a build may have";
  match Manifest.read ~path:"p.toml" ({|libraries = ["b", "a", "b"]|} ^ "\n") with
  | Error { Toml_table.text = text; _ } -> failwith text
  | Ok { libraries; _ } ->
    Alcotest.(check (list string)) "a name twice is one" [ "b"; "a" ] (Library_names.names libraries)

let the_bound_counts_every_library () =
  let text count = Printf.sprintf "structure L%d = struct end\n" count in
  let files count =
    List.concat_map
      (fun at -> library ~names:(Printf.sprintf "[\"l%d\"]" (at + 1)) (Printf.sprintf "l%d" at) (text at))
      (List.init (count - 1) Fun.id)
    @ library (Printf.sprintf "l%d" (count - 1)) (text (count - 1))
  in
  let chain count = project ~libraries:{|["l0"]|} ~program:"fun main () = 1\n" (files count) in
  ignore (built "as many as a build may have" (chain Library.most_libraries));
  refused "one more" (chain (Library.most_libraries + 1))
    "l63/l63.toml:1:1: libraries names l64, one library more than the 64 that a build may have"

let two_places () =
  let own = library "one" "structure One = struct fun value () = 2 end\n" in
  let program = "fun main () = One.value ()\n" in
  let of_place files =
    Driver.listing (built "a place" (project ~libraries:{|["one"]|} ~program files)) |> failing
  in
  let starts what listing line =
    let expected = "project file\nlibraries = [\"one\"]\n" ^ line ^ "\n[app]\n" in
    Alcotest.(check bool) what true (String.starts_with ~prefix:expected listing)
  in
  starts "the shipped library" (of_place []) "# one ships with smlmc";
  starts "the project's before it" (of_place own) "# one is the project's own, one/one.sml";
  starts "a directory without the source" (of_place [ ("one/photo.sml", "") ]) "# one ships with smlmc";
  (* A library comes whole from one place. *)
  let ships = { one with project_file = Some "libraries = [\"nowhere\"]\n" } in
  ignore (built ~shipped:[ ships ] "the project's own names no other" (project ~libraries:{|["one"]|} ~program own));
  (* Also where a library alone names it. *)
  let through =
    built "a shipped name that a library names"
      (project (library ~names:{|["one"]|} "a" "structure A = struct val x = One.value () end\n" @ own))
  in
  Alcotest.(check bool) "its place is listed" true
    (holds (failing (Driver.listing through)) "# one is the project's own, one/one.sml\n")

let a_file_that_cannot_be_read () =
  let manifest = App_fixture.manifest "libraries = [\"one\"]\n" in
  let read refused =
    let reader ~path ~limit:_ : Libraries.file =
      if String.equal path refused then Refused "Permission denied"
      else if String.equal path "one/one.sml" then Contents "structure One = struct end\n"
      else Absent
    in
    match Libraries.read reader ~shipped:[ one ] manifest.libraries with
    | Ok _ -> Alcotest.fail "passed over"
    | Error { Toml_table.text; _ } -> text
  in
  List.iter
    (fun path ->
      Alcotest.(check string) path ("cannot read " ^ path ^ ": Permission denied") (read path))
    [ "one/one.sml"; "one/one.toml" ]

let nowhere () =
  refused "no such library" (project [])
    "p.toml:1:1: libraries names a, and there is no such library: the project has no file a/a.sml, \
     smlmc ships one, and nothing is fetched"

let chains () =
  let named name names = library ~names name (Printf.sprintf "structure %s = struct end\n" (String.capitalize_ascii name)) in
  refused "a chain" (project (named "a" {|["b"]|} @ named "b" {|["a"]|}))
    "b/b.toml:1:1: libraries names a, which leads back to itself: a names b names a";
  refused "itself" (project (named "a" {|["a"]|}))
    "a/a.toml:1:1: libraries names a, which leads back to itself: a names a"

(* What a library means does not follow from what else a project names. *)
let each_library_alone () =
  let a = library "a" "structure A = struct val x = B.x end\n" in
  let b = library "b" "signature S = sig val x : int end structure B = struct val x = 1 end\n" in
  let unbound = "a/a.sml:1:30 (library of the project): there is no structure `B` here; B is the structure \
     of the library b: write a/a.toml with the line libraries = [\"b\"]" in
  List.iter
    (fun libraries -> refused libraries (project ~libraries (a @ b)) unbound)
    [ {|["a", "b"]|}; {|["b", "a"]|} ];
  let signature = library ~names:{|["b"]|} "a" "structure A : S = struct val x = B.x end\n" in
  refused "another's signature" (project (signature @ b))
    "a/a.sml:1:15 (library of the project): there is no signature `S` here: a name is declared above the place that uses it";
  refused "a library's signature in the program"
    (project ~libraries:{|["b"]|} ~program:"structure P : S = struct val x = 1 end fun main () = P.x\n" b)
    "p.sml:1:15: there is no signature `S` here: a name is declared above the place that uses it";
  refused "the services of the program"
    (project (library "a" "structure A = struct val x = Services.main end\n"))
    "a/a.sml:1:30 (library of the project): there is no structure `Services` here: did you mean `Service`?";
  refused "a primitive" (project (library "a" "structure A = struct val x = Primitive.deref end\n"))
    "a/a.sml:1:30 (library of the project): there is no structure `Primitive` here: a name is declared above the place that uses it";
  refused ~shipped:[ shipped "a" "structure A = struct val x = Primitive.deref end\n" ]
    "a primitive in a shipped library" (project [])
    "a/a.sml:1:30 (library shipped with smlmc): there is no structure `Primitive` here: a name is declared above the place that uses it"

(* The datatype of a library that two others name is one type. *)
let one_library_once () =
  let c = library "c" "structure C = struct datatype e = E end\n" in
  let of_c name = library ~names:{|["c"]|} name in
  ignore
    (built "two libraries' errors in one let"
       (project ~libraries:{|["a", "b"]|}
          ~program:
            "fun main () = case (let val* x = A.x val* y = B.x in Ok (x + y) end) of Ok n => n | Err _ => 0\n"
          (c
          @ of_c "a" "structure A = struct val x : (int, C.e) result = Ok 1 end\n"
          @ of_c "b" "structure B = struct val x : (int, C.e) result = Err C.E end\n")))

let one_structure () =
  let a = "structure Help = struct val x = 1 end fun loose () = 1 structure A = struct val x = 1 end\n" in
  let sees program = refused program (project ~program (library "a" a)) in
  sees "fun main () = Help.x\n" "p.sml:1:15: there is no structure `Help` here: a name is declared above the place that uses it";
  sees "fun main () = loose ()\n" "p.sml:1:15: there is no name `loose` here: a name is declared above the place that uses it";
  refused "no structure of its name" (project (library "a" "structure B = struct end\n"))
    "a/a.sml:1:1 (library of the project): the library a declares no structure `A`, which is all that a \
     program sees of it: write what it gives as `structure A = struct ... end`";
  refused "a program" (project (library "a" "fun main () = 1\n"))
    "a/a.sml:1:1 (library of the project): the library a declares no structure `A`, which is all that a \
     program sees of it: write what it gives as `structure A = struct ... end`; it declares `main`, as a \
     program does, and if a is a program of its own, it is no library to name";
  List.iter
    (fun (name, structure) ->
      refused name
        (project ~libraries:(Printf.sprintf "[%S]" name)
           (library name (Printf.sprintf "structure %s = struct end\n" structure)))
        (Printf.sprintf
           "%s/%s.sml:1:1 (library of the project): the library %s gives the structure `%s`, and the \
            programs of this build have a structure of that name without it: take the library out of the \
            list, or give it another name"
           name name name structure))
    [ ("list", "List"); ("pwm", "Pwm"); ("services", "Services") ];
  (* A program may take the name for its own. *)
  ignore
    (built "the program's own structure"
       (project ~program:"structure A = struct val y = A.x end fun main () = A.y\n" (library "a" a)))

let the_line_to_add () =
  let robot = library "robot" "structure Robot = struct val x = 1 end\n" in
  let program = "fun main () = One.value ()\n" in
  refused "beside another name" (project ~libraries:{|["robot"]|} ~program robot)
    "p.sml:1:15: there is no structure `One` here; One is the structure of the library one: change the \
     list at p.toml:1 to libraries = [\"robot\", \"one\"]";
  refused "no key" [ ("p.toml", ""); ("p.sml", program) ]
    "p.sml:1:15: there is no structure `One` here; One is the structure of the library one: add the line \
     libraries = [\"one\"] to p.toml, above every table";
  refused "the project's own" (("p.toml", "") :: ("p.sml", "fun main () = Robot.x\n") :: robot)
    "p.sml:1:15: there is no structure `Robot` here; Robot is the structure of the library robot: add the \
     line libraries = [\"robot\"] to p.toml, above every table";
  refused "an entry" [ ("p.toml", "[[process]]\nentry = \"One.scan\"\n"); ("p.sml", "fun main () = 1\n") ]
    "process class scan: its entry One.scan names no value; One is the structure of the library one: add \
     the line libraries = [\"one\"] to p.toml, above every table";
  refused "its own structure inside it"
    (project (library "a" "structure A = struct fun x () = 1 fun y () = A.x () end\n"))
    "a/a.sml:1:46 (library of the project): there is no structure `A` here; a structure is not seen \
     inside its own body: write the names of A without it";
  refused "a library that names this one"
    (project ~libraries:{|["b"]|}
       (library "a" "structure A = struct val x = B.x end\n"
       @ library ~names:{|["a"]|} "b" "structure B = struct val x = A.x end\n"))
    "a/a.sml:1:30 (library of the project): there is no structure `B` here: a name is declared above the place that uses it";
  refused "a structure of no library" [ ("p.toml", ""); ("p.sml", "fun main () = Two.x\n") ]
    "p.sml:1:15: there is no structure `Two` here: a name is declared above the place that uses it"

let a_library's_project_file () =
  let own text = project (("a/a.toml", text) :: library "a" "structure A = struct val x = 1 end\n") in
  let holds key =
    "a/a.toml:1:1: " ^ key
    ^ ": the project file of a library holds the list libraries and nothing else: state devices, processes \
       and the app in the project file of the program that uses the library; and if a is a program of its \
       own, it is no library to name"
  in
  refused "a pin" (own "devices = { led = \"LED\" }\n") (holds "devices");
  refused "a process" (own "[[process]]\nentry = \"A.scan\"\n") (holds "process");
  refused "an unknown key" (own "version = 1\n") (holds "version")

(* The mailbox of an entry that a library gives has its type before the first
   declaration of the program, which only what uses the service would fix. *)
let the_service_of_a_library's_entry () =
  let files messages use =
    [ ("p.toml",
       "libraries = [\"a\"]\n[[process]]\nentry = \"main\"\n[[process]]\nentry = \"A.scan\"\n");
      ("p.sml", "fun main () = ignore (Service.send (Services.scan, " ^ use ^ "))\n") ]
    @ library "a"
        (Printf.sprintf
           "structure A = struct\nfun scan (_ : unit, inbox : %s Process.mailbox) : unit = ignore \
            (Process.receive inbox)\nend\n"
           messages)
  in
  ignore (built "a literal" (files "u8" "5"));
  ignore (built "a value of an open type" (files "int option" "NONE"))

let a_mistake_in_a_library () =
  refused "a type error" (project (library "a" "structure A = struct val x = 1 + \"1\" end\n"))
    "a/a.sml:1:30 (library of the project): type mismatch in the two sides of `+`: expected int * \
     int, found int * string; the right side of `+` is a string, where an int belongs";
  refused "a parse error" (project (library "a" "structure A =\n"))
    "a/a.sml:2:1 (library of the project): syntax error: the end of the text is not \
     expected here";
  (* A program at the path of a library's file is the program. *)
  refused ~path:"a/a.sml" "the program at a library's path"
    [ ("p.toml", ""); ("a/a.sml", "fun main () = 1 + \"1\"\n") ]
    "a/a.sml:1:15: type mismatch in the two sides of `+`: expected int * int, found int * string; \
     the right side of `+` is a string, where an int belongs";
  (* An unused library is evaluated at the build all the same. *)
  match
    app (project ~program:"fun main () = 1\n" (library "a" "structure A = struct val x : int = General.unreachable () end\n"))
  with
  | Ok _ -> Alcotest.fail "an unused library that stops is built"
  | Error text -> Alcotest.(check bool) text true (holds text "a/a.sml:1:36 (library of the project)")

(* An image follows from the sources, not from what is named and unused nor from where
   a library lies. *)
let the_same_image () =
  let program = "fun turn n = Int.max (n, List.length [n, n])\nfun main () = turn 3\n" in
  let without = [ ("p.toml", ""); ("p.sml", program) ] in
  let unused =
    project ~libraries:{|["a", "one"]|} ~program
      (library ~names:{|["one"]|} "a"
         "structure A = struct datatype t = T of int val x = [T (One.value ())] fun f g = List.map g x end\n")
  in
  List.iter
    (fun debug ->
      same_bytes "libraries that nothing uses add no byte"
        (image ~debug (built "without" without))
        (image ~debug (built "unused" unused)))
    [ false; true ];
  let uses = "fun main () = One.value ()\n" in
  let of_place files = image (built "a place" (project ~libraries:{|["one"]|} ~program:uses files)) in
  same_bytes "a copy of a shipped library" (of_place []) (of_place (library "one" one.source));
  (* The file of a library is its source's in the debug places, and one of the same
     name that is the program's is not. *)
  let inlined = "structure One = struct fun value () = List.length [1, 2] end\nfun main () = One.value ()\n" in
  let at path = image (built ~path "a program" [ ("p.toml", ""); (path, inlined) ]) in
  same_bytes "a program at a library's path" (at "one/one.sml") (at "programs/one.sml");
  Alcotest.(check bool) "a library's file" true (holds (of_place []) "one/one.sml");
  Alcotest.(check bool) "a program's file" false (holds (at "one/one.sml") "one/one.sml")

(* The source of a shipped library with its one text [from] made [into]. *)
let replaced library from into =
  let { source; _ } : Libraries.shipped =
    List.find (fun ({ name; _ } : Libraries.shipped) -> name = library) Shipped_libraries.all
  in
  match Str.split_delim (Str.regexp_string from) source with
  | [ before; behind ] -> before ^ into ^ behind
  | parts -> Alcotest.failf "%s holds %s %d times" library from (List.length parts - 1)

(* The source of a shipped library with a change, as a file of the project. *)
let changed_file library (from, into) = (library ^ "/" ^ library ^ ".sml", replaced library from into)

(* A program that shows pictures and moves no text has no byte of the font: it is the
   same with a font that begins at another character, and one that moves a text is not. *)
let a_font_that_nothing_shows () =
  let with_font files call =
    let program =
      "fun takes ((), inbox : Grid.picture Process.mailbox) = ignore (Process.receive inbox)\n\
       val dot = Grid.picture [\"00000\", \"00000\", \"00100\", \"00000\", \"00000\"]\n\
       fun main ((), _) = ignore (" ^ call ^ ")\n"
    and processes =
      "libraries = [\"grid\"]\n[[process]]\nentry = \"main\"\n\
       [[process]]\nentry = \"takes\"\nname = \"screen\"\n"
    in
    image (built ~shipped:Shipped_libraries.all call ([ ("p.toml", processes); ("p.sml", program) ] @ files))
  in
  let another = [ changed_file "grid" ({|val first = Char.ord #"!"|}, {|val first = Char.ord #"+"|}) ] in
  let show = "Grid.show (Services.screen, dot)" and scroll = "Grid.scroll (Services.screen, \"A\")" in
  same_bytes "a picture alone" (with_font [] show) (with_font another show);
  Alcotest.(check bool) "a text" false (String.equal (with_font [] scroll) (with_font another scroll))

(* The shipped texts, as a release builds them. *)
let the_shipped_libraries () =
  List.iter
    (fun ({ name; _ } : Libraries.shipped) ->
      let files =
        project ~libraries:(Printf.sprintf "[%S]" name) ~program:"fun main () = 1\n" []
      in
      ignore (built ~shipped:Shipped_libraries.all name files))
    Shipped_libraries.all

(* What a reading takes is made by the start of a sensor alone. *)
let a_reading_of_no_started_sensor () =
  let reads part =
    app ~shipped:Shipped_libraries.all
      [ ("p.toml", "libraries = [\"mpu6050\"]\n[devices]\nd = { at = \"I2C\", address = 0x68 }\n");
        ("p.sml",
          "fun main ({d : I2c.device}, _) =\n\
          \  case Mpu6050.start d of Ok sensor => ignore (Mpu6050.read " ^ part
          ^ ") | Err _ => ()\n") ]
  in
  Alcotest.(check bool) "of the sensor" true (Result.is_ok (reads "sensor"));
  List.iter
    (fun (part, words) ->
      match reads part with
      | Ok _ -> Alcotest.failf "%s is read" part
      | Error text -> Alcotest.(check bool) text true (holds text words))
    [ ("d", "expected Mpu6050.started, found I2c.device"); ("(Mpu6050.Started d)", "Started") ]

(* A program that names a library and is nothing but [checks], values that the build
   evaluates: a wrong one stops the build.  [changed] is the library's source with a
   change, which stands in the project. *)
let checked ?changed library checks =
  let source = List.map (changed_file library) (Option.to_list changed) in
  app ~shipped:Shipped_libraries.all
    (project ~libraries:(Printf.sprintf "[%S]" library) ~program:(checks ^ "fun main () = 1\n") source)

let holds_and_catches library checks (from, into) () =
  (match checked library checks with
  | Ok _ -> ()
  | Error text -> Alcotest.failf "%s: %s" library text);
  match checked ~changed:(from, into) library checks with
  | Ok _ -> Alcotest.failf "%s with %s: built" library into
  | Error text ->
      Alcotest.(check bool) text true (holds text "fault Unreachable at p.sml")

let pulses_of_a_servo =
  "fun is (degrees, width) = if Servo.width degrees = width then () else General.unreachable ()\n\
   val () = List.app is [(~1, 500000), (0, 500000), (90, 1500000), (180, 2500000), (181, 2500000)]\n"

(* Of each row of looks at a button, 1 where it is down, the looks that make a press,
   counted from 1. *)
let presses_of_a_button =
  "fun presses (state, number, looks) =\n\
  \  case looks of\n\
  \    [] => []\n\
  \  | look :: rest =>\n\
  \      let val state = Button.step (state, look = 1)\n\
  \      in if Button.pressed state then number :: presses (state, number + 1, rest)\n\
  \         else presses (state, number + 1, rest) end\n\
   fun is (looks, expected) =\n\
  \  case List.collate Int.compare (presses (Button.released, 1, looks), expected) of\n\
  \    EQUAL => ()\n\
  \  | _ => General.unreachable ()\n\
   val () = List.app is\n\
  \  [ ([1, 0, 1, 0, 1, 1, 1, 1], [6])   (* it bounces as it closes *)\n\
  \  , ([0, 1, 1, 1, 1, 1, 1, 1], [3])   (* held *)\n\
  \  , ([1, 1, 0, 1, 0, 1, 0, 0], [2])   (* it bounces as it is let go *)\n\
  \  , ([1, 1, 0, 1, 1, 0, 1, 1], [2])   (* one look alone finds it up *)\n\
  \  , ([1, 1, 0, 0, 1, 1, 0, 0], [2, 6])\n\
  \  , ([1, 1, 1], [2])                  (* down from the first look *)\n\
  \  , ([0, 1, 0, 0, 1, 0, 0], []) ]     (* shorter than two looks *)\n"

let colors_of_a_rainbow =
  "fun is (step, pixel, color) =\n\
  \  if Strip.rainbow step pixel = color then () else General.unreachable ()\n\
   val () = List.app is\n\
  \  [ (0, 0, 0wxFF0000), (1, 0, Color.wheel 1), (0, 1, Color.wheel 8), (3, 2, Color.wheel 19)\n\
  \  , (0, 32, 0wxFF0000), (256, 5, Color.wheel 40)\n\
  \  , (2147483647, 1, Color.wheel 7), (~2147483648, 1, Color.wheel 8) ]\n"

(* Halves go away from zero, and no number is made of one that was rounded already. *)
let whole_numbers_of_a_sensor =
  "fun is (found : int, wanted) = if found = wanted then () else General.unreachable ()\n\
   val () = List.app (fn (thousandths, celsius, fahrenheit) =>\n\
  \    (is (Dht.whole thousandths, celsius); is (Dht.fahrenheit thousandths, fahrenheit)))\n\
  \  [ (0, 0, 32), (400, 0, 33), (500, 1, 33), (26500, 27, 80), (26900, 27, 80), (2500, 3, 37)\n\
  \  , (~400, 0, 31), (~500, ~1, 31), (~1500, ~2, 29), (~2500, ~3, 28)     (* 27.5 *)\n\
  \  , (~17500, ~18, 1), (~17800, ~18, 0), (~22500, ~23, ~9), (~40000, ~40, ~40)     (* 0.5, ~8.5 *)\n\
  \  , (80000, 80, 176) ]\n\
   val () = List.app (fn (thousandths, percent) => is (Dht.whole thousandths, percent))\n\
  \  [(0, 0), (65400, 65), (65500, 66), (100000, 100)]\n"

(* The acts of [program] at its one device [d], of the kind [kind], whose driver answers
   its calls in turn by [answers].  The program uses one library, whose source has the
   change [changed].  The clock goes on where the program sleeps, and nowhere else.  Each
   act is tried as a call, and goes on without an answer where it is none. *)
let acts_at_a_device ?changed library ~kind ~answers program =
  let manifest = App_fixture.manifest (Printf.sprintf "libraries = [%S]\n[devices]\nd = \"D5\"\n" library) in
  let files = List.map (changed_file library) (Option.to_list changed) in
  let libraries = Result.get_ok (App_fixture.libraries_of ~files ~shipped:Shipped_libraries.all manifest) in
  let app =
    App_fixture.app ~kinds:(Basis.kinds ()) ~libraries ~step_bound:Eval.step_bound manifest
      (Printf.sprintf "fun main ({d : %s}, _) = %s\n" kind program)
  in
  let turn supplied : App_run.choice =
    Turn { process = { slot = 0; generation = 0 }; supplied }
  in
  let rec run choices answers =
    let after choice = App_run.run app (List.rev (choice :: choices)) in
    match[@warning "-4"] (App_run.run app (List.rev choices)).ending with
    | Sleeps { wake; _ } -> run (Observe wake :: choices) answers
    | Schedule_ended { ready = [ _ ]; _ } -> (
        let answer = List.nth_opt answers 0 in
        let answered = turn (Answers (List.map Exact.of_int (Option.value answer ~default:[]))) in
        match[@warning "-4"] (after answered).ending with
        | Misfit { misfit = Not_a_call; _ } -> run (turn Nothing :: choices) answers
        | _ when answer = None -> Alcotest.fail "a call more than was answered"
        | _ -> run (answered :: choices) (List.tl answers))
    | _ -> App_run.run app (List.rev choices)
  in
  let called (event : App_run.event) =
    match[@warning "-4"] event with
    | Acted { act = Called { operation; arguments; answers; _ }; _ } ->
        let words numbers = String.concat " " (List.map Exact.to_string numbers) in
        Some (Printf.sprintf "%d(%s) = %s" operation (words arguments) (words answers))
    | Observed _ -> Some "later"
    | _ -> None
  in
  List.filter_map called (run [] answers).events

(* Its operations are 0 length, 1 set, whose answers are 0 done and 1 busy, and 2
   show. *)
let a_strip_that_sends () =
  let ok = [ 0 ] and busy = [ 1 ] in
  let at_the_strip = acts_at_a_device "strip" ~kind:"ColorLed.strip" in
  let calls name expected acts =
    let acts = List.filter (fun act -> act <> "later") acts in
    Alcotest.(check (list string)) name expected acts
  in
  calls "free" [ "0() = 2"; "1(0 5) = 0"; "1(1 5) = 0"; "2() = 0" ]
    (at_the_strip "Strip.fill (d, 0w5)" ~answers:[ [ 2 ]; ok; ok; ok ]);
  calls "a wait at each call"
    [ "0() = 2"; "1(0 5) = 1"; "1(0 5) = 1"; "1(0 5) = 1"; "1(0 5) = 0"; "1(1 6) = 1"; "1(1 6) = 0";
      "2() = 1"; "2() = 0" ]
    (at_the_strip "Strip.draw (d, fn pixel => U32.fromInt (5 + pixel))"
       ~answers:[ [ 2 ]; busy; busy; busy; ok; busy; ok; busy; ok ]);
  let waits = at_the_strip "Strip.fill (d, 0w5)" ~answers:[ [ 2 ]; busy; ok; ok; ok ] in
  Alcotest.(check bool) "it sleeps before it asks again" true (List.nth waits 2 = "later")

(* Its one operation takes a period and the high time in it, in nanoseconds. *)
let the_pitches_of_a_speaker () =
  let waves ?changed () =
    acts_at_a_device ?changed "tone" ~kind:"Pwm.output" ~answers:(List.init 7 (fun _ -> [ 0 ]))
      "List.app (fn hertz => Tone.set (d, hertz)) [~1, 0, 1, 20, 440, 20000, 30000]"
  in
  let expected =
    [ "0(50000 0) = 0"; "0(50000 0) = 0"; "0(50000000 25000000) = 0"; "0(50000000 25000000) = 0";
      "0(2272727 1136363) = 0"; "0(50000 25000) = 0"; "0(50000 25000) = 0" ]
  in
  Alcotest.(check (list string)) "the waves" expected (waves ());
  List.iter
    (fun changed ->
      Alcotest.(check bool) (snd changed) false (waves ~changed () = expected))
    [ ("lowest = 20 ", "lowest = 100 "); ("highest = 20000", "highest = 2000") ]

(* The placement of a listing has a line for each allocation and each closure. *)
let calls_that_allocate_nothing () =
  let placement library device call =
    let manifest =
      Printf.sprintf "libraries = [%S]\n[devices]\nd = { at = \"D5\"%s }\n" library
        (if device = "ColorLed.strip" then ", pixels = 2" else "")
    in
    let program = Printf.sprintf "fun main ({d : %s}, _) = %s\n" device call in
    let app =
      built ~shipped:Shipped_libraries.all call [ ("p.toml", manifest); ("p.sml", program) ]
    in
    match Str.split_delim (Str.regexp "^\\(placement\\|message limit.*\\)\n") (failing (Driver.listing app)) with
    | [ _; placement; _ ] -> placement
    | _ -> Alcotest.fail "the listing has no placement"
  in
  List.iter
    (fun (library, device, call) ->
      Alcotest.(check string) call "" (placement library device call))
    [ ("tone", "Pwm.output", "Tone.set (d, 440)");
      ("tone", "Pwm.output", "ignore (Tone.next (d, [440, 330]))");
      ("strip", "ColorLed.strip", "Strip.fill (d, 0w5)") ];
  Alcotest.(check bool) "an allocation has a line" true
    (placement "strip" "ColorLed.strip" "Strip.fill (d, 0w5)\n\
      and more (d, n) = (Strip.draw (d, Strip.rainbow n); more (d, n + 1))" = "")

(* A project file is untrusted: any bytes in the place of any of its own, and of a
   library's, get an answer. *)
let any_bytes_get_an_answer () =
  let random = Random.State.make [| 37 |] in
  let text = "libraries = [\"one\", 'two']\n[devices]\nlibraries = { a = [1] }\n" in
  let pieces = [| "\""; "["; "]"; "\n"; "libraries"; "="; ","; "\000"; "\255"; "'"; "one"; "{"; "../" |] in
  let changed text =
    let at = Random.State.int random (String.length text) in
    let rest = String.length text - at in
    let gone = min rest (Random.State.int random 6) in
    String.sub text 0 at
    ^ pieces.(Random.State.int random (Array.length pieces))
    ^ String.sub text (at + gone) (rest - gone)
  in
  let printable = String.for_all (fun byte -> ' ' <= byte && byte <= '~') in
  let answered = function
    | Ok _ -> ()
    | Error { Toml_table.text; _ } -> Alcotest.(check bool) text true (printable text)
  in
  for _ = 1 to 4000 do
    let text = changed (changed text) in
    (match Manifest.read ~path:"p.toml" text with
    | Error _ as refused -> answered refused
    | Ok manifest ->
      App_fixture.libraries_of ~shipped:[ one ] manifest
      |> Result.iter_error (fun text -> Alcotest.(check bool) text true (printable text)));
    answered (Library_names.of_library "one" ~path:"one/one.toml" text)
  done

let () =
  let case name test = Alcotest.test_case name `Quick test in
  Alcotest.run "libraries"
    [ ( "found",
        [ case "names" names; case "the bound" the_bound_counts_every_library;
          case "the two places" two_places;
          case "a file that cannot be read" a_file_that_cannot_be_read;
          case "in neither place" nowhere; case "chains" chains ] );
      ( "seen",
        [ case "each library alone" each_library_alone; case "one library once" one_library_once;
          case "one structure" one_structure; case "the line to add" the_line_to_add;
          case "the service of a library's entry" the_service_of_a_library's_entry;
          case "a library's project file" a_library's_project_file;
          case "a mistake in a library" a_mistake_in_a_library;
          case "any bytes get an answer" any_bytes_get_an_answer ] );
      ( "built",
        [ case "the same image" the_same_image;
          case "a font that nothing shows" a_font_that_nothing_shows;
          case "the shipped libraries" the_shipped_libraries;
          case "a reading of no started sensor" a_reading_of_no_started_sensor;
          case "calls that allocate nothing" calls_that_allocate_nothing ] );
      ( "shipped",
        [ case "the pulses of a servo"
            (holds_and_catches "servo" pulses_of_a_servo ("most = 2500000", "most = 2400000"));
          case "the presses of a button"
            (holds_and_catches "button" presses_of_a_button
               ("step (Up, true) = Closing", "step (Up, true) = Pressed"));
          case "a bounce at the release"
            (holds_and_catches "button" presses_of_a_button
               ("step (Pressed, false) = Opening", "step (Pressed, false) = Up"));
          case "the colors of a rainbow"
            (holds_and_catches "strip" colors_of_a_rainbow ("8 * pixel", "9 * pixel"));
          case "the whole numbers of a sensor"
            (holds_and_catches "dht" whole_numbers_of_a_sensor
               ("thousandths * 9 + 160000", "whole thousandths * 9000 + 160000"));
          case "a number that is cut off"
            (holds_and_catches "dht" whole_numbers_of_a_sensor ("val half = parts div 2", "val half = 0"));
          case "a half that goes up at both signs"
            (holds_and_catches "dht" whole_numbers_of_a_sensor ("then number - half", "then number + half - 1"));
          case "a strip that sends" a_strip_that_sends;
          case "the pitches of a speaker" the_pitches_of_a_speaker ] ) ]
