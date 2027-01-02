(* The table [store] of a project file against the values that a program takes: the key of
   each as the cases of spec/store have it, what the image asks for, each refusal by its
   whole text, and the listing.

   The first argument is the file of those keys. *)

let kinds = Basis.kinds ()

let asked ?(path = "p.toml") devices text =
  Result.bind (Manifest.read ~path text) (fun manifest ->
      Project_needs.requests manifest ~kinds [ devices ])

let value field : Process_entry.device = { field; kind = "Store.number" }
let bytes field : Process_entry.device = { field; kind = "Store.bytes" }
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
  let of_bytes most key : Container.request = { (request most key) with values = [ Number most; Text key ] } in
  is "bytes" [ ("saved", of_bytes 3L (key "saved")); ("best", request 0L (key "best")) ]
    [ bytes "saved"; value "best" ] "[store]\nbest = 0\nsaved = { bytes = 3 }\n";
  is "bytes under a header of their own" [ ("saved", of_bytes 234L (key "saved")) ]
    [ bytes "saved" ] "[store.saved]\nbytes = 234\n";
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
      "p.toml:2:1: [store] best is neither a whole number nor a number of bytes: write best = 0 for a number that is 0 \
       until the program sets it, or best = { bytes = 4 } for as many as 4 bytes" );
    ( "a real number", [ value "best" ], "[store]\nbest = 0.5\n",
      "p.toml:2:1: [store] best is neither a whole number nor a number of bytes: write best = 0 for a number that is 0 \
       until the program sets it, or best = { bytes = 4 } for as many as 4 bytes" );
    ( "a number that no int is", [ value "best" ], "[store]\nbest = 2147483648\n",
      "p.toml:2:1: [store] best is not from -2147483648 to 2147483647" );
    ( "no table", [ value "best" ], "store = 0\n",
      "p.toml:1:1: store is not a table: write [store] and under it a line for each value, as in best = 0" );
    ( "a number too many", List.map value many, "[store]\n" ^ lines many,
      "p.toml:19:1: [store] v17 does not fit: a board keeps 244 bytes for a program, where a number takes 14 and a \
       value of bytes 10 more than its most, and the lines of the file take 252: leave lines out" );
    ( "bytes past the room", [ value "best"; bytes "saved"; bytes "seen" ],
      "[store]\nbest = 0\nsaved = { bytes = 200 }\nseen = { bytes = 11 }\n",
      "p.toml:4:1: [store] seen does not fit: a board keeps 244 bytes for a program, where a number takes 14 and a \
       value of bytes 10 more than its most, and the lines of the file take 245: leave lines out, or state fewer bytes" );
    ( "no bytes at all", [ bytes "saved" ], "[store]\nsaved = { bytes = 0 }\n",
      "p.toml:2:11: [store] saved bytes is not from 1 to 234" );
    ( "more bytes than a board keeps", [ bytes "saved" ], "[store]\nsaved = { bytes = 235 }\n",
      "p.toml:2:11: [store] saved bytes is not from 1 to 234" );
    ( "a line that states no bytes", [ bytes "saved" ], "[store]\nsaved = {}\n",
      "p.toml:2:1: [store] saved states no bytes, the most that the value can have: write saved = { bytes = 4 }, or as \
       many as it needs" );
    ( "first bytes", [ bytes "saved" ], "[store]\nsaved = { bytes = 3, first = [0] }\n",
      "p.toml:2:22: [store] saved first: a line of bytes has no such key, only bytes" );
    ( "a number taken as bytes", [ bytes "saved" ], "[store]\nsaved = 0\n",
      "p.toml:2:1: [store] saved: the entry of the class main takes saved as a Store.bytes, and the line makes it a \
       Store.number: write saved = { bytes = 4 }, or take it as a Store.number" );
    ( "bytes taken as a number", [ value "best" ], "[store]\nbest = { bytes = 4 }\n",
      "p.toml:2:1: [store] best: the entry of the class main takes best as a Store.number, and the line makes it a \
       Store.bytes: write best = 0, or take it as a Store.bytes" );
    ( "bytes without a line", [ bytes "saved" ], "",
      "p.toml: the entry of the class main takes saved, a Store.bytes, and no line of the project file states it: add \
       [store] and under it saved = { bytes = 4 }" );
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

(* Values of one byte each are the most that a program can have, and one value the longest. *)
let fullest () =
  let names = List.init 22 (Printf.sprintf "v%d") in
  let lines = String.concat "" (List.map (fun name -> name ^ " = { bytes = 1 }\n") names) in
  Alcotest.(check int) "all are asked for" 22
    (List.length (accepted (asked (List.map bytes names) ("[store]\n" ^ lines))))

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
  Alcotest.(check string) "bytes"
    "\n[store]\nsaved = { bytes = 3 }            # kept as lamp/saved\n"
    (listing ~path:"lamp.toml" "[store]\nsaved = { bytes = 3 }\n");
  Alcotest.(check string) "a name that is escaped"
    "\n[store]\nbest = 0                         # kept as a\\010b/best\n"
    (listing ~path:"a\nb.toml" "[store]\nbest = 0\n");
  Alcotest.(check string) "no table" "" (listing "")

let () =
  Alcotest.run ~argv:[| "test_store_lines" |] "store lines"
    [ ("asked", [ Alcotest.test_case "keys" `Quick keys; Alcotest.test_case "requests" `Quick requests;
                  Alcotest.test_case "as many numbers as fit" `Quick most;
                  Alcotest.test_case "as many values as fit" `Quick fullest ]);
      ("refused", Alcotest.test_case "no project file" `Quick without_file :: List.map refusal refusals);
      ("listing", [ Alcotest.test_case "the lines" `Quick listed ]) ]
