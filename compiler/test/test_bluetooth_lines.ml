(* The table [bluetooth] of a project file against the devices that a program takes:
   the identifiers and the packet as the cases of spec/bluetooth have them; what
   the image asks for; each refusal by its whole text, from an accepted file with
   one change; and hostile tables.

   The first argument is the directory of those cases. *)

let kinds = Basis.kinds ()

(* {1 The specification's cases} *)

let cases_dir = Sys.argv.(1)

let case name =
  In_channel.with_open_bin (Filename.concat cases_dir (name ^ ".dl")) In_channel.input_all

(* The strings that the groups of [pattern] match, at each place of [text]. *)
let all_matches pattern ~groups text =
  let pattern = Str.regexp pattern in
  let rec from at =
    match Str.search_forward pattern text at with
    | exception Not_found -> []
    | (_ : int) ->
      let found = List.init groups (fun group -> Str.matched_group (group + 1) text) in
      found :: from (Str.match_end ())
  in
  from 0

let digits bytes =
  String.concat ""
    (List.map (fun c -> Printf.sprintf "%02x" (Char.code c)) (List.of_seq (String.to_seq bytes)))

let identifier_of digits =
  let part at size = String.sub digits at size in
  Option.get
    (Bluetooth_identifier.read
       (String.concat "-" [ part 0 8; part 8 4; part 12 4; part 16 4; part 20 12 ]))

let digested () =
  let is what text expected = Alcotest.(check string) what expected (digits (Sha1.digest text)) in
  is "no bytes" "" "da39a3ee5e6b4b0d3255bfef95601890afd80709";
  is "abc" "abc" "a9993e364706816aba3e25717850c26c9cd0d89d";
  is "two blocks" "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"
    "84983e441c3bd26ebaae4aa1f95129e5e54670f1";
  is "a million bytes" (String.make 1_000_000 'a') "34aa973cd4c4daa4f61eeb2bdbad27316534016f";
  (* The digest of RFC 9562, A.4: the namespace of names of hosts and a name. *)
  is "the name of a host"
    ((Option.get (Bluetooth_identifier.read "6ba7b810-9dad-11d1-80b4-00c04fd430c8") :> string)
    ^ "www.example.com")
    "2ed6657de927468b55e12665a8aea6a22dee3e35"

let readings () =
  let read = all_matches "expected_reading(text: \"\\([^\"]*\\)\", identifier: \"\\([^\"]*\\)\")" ~groups:2 in
  let facts = read (case "identifiers") in
  Alcotest.(check int) "the facts" 16 (List.length facts);
  List.iter
    (function
      | [ text; expected ] ->
        let read = Bluetooth_identifier.read text in
        Alcotest.(check string) text expected
          (match read with Some identifier -> digits (identifier :> string) | None -> "");
        Option.iter
          (fun identifier ->
            Alcotest.(check bool) ("written " ^ text) true
              (Bluetooth_identifier.read (Bluetooth_identifier.written identifier) = read))
          read
      | _ -> assert false)
    facts

let derived () =
  let read =
    all_matches
      "derived(service: \"\\([^\"]*\\)\", characteristic: \"\\([^\"]*\\)\",[ \n]*identifier: \"\\([^\"]*\\)\")"
      ~groups:3
  in
  let facts = read (case "identifiers") in
  Alcotest.(check int) "the facts" 12 (List.length facts);
  List.iter
    (function
      | [ service; name; expected ] ->
        let identifier =
          if name = "" then Bluetooth_identifier.of_service service
          else Bluetooth_identifier.of_characteristic ~service name
        in
        Alcotest.(check string) (service ^ "/" ^ name) expected (digits (identifier :> string))
      | _ -> assert false)
    facts

let kept () =
  let is_kept text place = Bluetooth_identifier.is_kept (Option.get (Bluetooth_identifier.read text)) place in
  let is text ~service ~characteristic =
    Alcotest.(check (pair bool bool)) text (service, characteristic)
      (is_kept text Service, is_kept text Characteristic)
  in
  is "2800" ~service:true ~characteristic:true;
  is "00002803-0000-1000-8000-00805f9b34fb" ~service:true ~characteristic:true;
  is "29FF" ~service:true ~characteristic:true;
  is "2A00" ~service:false ~characteristic:true;
  is "2B2A" ~service:false ~characteristic:true;
  is "1801" ~service:true ~characteristic:false;
  is "27FF" ~service:false ~characteristic:false;
  is "00012800-0000-1000-8000-00805f9b34fb" ~service:false ~characteristic:false;
  (* The parts of the console that is a service of the firmware's own. *)
  is "d31f1672-5e9d-48be-aff0-f1310bc9c494" ~service:true ~characteristic:false;
  is "e4ce624a-4f4d-426a-8632-762efbd317a0" ~service:false ~characteristic:true;
  is "9d502939-c057-4a81-a52b-83e3d839336d" ~service:false ~characteristic:true;
  is "9d502939-c057-4a81-a52b-83e3d839336e" ~service:false ~characteristic:false;
  (* What a message from board to board is sent under. *)
  is "552a6c38-d0ab-45dc-9e35-2019b9e953f3" ~service:true ~characteristic:false;
  is "552a6c38-d0ab-45dc-9e35-2019b9e953f4" ~service:false ~characteristic:false

(* The advertisement that each case expects, as its bytes on the air: the one with
   data of the greatest length, or the one before any where the case has no data.
   A case without lines of its own for it sends the flags alone. *)
let packets () =
  let packet_of text =
    let advertisement =
      all_matches
        "^advertisement(binding: [0-9]+, name: \"[^\"]*\",[^\n]*\n? *listed: \"\\([^\"]*\\)\",[^\n]*\n? *key: \"\\([^\"]*\\)\", bytes: \\([0-9]+\\))"
        ~groups:3 text
    in
    let expected moment =
      List.concat
        (all_matches
           (Printf.sprintf "expected_packet(packet: :advertisement, moment: :%s, bytes: \"\\([^\"]*\\)\")" moment)
           ~groups:1 text)
    in
    let stated =
      match advertisement with [] -> Some ("", "", "0") | [ [ listed; key; bytes ] ] -> Some (listed, key, bytes) | _ -> None
    in
    match (stated, expected "full" @ expected "empty") with
    | Some (listed, key, bytes), packet_bytes :: _ ->
      let services =
        all_matches "characteristic(binding: [0-9]+, service: \"\\([^\"]*\\)\"" ~groups:1 text
      in
      let count = String.length listed / 32 in
      let key =
        match String.length key with
        | 0 -> None
        | 4 -> Some (Bluetooth_advertisement.Company (int_of_string ("0x" ^ key)))
        | _ -> Some (Identifier (identifier_of key))
      in
      let packet : Bluetooth_advertisement.t =
        { services = List.map identifier_of (List.concat services);
          listed = List.init count (fun at -> identifier_of (String.sub listed (32 * at) 32));
          data = Option.map (fun key -> (key, int_of_string bytes)) key }
      in
      Some (packet, packet_bytes)
    | Some _, [] | None, _ -> None
  in
  let held name =
    match packet_of (case name) with
    | None -> 0
    | Some (packet, expected) ->
      let sent ((field, content) as whole) =
        let code = (Bluetooth.packet_field_info field).code in
        let bytes = Printf.sprintf "%c%c%s" (Char.chr (1 + String.length content)) (Char.chr code) content in
        Alcotest.(check int) "the bytes of a field" (String.length bytes)
          (Bluetooth_advertisement.field_bytes whole);
        digits bytes
      in
      Alcotest.(check string) name expected
        (String.concat "" (List.map sent (Bluetooth_advertisement.fields packet)));
      1
  in
  let names = List.map Filename.remove_extension (List.sort compare (Array.to_list (Sys.readdir cases_dir))) in
  let count = List.fold_left (fun sum name -> sum + held name) 0 names in
  Alcotest.(check int) "the cases" 12 count

(* {1 What is asked} *)

let characteristic field : Process_entry.device = { field; kind = "Bluetooth.characteristic" }
let advertisement field : Process_entry.device = { field; kind = "Bluetooth.advertisement" }
let pin field : Process_entry.device = { field; kind = "Pin.output" }

(* What a file asks for, and its settings, of a program whose one entry takes
   [devices]. *)
let asked devices text =
  Result.bind (Manifest.read ~path:"p.toml" text) (fun manifest ->
      Result.map
        (fun requests -> (requests, Project_needs.settings manifest ~kinds))
        (Project_needs.requests manifest ~kinds [ devices ]))

let number number = Container.Number number
let text text = Container.Text text
let bytes digits = text (identifier_of digits :> string)
let request values : Container.request = { device = "BLUETOOTH"; values; end_policy = 1 }

(* The parameters are bytes, description, first, identifier, notify, place, read,
   service and write. *)
let of_characteristic ?(first = "") ?(place = 0) name ~length ~service ~identifier (read, write, notify) =
  let flag flag = number (if flag then 1L else 0L) in
  ( name,
    request
      [ number (Int64.of_int length); text name; text first; bytes identifier; flag notify; number (Int64.of_int place); flag read;
        bytes service; flag write ] )

(* The parameters are bytes, key, listed and name. *)
let of_advertisement ~name ~listed ~key ~length =
  request [ number (Int64.of_int length); text key; text listed; text name ]

let lamp_service = "321630de24e15ba1918fd611654781c7"
let brightness = "c329853705375a12836bd7fdfc04564a"
let lamp_lines = "[bluetooth.service.lamp]\nbrightness = { bytes = 1, phone = [\"read\", \"write\"] }\n"
let lamp = "[bluetooth]\nname = \"My lamp\"\n" ^ lamp_lines

let brightness_asked =
  of_characteristic "brightness" ~length:1 ~service:lamp_service ~identifier:brightness (true, true, false)

let short digits = "0000" ^ digits ^ "00001000800000805f9b34fb"

let asks () =
  let is what devices text requests settings =
    match asked devices text with
    | Error { Toml_table.text = reason; _ } -> Alcotest.failf "%s: %s" what reason
    | Ok (got, set) ->
      Alcotest.(check bool) (what ^ ": the requests") true (got = requests);
      Alcotest.(check bool) (what ^ ": the settings") true
        (List.map (fun (need : Container.need) -> (need.name, Option.get need.request)) set = settings)
  in
  let setting ~name ~listed =
    [ ("advertisement", of_advertisement ~name ~listed ~key:"" ~length:0) ]
  in
  is "the lamp" [ characteristic "brightness" ] lamp [ brightness_asked ] (setting ~name:"My lamp" ~listed:"");
  is "a lamp without a name" [ characteristic "brightness" ] lamp_lines [ brightness_asked ] [];
  is "an empty name" [ characteristic "brightness" ] ("[bluetooth]\nname = \"\"\n" ^ lamp_lines)
    [ brightness_asked ] [];
  is "a name alone" [] "[bluetooth]\nname = \"L\xc3\xa4mpli\"" [] (setting ~name:"L\xc3\xa4mpli" ~listed:"");
  is "nothing" [] "[bluetooth]\n" [] [];
  is "the sensor" [ characteristic "temperature" ]
    "[bluetooth.service.thermometer]\ntemperature = { bytes = 2, phone = [\"notify\", \"read\"] }"
    [ of_characteristic "temperature" ~length:2 ~service:"dcf961d954e5519c9e947ede0a0676ca"
        ~identifier:"ba95ca9b19f3508b9f949840a6c21990" (true, false, true) ]
    [];
  is "the battery" [ characteristic "level" ]
    "[bluetooth.service.battery]\nid = \"180F\"\n\
     level = { id = \"2a19\", bytes = 1, phone = [\"read\"], first = [100] }\n\
     [bluetooth.advertisement]\nservices = [\"battery\"]"
    [ of_characteristic "level" ~length:1 ~service:(short "180f") ~identifier:(short "2a19") ~first:"d"
        (true, false, false) ]
    (setting ~name:"" ~listed:(identifier_of (short "180f") :> string));
  let reading ~key text =
    is "the reading" [ advertisement "reading" ] text
      [ ("reading", of_advertisement ~name:"Porch" ~listed:"" ~key ~length:2) ]
      []
  in
  let porch line = "[bluetooth]\nname = \"Porch\"\n[bluetooth.advertisement]\nreading = " ^ line in
  reading (porch "{ bytes = 2 }") ~key:(identifier_of "d72681eb1c235315a7be7a7596be08c5" :> string);
  reading (porch "{ bytes = 2, id = \"FCD2\" }") ~key:(identifier_of (short "fcd2") :> string);
  reading (porch "{ bytes = 2, company = 0x0059 }") ~key:"\x00\x59";
  is "a list beside data" [ characteristic "brightness"; advertisement "r" ]
    (lamp ^ "[bluetooth.advertisement]\nservices = [\"lamp\"]\nr = { bytes = 6, company = 1 }")
    [ brightness_asked;
      ( "r",
        of_advertisement ~name:"My lamp" ~listed:(identifier_of lamp_service :> string) ~key:"\x00\x01" ~length:6 ) ]
    [];
  (* Two services, whose lines are numbered each for itself, and a pin beside. *)
  is "places"
    [ characteristic "b"; pin "led"; characteristic "a"; characteristic "c" ]
    "[devices]\nled = \"LED1\"\n[bluetooth.service.lamp]\na = { bytes = 20, phone = [\"write\"] }\n\
     id = \"FFF0\"\nb = { bytes = 1, phone = [\"read\"], id = \"FFF1\" }\n[bluetooth.service.remote]\n\
     c = { bytes = 1, phone = [\"read\"], id = \"FFF1\" }"
    [ of_characteristic "b" ~length:1 ~service:(short "fff0") ~identifier:(short "fff1") ~place:1
        (true, false, false);
      ( "a",
        snd
          (of_characteristic "a" ~length:20 ~service:(short "fff0")
             ~identifier:(digits (Bluetooth_identifier.of_characteristic ~service:"lamp" "a" :> string))
             (false, true, false)) );
      of_characteristic "c" ~length:1 ~service:"5990f64188545bacb6e3272433379130"
        ~identifier:(short "fff1") (true, false, false);
      ("led", { device = "LED1"; values = []; end_policy = 4 }) ]
    []

(* A length, a first value and what a phone may do change no identifier; a name
   changes the service's and its characteristics'. *)
let identified () =
  let identifiers text devices =
    match asked devices text with
    | Error { Toml_table.text = reason; _ } -> Alcotest.fail reason
    | Ok (requests, _) ->
      List.map (fun (_, ({ values; _ } : Container.request)) -> (List.nth values 7, List.nth values 3)) requests
  in
  let of_line header line = identifiers (header ^ "\nbrightness = " ^ line) [ characteristic "brightness" ] in
  let lamp = of_line "[bluetooth.service.lamp]" "{ bytes = 1, phone = [\"read\"] }" in
  Alcotest.(check bool) "another length" true
    (lamp = of_line "[bluetooth.service.lamp]" "{ bytes = 9, phone = [\"notify\"], first = [1] }");
  match (lamp, of_line "[bluetooth.service.lantern]" "{ bytes = 1, phone = [\"read\"] }") with
  | [ (service, own) ], [ (other_service, other_own) ] ->
    Alcotest.(check bool) "another name" true (service <> other_service && own <> other_own)
  | _ -> Alcotest.fail "one characteristic each"

(* The list and the data share 28 bytes. *)
let fitting =
  [ ("data under a name", "[bluetooth.advertisement]\nr = { bytes = 10 }");
    ("data under a short identifier", "[bluetooth.advertisement]\nr = { bytes = 24, id = \"FCD2\" }");
    ("data of a company", "[bluetooth.advertisement]\nr = { bytes = 24, company = 1 }");
    ( "a list beside data",
      lamp_lines ^ "[bluetooth.advertisement]\nservices = [\"lamp\"]\nr = { bytes = 6, company = 1 }" ) ]

let fits () =
  List.iter
    (fun (what, text) ->
      let is_lamp = String.starts_with ~prefix:lamp_lines text in
      let devices = advertisement "r" :: (if is_lamp then [ characteristic "brightness" ] else []) in
      Alcotest.(check bool) what true (Result.is_ok (asked devices text)))
    fitting

(* The longest list, each service with an identifier of two bytes on the air, and
   one more. *)
let longest_list () =
  let listed count =
    let numbers = List.init count Fun.id in
    let service n =
      Printf.sprintf "[bluetooth.service.s%d]\nid = \"FF%02X\"\nc%d = { bytes = 1, phone = [\"read\"] }\n" n n n
    in
    let name n = Printf.sprintf "\"s%d\"" n in
    asked
      (List.map (fun n -> characteristic (Printf.sprintf "c%d" n)) numbers)
      (String.concat "" (List.map service numbers)
      ^ "[bluetooth.advertisement]\nservices = [" ^ String.concat ", " (List.map name numbers) ^ "]")
  in
  let expected = String.concat "" (List.init 13 (fun n -> (identifier_of (short (Printf.sprintf "ff%02x" n)) :> string))) in
  (match listed 13 with
  | Ok (_, [ { request = Some request; _ } ]) ->
    Alcotest.(check bool) "13 services" true
      (request = of_advertisement ~name:"" ~listed:expected ~key:"" ~length:0)
  | Ok _ | Error _ -> Alcotest.fail "one setting");
  Alcotest.(check bool) "14 services" true (Result.is_error (listed 14))

(* {1 Refusals} *)

let rights = "\"notify\", \"read\" and \"write\""
let good = "b = { bytes = 1, phone = [\"read\"] }"
let in_lamp line = "[bluetooth.service.lamp]\n" ^ line
let advertised lines = "[bluetooth.advertisement]\n" ^ lines
let lamp_at place = "p.toml:" ^ place ^ ": [bluetooth.service.lamp] "
let advertisement_at place = "p.toml:" ^ place ^ ": [bluetooth.advertisement] "
let lamp_id = "321630de-24e1-5ba1-918f-d611654781c7"

let no_identifier shown derived =
  "id: \"" ^ shown
  ^ "\" is no identifier: write the four hexadecimal digits of one of Bluetooth's own, as in \"180F\", or \
     the 36 characters of a long one, or remove the line, and the build derives " ^ derived
  ^ " from the name"

let refusals =
  [ ("the table is a value", "bluetooth = 1", "p.toml:1:1: bluetooth is not a table: write [bluetooth] and its lines under it");
    ( "a key of no meaning", "[bluetooth]\npower = 4",
      "p.toml:2:1: [bluetooth] power: the table has no such key, only name, service and advertisement" );
    ("a name that is a number", "[bluetooth]\nname = 4", "p.toml:2:1: [bluetooth] name is not a string");
    ( "a name of 30 bytes", "[bluetooth]\nname = \"" ^ String.make 28 'x' ^ "\xc3\xa4\"",
      "p.toml:2:1: [bluetooth] name has 30 bytes, and an answer to a scan has room for 29: write a shorter one" );
    ( "a name with a zero byte", "[bluetooth]\nname = \"My\\u0000lamp\"",
      "p.toml:2:1: [bluetooth] name has a zero byte, at which a name ends: write it without one" );
    ( "a name that is not text", "[bluetooth]\nname = \"\xff\"",
      "p.toml: not TOML: malformed UTF-8 character on line 2 (column 0 within the string or comment)" );
    ( "a name that spells no text", "[bluetooth]\nname = \"\\uD800\"",
      "p.toml:2:9: not TOML: \\\\uD800 is not a valid UTF-8 character escape" );
    ( "services that are a value", "[bluetooth]\nservice = \"lamp\"",
      "p.toml:2:1: [bluetooth] service is not a table: write [bluetooth.service] and its lines under it" );
    ( "a service that is a value", "[bluetooth.service]\nlamp = 1",
      "p.toml:2:1: [bluetooth.service] lamp: a service is a table: write [bluetooth.service.lamp] and its lines \
       under it" );
    ( "a service's name with the separator", "[bluetooth.service.\"a/b\"]\n" ^ good,
      "p.toml:1:1: [bluetooth.service] a/b: the name of a service has no / in it, which stands between the names \
       of a service and of a characteristic where an identifier is derived from them: write a name without it" );
    ( "another statement of a service", in_lamp ("uuid = \"180F\"\n" ^ good),
      lamp_at "2:1"
      ^ "uuid: of a service only id is stated so, and a characteristic is a table: write uuid = { bytes = 1, \
         phone = [\"read\"] }" );
    ( "a characteristic called id", in_lamp "id = { bytes = 1, phone = [\"read\"] }",
      lamp_at "2:1"
      ^ "id: the key is the identifier of the service, so no characteristic has the name: write another name" );
    ("an identifier of neither form", in_lamp "id = \"0x180F\"", lamp_at "2:1" ^ no_identifier "0x180F" lamp_id);
    ( "an identifier with a control character", in_lamp "id = \"\\u001b[2J\"",
      lamp_at "2:1" ^ no_identifier "\\027[2J" lamp_id );
    ("an identifier that is a number", in_lamp "id = 1800", lamp_at "2:1" ^ "id is not a string");
    ( "a service of the firmware's", in_lamp "id = \"1801\"",
      lamp_at "2:1"
      ^ "id: the firmware keeps 1801 for what it serves itself, so no line of a service or of data states it: \
         write another, or remove the line, and the build derives " ^ lamp_id ^ " from the name" );
    ( "a kept identifier in its long form",
      in_lamp "b = { bytes = 1, phone = [\"read\"], id = \"00002803-0000-1000-8000-00805F9B34FB\" }",
      lamp_at "2:36"
      ^ "b id: the firmware keeps 2803 for what it serves itself, so no line of a characteristic states it: write \
         another, or remove the line, and the build derives "
      ^ Bluetooth_identifier.written (Bluetooth_identifier.of_characteristic ~service:"lamp" "b")
      ^ " from the name" );
    ( "no bytes", in_lamp "b = { phone = [\"read\"] }",
      lamp_at "2:1"
      ^ "b states no bytes, the most bytes of its value, which has no default: add bytes = 1, or as many as it \
         needs up to 20" );
    ( "no phone", in_lamp "b = { bytes = 1 }",
      lamp_at "2:1"
      ^ "b states no phone, what a phone may do with it, which has no default: add phone = [\"read\"], or of "
      ^ rights ^ " those that it may" );
    ("a value of no bytes", in_lamp "b = { bytes = 0, phone = [\"read\"] }", lamp_at "2:7" ^ "b bytes is not from 1 to 20");
    ("a value of 21 bytes", in_lamp "b = { bytes = 21, phone = [\"read\"] }", lamp_at "2:7" ^ "b bytes is not from 1 to 20");
    ( "a phone that may nothing", in_lamp "b = { bytes = 1, phone = [] }",
      lamp_at "2:18" ^ "b phone is empty, so a phone may do nothing: write of " ^ rights ^ " those that it may" );
    ( "another word of phone", in_lamp "b = { bytes = 1, phone = [\"read\", \"indicate\"] }",
      lamp_at "2:18" ^ "b phone: \"indicate\" is nothing that a phone may do: write of " ^ rights ^ " those that it may" );
    ("a word for the list", in_lamp "b = { bytes = 1, phone = \"read\" }", lamp_at "2:18" ^ "b phone is not an array of strings");
    ( "a first value that is too long", in_lamp "b = { bytes = 1, phone = [\"read\"], first = [1, 2] }",
      lamp_at "2:36" ^ "b first has 2 bytes, and the value has at most 1: write fewer, or raise bytes" );
    ( "a first value of no bytes", in_lamp "b = { bytes = 1, phone = [\"read\"], first = [256] }",
      lamp_at "2:36" ^ "b first is not an array of bytes, each a number from 0 to 255: write it as in first = [100]" );
    ( "another key of a characteristic", in_lamp "b = { bytes = 1, phone = [\"read\"], access = \"open\" }",
      lamp_at "2:36" ^ "b access: a characteristic has no such key, only bytes, phone, id and first" );
    ( "a characteristic's name of 33 bytes", in_lamp (String.make 33 'b' ^ " = { bytes = 1, phone = [\"read\"] }"),
      lamp_at "2:1" ^ String.make 33 'b'
      ^ ": the name of a characteristic is also its description on the air, which has at most 32 bytes, and this one \
         has 33: write a shorter name here and in the program" );
    ( "two characteristics with one identifier",
      in_lamp "b = { bytes = 1, phone = [\"read\"], id = \"2A19\" }\n\
               c = { bytes = 1, phone = [\"read\"], id = \"00002a19-0000-1000-8000-00805f9b34fb\" }",
      lamp_at "3:1" ^ "c has the identifier 2A19, which b has in the same service: write another id for one of the two" );
    ( "two services with one identifier", in_lamp good ^ "\n[bluetooth.service.other]\nid = \"" ^ lamp_id ^ "\"",
      "p.toml:3:1: [bluetooth.service] other has the identifier " ^ lamp_id
      ^ ", which the service lamp has: write another id for one of the two" );
    ( "one name in two services", in_lamp good ^ "\n[bluetooth.service.other]\n" ^ good,
      "p.toml:4:1: [bluetooth.service.other] b: the service lamp has a characteristic of this name too, and a \
       program takes each by its name: write another name for one of the two" );
    ( "a name of [devices]", "[devices]\nb = \"D7\"\n" ^ in_lamp good,
      lamp_at "4:1"
      ^ "b: [devices] has a line of this name too, and a program takes each device by its name: write another name \
         for one of the two" );
    ( "a list that names no service", in_lamp good ^ "\n" ^ advertised "services = [\"lamb\"]",
      advertisement_at "4:1" ^ "services: \"lamb\" is no service of this file: write of \"lamp\"" );
    ( "a list where there is none", advertised "services = [\"lamp\"]",
      advertisement_at "2:1" ^ "services: \"lamp\" is no service of this file, which states none: remove the line" );
    ( "a list of a service without a characteristic",
      "[bluetooth.service.lamp]\n" ^ advertised "services = [\"lamp\"]",
      advertisement_at "3:1"
      ^ "services: the service \"lamp\" has no characteristic, so the board does not have it: add one, or take the \
         service out of the list" );
    ( "a service listed twice", in_lamp good ^ "\n" ^ advertised "services = [\"lamp\", \"lamp\"]",
      advertisement_at "4:1" ^ "services has \"lamp\" twice: remove one of the two" );
    ( "a line of data called services", advertised "services = { bytes = 2 }",
      advertisement_at "2:1"
      ^ "services: the key is the list of the services, so no line of data has the name: write another name" );
    ( "a line of data that is a value", advertised "reading = 2",
      advertisement_at "2:1"
      ^ "reading: only services is stated so, and the line of data is a table: write reading = { bytes = 2 }" );
    ( "two lines of data", advertised "reading = { bytes = 2 }\nother = { bytes = 2 }",
      advertisement_at "3:1" ^ "other: the advertisement has one line of data, and reading is one: remove one of the two" );
    ( "data of no length", advertised "reading = { company = 1 }",
      advertisement_at "2:1"
      ^ "reading states no bytes, the most bytes of the data, which has no default: add bytes = 2, or as many as it \
         needs" );
    ("data of no bytes", advertised "reading = { bytes = 0 }", advertisement_at "2:13" ^ "reading bytes is not from 1 to 24");
    ( "data under both", advertised "reading = { bytes = 2, id = \"FCD2\", company = 1 }",
      advertisement_at "2:37"
      ^ "reading company is stated beside id, and the data goes out under one of the two: remove the other" );
    ( "a company of three bytes", advertised "reading = { bytes = 2, company = 65536 }",
      advertisement_at "2:24" ^ "reading company is not from 0 to 65535" );
    ( "data under a kept identifier", advertised "reading = { bytes = 2, id = \"1800\" }",
      advertisement_at "2:24"
      ^ "reading id: the firmware keeps 1800 for what it serves itself, so no line of a service or of data states it: \
         write another, or remove the line, and the build derives d72681eb-1c23-5315-a7be-7a7596be08c5 from the name" );
    ( "data with a name of [devices]", "[devices]\nled = \"D7\"\n" ^ advertised "led = { bytes = 2 }",
      advertisement_at "4:1"
      ^ "led: [devices] has a line of this name too, and a program takes each device by its name: write another name \
         for one of the two" );
    ( "data with the name of a characteristic", in_lamp good ^ "\n" ^ advertised "b = { bytes = 2 }",
      advertisement_at "4:1"
      ^ "b: a service has a line of this name too, and a program takes each device by its name: write another name \
         for one of the two" );
    ( "data of 11 bytes under a name", advertised "reading = { bytes = 11 }",
      advertisement_at "2:1"
      ^ "reading: the advertisement has 28 bytes for its list and its data, and the file needs 29: reading 29, where \
         each long identifier takes 16: lower the bytes of the data" );
    ( "a list and data of 29 bytes",
      in_lamp good ^ "\n" ^ advertised "services = [\"lamp\"]\nreading = { bytes = 7, company = 1 }",
      advertisement_at "4:1"
      ^ "services: the advertisement has 28 bytes for its list and its data, and the file needs 29: services = \
         [\"lamp\"] 18 and reading 11, where each long identifier takes 16: take a service out of the list, or lower \
         the bytes of the data" );
    ( "two long services",
      in_lamp good ^ "\n[bluetooth.service.other]\nc = { bytes = 1, phone = [\"read\"] }\n"
      ^ advertised "services = [\"lamp\", \"other\"]",
      advertisement_at "6:1"
      ^ "services: the advertisement has 28 bytes for its list and its data, and the file needs 34: services = \
         [\"lamp\", \"other\"] 34, where each long identifier takes 16: take a service out of the list" );
    ( "two long services with the least data",
      in_lamp good ^ "\n[bluetooth.service.other]\nc = { bytes = 1, phone = [\"read\"] }\n"
      ^ advertised "services = [\"lamp\", \"other\"]\nr = { bytes = 1, company = 1 }",
      advertisement_at "6:1"
      ^ "services: the advertisement has 28 bytes for its list and its data, and the file needs 39: services = \
         [\"lamp\", \"other\"] 34 and r 5, where each long identifier takes 16: take a service out of the list" );
    ( "data of 25 bytes under a short identifier", advertised "r = { bytes = 25, id = \"FCD2\" }",
      advertisement_at "2:7" ^ "r bytes is not from 1 to 24" );
    ( "a characteristic that no entry takes", in_lamp good,
      lamp_at "2:1"
      ^ "b: no entry of the program takes a Bluetooth.characteristic of this name: remove the line, or add b : \
         Bluetooth.characteristic to the record of devices that an entry takes" );
    ( "data that no entry takes", advertised "reading = { bytes = 2 }",
      advertisement_at "2:1"
      ^ "reading: no entry of the program takes a Bluetooth.advertisement of this name: remove the line, or add \
         reading : Bluetooth.advertisement to the record of devices that an entry takes" ) ]

(* Those that say what a program takes. *)
let of_program =
  [ ( "a field of another kind", [ pin "b" ], in_lamp good,
      lamp_at "2:1"
      ^ "b: the entry of the class main takes b as a Pin.output, and the line makes it a Bluetooth.characteristic: \
         write another name for one of the two" );
    ( "a characteristic without a line", [ characteristic "b" ], "[[process]]\n[bluetooth]\nname = \"L\"",
      "p.toml:1:1: [[process]] the entry of the class main takes b, a Bluetooth.characteristic, and no line of the \
       project file states it: add [bluetooth.service.NAME] and under it b = { bytes = 1, phone = [\"read\"] }" );
    ( "data without a line", [ advertisement "r" ], "[bluetooth.advertisement]\n",
      advertisement_at "1:1"
      ^ "has no line for r, which the entry of the class main takes as a Bluetooth.advertisement: add r = { bytes = 2 }"
    );
    ( "data without its table", [ advertisement "r" ], "",
      "p.toml: the entry of the class main takes r, a Bluetooth.advertisement, and no line of the project file states \
       it: add [bluetooth.advertisement] and under it r = { bytes = 2 }" );
    ( "a characteristic under [devices]", [ characteristic "b" ], "[devices]\nb = \"BLUETOOTH\"",
      "p.toml:2:1: [devices] b: a Bluetooth.characteristic is stated under [bluetooth.service.NAME]: write b = { \
       bytes = 1, phone = [\"read\"] } there, and remove this line" );
    ( "a name that no field has", [], in_lamp "my-level = { bytes = 1, phone = [\"read\"] }",
      lamp_at "2:1"
      ^ "my-level: no entry of the program takes a Bluetooth.characteristic of this name: remove the line, or write \
         it under a name that a field of a program can have" ) ]

let refusal (what, devices, text, expected) =
  Alcotest.test_case what `Quick (fun () ->
      match asked devices text with
      | Ok _ -> Alcotest.fail "not refused"
      | Error { Toml_table.text = reason; _ } -> Alcotest.(check string) "the line" expected reason)

let without_file () =
  match Project_needs.requests Manifest.none ~kinds [ [ characteristic "b" ] ] with
  | Ok _ -> Alcotest.fail "not refused"
  | Error { Toml_table.text = reason; _ } ->
    Alcotest.(check string) "the line"
      "the entry of the class main takes b, a Bluetooth.characteristic, and no line of the project file states it: \
       write a project file with [bluetooth.service.NAME] and under it b = { bytes = 1, phone = [\"read\"] }"
      reason

(* {1 The listing} *)

let listed () =
  let text =
    "[bluetooth.service.lamp]\nbrightness = { bytes = 2, phone = [\"write\", \"read\"], first = [1, 2] }\n\
     [bluetooth.service.\"a b\"]\nid = \"180F\"\nlevel = { bytes = 1, phone = [\"read\"], id = \"2A19\" }\n\
     [bluetooth.advertisement]\nservices = [\"a b\"]\nr = { bytes = 2, company = 89 }\n[bluetooth]\n\
     name = \"L\xc3\xa4mp \\\"\\\\\\u001b\""
  in
  let listing text =
    match Manifest.read ~path:"p.toml" text with
    | Ok manifest -> Bluetooth_needs.listing manifest.bluetooth
    | Error { Toml_table.text = reason; _ } -> Alcotest.fail reason
  in
  let line text origin = Printf.sprintf "%-32s # %s\n" text origin in
  let expected =
    "\n[bluetooth]\n"
    ^ line "name = \"L\\u00E4mp \\\"\\\\\\u001B\"" "stated"
    ^ "\n[bluetooth.service.lamp]\n"
    ^ line ("id = \"" ^ lamp_id ^ "\"") "id derived from the name"
    ^ line
        "brightness = { id = \"c3298537-0537-5a12-836b-d7fdfc04564a\", bytes = 2, phone = [\"read\", \"write\"], first = [1, 2] }"
        "id derived from the name"
    ^ "\n[bluetooth.service.\"a b\"]\n"
    ^ line "id = \"180F\"" "stated"
    ^ line "level = { id = \"2A19\", bytes = 1, phone = [\"read\"] }" "stated"
    ^ "\n[bluetooth.advertisement]\n"
    ^ line "services = [\"a b\"]" "stated"
    ^ line "r = { company = 0x0059, bytes = 2 }" "stated"
  in
  Alcotest.(check string) "the lines" expected (listing text);
  (* The listing is itself such a table: it lists as it was listed, but for what the
     build derived, which it states. *)
  let strip = Str.global_replace (Str.regexp " *#[^\n]*") "" in
  Alcotest.(check string) "read back" (strip expected) (strip (listing expected));
  Alcotest.(check string) "no table" "" (listing "")

(* {1 Hostile tables} *)

module Gen = QCheck2.Gen

let words =
  [ "["; "]"; "{"; "}"; "="; "."; ","; "\n"; "\n"; "\""; "'"; "\\"; "#"; "b"; "r"; "id"; "bytes"; "phone"; "first";
    "company"; "services"; "service"; "lamp"; "\"lamp\""; "\"\""; "\"180F\""; "\"2800\""; "\"read\""; "[\"read\"]";
    "\"\\u0000\""; "\"\xff\""; "\"a/b\""; "[1]"; "0"; "1"; "-1"; "300"; "true"; "[bluetooth]\n";
    "[bluetooth.service.lamp]\n"; "[bluetooth.service.\"\"]\n"; "[bluetooth.advertisement]\n"; "[[bluetooth]]\n";
    good ^ "\n"; "r = { bytes = 2 }\n"; "\255"; "\000"; " " ]

let table_gen =
  let valid =
    lamp ^ "id = \"180F\"\n" ^ good ^ "\n[bluetooth.advertisement]\nservices = [\"lamp\"]\n"
  in
  Gen.(
    oneof_list [ valid; valid ^ "r = { bytes = 2 }\n" ] >>= fun valid ->
    map (String.concat "") (list_size (int_range 0 10) (oneof_list words)) >>= fun piece ->
    pair (int_range 0 (String.length valid)) (int_range 0 30) >>= fun (at, cut) ->
    let resumed = min (String.length valid) (at + cut) in
    let after = String.sub valid resumed (String.length valid - resumed) in
    oneof_list [ piece; String.sub valid 0 at ^ piece ^ after ])

(* A refusal is a line of printable ASCII, and what is asked for is what each
   parameter of its kind admits. *)
(* The tables that were accepted, those that made a setting apart. *)
let with_setting = ref 0
let with_data = ref 0

let answered text =
  let is_printable c = c >= ' ' && c <= '~' in
  let admits ({ values; _ } : Device_kind.parameter) (value : Container.value) =
    match (values, value) with
    | Flag, Number number -> number = 0L || number = 1L
    | Integers { least; greatest; _ }, Number number -> least <= number && number <= greatest
    | Bytes { least; greatest }, Text text -> least <= String.length text && String.length text <= greatest
    | (Words _ | Pad _), _ | (Flag | Integers _), Text _ | Bytes _, Number _ -> false
  in
  let is_whole kind (request : Container.request) =
    let kind = Device_kind.named kinds kind in
    List.length kind.parameters = List.length request.values
    && List.for_all2 admits kind.parameters request.values
  in
  let lamp = [ characteristic "b"; characteristic "brightness" ] in
  let is_answered devices =
    match asked devices text with
    | Error { Toml_table.text = reason; _ } -> String.starts_with ~prefix:"p.toml:" reason && String.for_all is_printable reason
    | Ok (requests, settings) ->
      incr (if settings = [] then with_data else with_setting);
      List.for_all
        (fun ({ request; _ } : Container.need) -> is_whole "Bluetooth.advertisement" (Option.get request))
        settings
      && List.for_all2
         (fun ({ field; kind } : Process_entry.device) (asked, request) -> field = asked && is_whole kind request)
         devices requests
  in
  is_answered lamp && is_answered (advertisement "r" :: lamp)

let some_accepted () =
  Alcotest.(check bool) (Printf.sprintf "%d and %d" !with_setting !with_data) true
    (!with_setting > 20 && !with_data > 20)

let any_table =
  QCheck_alcotest.to_alcotest
    ~rand:(Random.State.make [| 31 |])
    (QCheck2.Test.make ~name:"any table is answered" ~count:20_000 ~print:String.escaped table_gen answered)

let () =
  let of_file (what, text, expected) = refusal (what, [], text, expected) in
  Alcotest.run ~argv:[| "test_bluetooth_lines" |] "bluetooth lines"
    [ ( "identifiers",
        [ Alcotest.test_case "the digest" `Quick digested;
          Alcotest.test_case "as a line states them" `Quick readings;
          Alcotest.test_case "derived from names" `Quick derived;
          Alcotest.test_case "kept from an image" `Quick kept;
          Alcotest.test_case "of names alone" `Quick identified ] );
      ("the advertisement", [ Alcotest.test_case "the specification's packets" `Quick packets;
                              Alcotest.test_case "what fits" `Quick fits;
                              Alcotest.test_case "the longest list" `Quick longest_list ]);
      ("asked", [ Alcotest.test_case "each request and setting" `Quick asks ]);
      ("refused", List.map of_file refusals @ List.map refusal of_program
                  @ [ Alcotest.test_case "no project file" `Quick without_file ]);
      ("listed", [ Alcotest.test_case "the name and each identifier" `Quick listed ]);
      ("hostile", [ any_table; Alcotest.test_case "some are accepted" `Quick some_accepted ]) ]
