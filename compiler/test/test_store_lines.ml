(* The table [store] of a project file against the values that a program takes: the key of
   each as the cases of spec/store have it, what the image asks for, each refusal by its
   whole text, and the listing.

   The first argument is the file of those keys. *)

let kinds = Basis.kinds ()

let asked ?(path = "p.toml") devices text =
  Result.bind (Manifest.read ~path text) (fun manifest ->
      Project_needs.requests manifest ~kinds [ devices ])

let value field : Process_entry.device = { field; kind = "Store.number" }
let pin field : Process_entry.device = { field; kind = "Pin.output" }

let reason = function
  | Ok _ -> Alcotest.fail "not refused"
  | Error { Toml_table.text; _ } -> text

let accepted = function Ok requests -> requests | Error { Toml_table.text; _ } -> Alcotest.fail text

(* {1 What is asked} *)

let digits bytes =
  String.concat "" (List.map (fun c -> Printf.sprintf "%02x" (Char.code c)) (List.of_seq (String.to_seq bytes)))

(* The key that the image states for the one value of a project. *)
let key_in ~path name =
  match accepted (asked ~path [ value name ] (Printf.sprintf "[store]\n%s = 0\n" name)) with
  | [ (_, { values = [ _; last ]; _ }) ] -> (
    match last with Text key -> key | Number _ -> Alcotest.fail "the key is a number")
  | _ -> Alcotest.fail "another request"

(* The file's directory is no part of the project's name. *)
let keys () =
  let fact = Str.regexp "^key_of(project: \"\\([^\"]*\\)\", value: \"\\([^\"]*\\)\", key: \"\\([^\"]*\\)\")\\.$" in
  let facts =
    In_channel.with_open_bin Sys.argv.(1) In_channel.input_all
    |> String.split_on_char '\n'
    |> List.filter (fun line -> Str.string_match fact line 0)
  in
  Alcotest.(check int) "the facts" 4 (List.length facts);
  List.iter
    (fun line ->
      let part group =
        ignore (Str.string_match fact line 0 : bool);
        Str.matched_group group line
      in
      let project = part 1 and name = part 2 and expected = part 3 in
      List.iter
        (fun directory ->
          Alcotest.(check string) line expected (digits (key_in ~path:(directory ^ project ^ ".toml") name)))
        [ ""; "../games/" ])
    facts

(* An edit of the first value changes no key, and a name that is no ASCII has one. *)
let requests () =
  let key = key_in ~path:"p.toml" in
  let request first key : Container.request =
    { device = "STORE"; values = [ Number first; Text key ]; end_policy = 1 }
  in
  let is what expected devices text =
    Alcotest.(check bool) what true (accepted (asked devices text) = expected)
  in
  is "two values and a pin"
    [ ("worst", request (-2147483648L) (key "worst")); ("best", request 2147483647L (key "best"));
      ("led", { device = "LED"; values = []; end_policy = 4 }) ]
    [ value "worst"; pin "led"; value "best" ]
    "[store]\nbest = 2147483647\nworst = -2147483648\n[devices]\nled = \"LED\"\n";
  is "no value" [] [] "[store]\n";
  Alcotest.(check bool) "a name of other letters" true
    (key_in ~path:"j\xc3\xa4ger.toml" "best" <> key_in ~path:"jager.toml" "best")

(* {1 Refusals} *)

