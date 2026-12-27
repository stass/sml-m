(* The libraries that a project file names: where each is found, what a source sees
   of it, what a build refuses, and that the image follows from the sources alone.
   Each project is a list of files. *)

let shipped name source : Libraries.shipped = { name; source; project_file = None }
let one = shipped "one" "structure One = struct fun value () = List.length [1, 2] end\n"

let failing = function
  | Ok made -> made
  | Error (Driver.Refused texts) -> failwith (String.concat "\n" texts)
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
    | Error (Driver.Refused texts) -> Error (String.concat "\n" texts)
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
    | Error text -> Alcotest.(check string) what ("p.toml:1:1: libraries " ^ reason) text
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
  | Error text -> failwith text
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
    | Error text -> text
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
  let unbound = "a/a.sml:1:30 (library of the project): this structure name is not bound; B is the structure \
     of the library b: write a/a.toml with the line libraries = [\"b\"]" in
  List.iter
    (fun libraries -> refused libraries (project ~libraries (a @ b)) unbound)
    [ {|["a", "b"]|}; {|["b", "a"]|} ];
  let signature = library ~names:{|["b"]|} "a" "structure A : S = struct val x = B.x end\n" in
  refused "another's signature" (project (signature @ b))
    "a/a.sml:1:15 (library of the project): this signature name is not bound";
  refused "a library's signature in the program"
    (project ~libraries:{|["b"]|} ~program:"structure P : S = struct val x = 1 end fun main () = P.x\n" b)
    "p.sml:1:15: this signature name is not bound";
  refused "the services of the program"
    (project (library "a" "structure A = struct val x = Services.main end\n"))
    "a/a.sml:1:30 (library of the project): this structure name is not bound";
  refused "a primitive" (project (library "a" "structure A = struct val x = Primitive.deref end\n"))
    "a/a.sml:1:30 (library of the project): this structure name is not bound";
  refused ~shipped:[ shipped "a" "structure A = struct val x = Primitive.deref end\n" ]
    "a primitive in a shipped library" (project [])
    "a/a.sml:1:30 (library shipped with smlmc): this structure name is not bound"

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
  sees "fun main () = Help.x\n" "p.sml:1:15: this structure name is not bound";
  sees "fun main () = loose ()\n" "p.sml:1:15: this name is not bound";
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
    "p.sml:1:15: this structure name is not bound; One is the structure of the library one: change the \
     list at p.toml:1 to libraries = [\"robot\", \"one\"]";
  refused "no key" [ ("p.toml", ""); ("p.sml", program) ]
    "p.sml:1:15: this structure name is not bound; One is the structure of the library one: add the line \
     libraries = [\"one\"] to p.toml, above every table";
  refused "the project's own" (("p.toml", "") :: ("p.sml", "fun main () = Robot.x\n") :: robot)
    "p.sml:1:15: this structure name is not bound; Robot is the structure of the library robot: add the \
     line libraries = [\"robot\"] to p.toml, above every table";
  refused "an entry" [ ("p.toml", "[[process]]\nentry = \"One.scan\"\n"); ("p.sml", "fun main () = 1\n") ]
    "process class scan: its entry One.scan names no value; One is the structure of the library one: add \
     the line libraries = [\"one\"] to p.toml, above every table";
  refused "its own structure inside it"
    (project (library "a" "structure A = struct fun x () = 1 fun y () = A.x () end\n"))
    "a/a.sml:1:46 (library of the project): this structure name is not bound; a structure is not seen \
     inside its own body: write the names of A without it";
  refused "a library that names this one"
    (project ~libraries:{|["b"]|}
       (library "a" "structure A = struct val x = B.x end\n"
       @ library ~names:{|["a"]|} "b" "structure B = struct val x = A.x end\n"))
    "a/a.sml:1:30 (library of the project): this structure name is not bound";
  refused "a structure of no library" [ ("p.toml", ""); ("p.sml", "fun main () = Two.x\n") ]
    "p.sml:1:15: this structure name is not bound"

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
    "a/a.sml:1:30 (library of the project): type mismatch in the argument of an application: expected int * \
     int, found int * string";
  refused "a parse error" (project (library "a" "structure A =\n"))
    "a/a.sml:2:1 (library of the project): syntax error: the end of the text is not \
     expected here";
  (* A program at the path of a library's file is the program. *)
  refused ~path:"a/a.sml" "the program at a library's path"
    [ ("p.toml", ""); ("a/a.sml", "fun main () = 1 + \"1\"\n") ]
    "a/a.sml:1:15: type mismatch in the argument of an application: expected int * int, found int * string";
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

(* The shipped texts, as a release builds them. *)
let the_shipped_libraries () =
  List.iter
    (fun ({ name; _ } : Libraries.shipped) ->
      let files =
        project ~libraries:(Printf.sprintf "[%S]" name) ~program:"fun main () = 1\n" []
      in
      ignore (built ~shipped:Shipped_libraries.all name files))
    Shipped_libraries.all;
  let program =
    "fun is (degrees, width) = if Servo.width degrees = width then () else General.unreachable ()\n\
     val () = List.app is [(~1, 500000), (0, 500000), (90, 1500000), (180, 2500000), (181, 2500000)]\n\
     fun main () = 1\n"
  in
  ignore
    (built ~shipped:Shipped_libraries.all "the pulses of a servo" (project ~libraries:{|["servo"]|} ~program []))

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
    | Error reason -> Alcotest.(check bool) reason true (printable reason)
  in
  for _ = 1 to 4000 do
    let text = changed (changed text) in
    (match Manifest.read ~path:"p.toml" text with
    | Error _ as refused -> answered refused
    | Ok manifest -> answered (App_fixture.libraries_of ~shipped:[ one ] manifest));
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
        [ case "the same image" the_same_image; case "the shipped libraries" the_shipped_libraries ] ) ]