let refusals =
  let many = List.init 18 (Printf.sprintf "v%d") in
  let lines names = String.concat "" (List.map (fun name -> name ^ " = 0\n") names) in
  [ ( "a name twice", [ value "best" ], "[store]\nbest = 0\nbest = 1\n",
      "p.toml:3:1: not TOML: duplicate key 'best' overrides a value of type integer with a value of type integer: \
       remove one of the two" );
    ( "a word for a number", [ value "best" ], "[store]\nbest = \"none\"\n",
      "p.toml:2:1: [store] best is not a whole number: write the one that it is until the program sets it, as in \
       best = 0" );
    ( "a real number", [ value "best" ], "[store]\nbest = 0.5\n",
      "p.toml:2:1: [store] best is not a whole number: write the one that it is until the program sets it, as in \
       best = 0" );
    ( "a number that no int is", [ value "best" ], "[store]\nbest = 2147483648\n",
      "p.toml:2:1: [store] best is not from -2147483648 to 2147483647" );
    ( "no table", [ value "best" ], "store = 0\n",
      "p.toml:1:1: store is not a table: write [store] and under it a line for each value, as in best = 0" );
    ( "a number too many", List.map value many, "[store]\n" ^ lines many,
      "p.toml:19:1: [store] v17 is one too many: a board keeps 17 numbers for a program, and the file states 18: \
       leave lines out" );
    ( "a value without the table", [ value "best" ], "",
      "p.toml: the entry of the class main takes best, a Store.number, and no line of the project file states it: \
       add [store] and under it best = 0" );
    ( "a value without a line", [ value "best"; value "worst" ], "[store]\nbest = 0\n",
      "p.toml:1:1: [store] has no line for worst, which the entry of the class main takes as a Store.number: add \
       worst = 0" );
    ( "a line that no entry takes", [], "[store]\nbest = 0\n",
      "p.toml:2:1: [store] best: no entry of the program takes a Store.number of this name: remove the line, or add \
       best : Store.number to the record of devices that an entry takes" );
    ( "a line of a device's name", [ pin "best" ], "[store]\nbest = 0\n",
      "p.toml:2:1: [store] best: the entry of the class main takes best as a Pin.output, and the line makes it a \
       Store.number: write another name for one of the two" );
    ( "a value under [devices]", [ value "best" ], "[devices]\nbest = \"STORE\"\n",
      "p.toml:2:1: [devices] best: a Store.number is stated under [store]: write best = 0 there, and remove this line"
    ) ]

let refusal (what, devices, text, expected) =
  Alcotest.test_case what `Quick (fun () ->
      Alcotest.(check string) "the line" expected (reason (asked devices text)))

let most () =
  let names = List.init 17 (Printf.sprintf "v%d") in
  let text = "[store]\n" ^ String.concat "" (List.map (fun name -> name ^ " = 0\n") names) in
  Alcotest.(check int) "all are asked for" 17 (List.length (accepted (asked (List.map value names) text)))

let without_file () =
  Alcotest.(check string) "the line"
    "the entry of the class main takes best, a Store.number, and no line of the project file states it: write a \
     project file with [store] and under it best = 0"
    (reason (Project_needs.requests Manifest.none ~kinds [ [ value "best" ] ]))

(* {1 The listing} *)

let listed () =
  let listing ?(path = "presses.toml") text =
    match Manifest.read ~path text with
    | Ok manifest -> Store_needs.listing manifest.store
    | Error { Toml_table.text; _ } -> Alcotest.fail text
  in
  Alcotest.(check string) "a value"
    "\n[store]\nbest = -3                        # kept as presses/best\n" (listing "[store]\nbest = -3\n");
  Alcotest.(check string) "a name that is escaped"
    "\n[store]\nbest = 0                         # kept as a\\010b/best\n"
    (listing ~path:"a\nb.toml" "[store]\nbest = 0\n");
  Alcotest.(check string) "no table" "" (listing "")

let () =
  Alcotest.run ~argv:[| "test_store_lines" |] "store lines"
    [ ("asked", [ Alcotest.test_case "keys" `Quick keys; Alcotest.test_case "requests" `Quick requests;
                  Alcotest.test_case "as many as fit" `Quick most ]);
      ("refused", Alcotest.test_case "no project file" `Quick without_file :: List.map refusal refusals);
      ("listing", [ Alcotest.test_case "the lines" `Quick listed ]) ]
