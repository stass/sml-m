(* The [devices] table of a project file against the devices that a program takes:
   what the image asks for, and each refusal by its whole text; then hostile
   tables.  Entries takes the place of a program's typed entries. *)

let kinds_text =
  "structure = \"Bus\"\n\
   [kind.device]\n\
   ends = [\"cancel\"]\n\
   default_end = \"cancel\"\n\
   identity = [\"address\"]\n\
   [kind.device.parameters]\n\
   address = { type = \"u8\", least = 8, greatest = 119 }\n\
   pull = { words = [\"down\", \"none\", \"up\"], default = \"none\" }\n\
   offset = { type = \"i8\", default = -2 }\n\
   fast = { type = \"bool\", default = false }\n\
   [kind.device.operations]\n\
   read = { form = \"call\", price = 1 }\n"

(* A kind of which a request states a string of bytes. *)
let named_text =
  "structure = \"Radio\"\n\
   [kind.name]\n\
   ends = [\"clear\"]\n\
   default_end = \"clear\"\n\
   parameters = { channel = { type = \"u8\" }, text = { type = \"bytes\", least = 0, greatest = 29 } }\n\
   operations = { clear = { form = \"call\", price = 1 } }\n"

(* A kind told apart by the pad that a line names. *)
let part_text =
  "structure = \"Part\"\n\
   [kind.device]\n\
   ends = [\"finish\"]\n\
   default_end = \"finish\"\n\
   identity = [\"select\"]\n\
   parameters = { select = { type = \"pad\", end = \"high\" }, mode = { type = \"u8\", greatest = 3, \
   default = 0 } }\n\
   operations = { probe = { form = \"call\", price = 1 } }\n"

(* A kind with a pad that a line may leave out. *)
let wire_text =
  "structure = \"Wire\"\n\
   [kind.line]\n\
   ends = [\"finish\"]\n\
   default_end = \"finish\"\n\
   identity = [\"line\"]\n\
   parameters = { line = { type = \"pad\", end = \"release\", pull = \"up\" }, trigger = { type = \"pad\", \
   end = \"low\", optional = true } }\n\
   operations = { probe = { form = \"call\", price = 1 } }\n"

let kinds =
  match
    Kinds.with_product
      [ ("bus.toml", kinds_text); ("radio.toml", named_text); ("part.toml", part_text); ("wire.toml", wire_text) ]
  with
  | Ok kinds -> kinds
  | Error reason -> failwith reason

let device kind field : Process_entry.device = { field; kind }
let pin = device "Pin.output"
let bus = device "Bus.device"
let part = device "Part.device"

(* The line that a refusal of the device x of that kind says to write. *)
let part_line =
  "write x = { at = \"NAME\", select = \"SELECT\" }, where NAME is the name that the board prints beside \
   it, such as D7 or I2C0, and SELECT is such a name of the output pin that is wired to it"

let wires = [ ("a", [ device "Wire.line" "w" ]) ]

(* What a line that leaves the pad out is shown as; and one whose pad is refused. *)
let wire_line =
  "write w = { at = \"NAME\", line = \"LINE\" }, where NAME is the name that the board prints beside it, \
   such as D7 or I2C0, and LINE is such a name of the output pin that is wired to it"

let trigger_line =
  "write w = { at = \"NAME\", line = \"LINE\", trigger = \"TRIGGER\" }, where NAME is the name that the \
   board prints beside it, such as D7 or I2C0, and LINE is such a name of the output pin that is wired to \
   it, and TRIGGER is such a name of the output pin that is wired to it, or leave trigger out where the \
   part has no such wire"

let unprinted = " is no name that a board prints, which has 1 to 31 letters, digits and marks of ASCII and no blank: "

let radio_refusal at =
  at ^ ": [[process]] the entry of the class a takes a device r of the kind Radio.name, whose parameter \
        text is a string of bytes, which no line of [devices] can state"

let button = device "Pin.input" "button"

(* The devices of the program of examples/dial, a part on an SPI bus and an LED. *)
let dial = [ ("main", [ device "Spi.device" "knob"; device "Pwm.output" "led" ]) ]

(* The line that a refusal of the part says to write. *)
let knob_line =
  "write knob = { at = \"NAME\", select = \"SELECT\" }, where NAME is the name that the board prints \
   beside it, such as D7 or I2C0, and SELECT is such a name of the output pin that is wired to it"

(* The devices of a program that measures with a part of two pads and lights a lamp. *)
let sonar = [ ("main", [ device "Pulse.line" "sonar"; pin "lamp" ]) ]

let sonar_line =
  "write sonar = { at = \"NAME\", line = \"LINE\" }, where NAME is the name that the board prints beside \
   it, such as D7 or I2C0, and LINE is such a name of the output pin that is wired to it"

let process name =
  Printf.sprintf
    "[[process]]\nname = \"%s\"\nentry = \"main\"\nstart = 1\nstack_bytes = 1024\n\
     heap_space_bytes = 2048\nscratch_bytes = 0\non_fault = \"stop\"\n"
    name

let app = "[app]\nmax_message_bytes = 48\n"

(* A file of [devices], whose table begins on line 1, and what it asks for. *)
let file classes devices =
  devices ^ app ^ String.concat "" (List.map (fun (name, _) -> process name) classes)

let asked ?(classes = [ ("blink", [ pin "led" ]) ]) devices =
  Result.bind (Manifest.read ~path:"blink.toml" (file classes devices)) (fun manifest ->
      Project_needs.requests manifest ~kinds (List.map snd classes))

let table lines = "[devices]\n" ^ lines ^ "\n"

(* {1 What is asked} *)

let request device numbers : Container.request =
  { device; values = List.map (fun number -> Container.Number number) numbers; end_policy = 1 }

(* A part's parameter is a number of its kind's, written into the request where the
   line leaves it out, or the name of its pad. *)
let part_request values : Container.request =
  { device = "SPI"; values; end_policy = 1 }

(* The example's project file, as it stands: its part's line states neither the clock
   nor its mode, so its image states 1 MHz and mode 0. *)
let the_example () =
  let text = In_channel.with_open_bin "../../examples/dial/dial.toml" In_channel.input_all in
  let requests =
    Result.bind (Manifest.read ~path:"dial.toml" text) (fun manifest ->
        Project_needs.requests manifest ~kinds (List.map snd dial))
  in
  match requests with
  | Error { Toml_table.text = reason; _ } -> Alcotest.fail reason
  | Ok requests ->
      Alcotest.(check bool)
        "the knob's request" true
        (List.assoc "knob" requests = part_request Container.[ Number 0L; Number 1_000_000L; Text "GP17" ])

let asks () =
  let is what ?classes lines expected =
    Alcotest.(check bool) what true (asked ?classes (table lines) = Ok expected)
  in
  (* The end policies of a pin are high, hold, low and release. *)
  let ends end_policy device : Container.request = { device; values = []; end_policy } in
  let released = ends 4 in
  List.iter
    (fun (word, number) ->
      is word (Printf.sprintf "led = { at = \"D7\", end = \"%s\" }" word) [ ("led", ends number "D7") ])
    [ ("high", 1); ("hold", 2); ("low", 3); ("release", 4) ];
  is "each device's own end policy"
    ~classes:[ ("a", [ pin "led"; pin "red"; pin "fan" ]) ]
    "red = { end = \"low\", at = \"D1\" }\nled = \"D2\"\nfan = { at = \"D3\", end = \"hold\" }"
    [ ("red", ends 3 "D1"); ("led", released "D2"); ("fan", ends 2 "D3") ];
  is "a name" "led = \"D7\"" [ ("led", released "D7") ];
  is "a table of the name alone" "led = { at = \"D7\" }" [ ("led", released "D7") ];
  is "a table under a header" "[devices.led]\nat = \"D7\"" [ ("led", released "D7") ];
  is "the longest name" ("led = \"" ^ String.make 31 '~' ^ "\"") [ ("led", released (String.make 31 '~')) ];
  let on_pad select mode : Container.request =
    { device = "SPI"; values = [ Number mode; Text select ]; end_policy = 1 }
  in
  is "a pad by its name"
    ~classes:[ ("a", [ part "x"; part "y" ]) ]
    "x = { at = \"SPI\", select = \"D7\" }\ny = { select = \"D8\", mode = 3, at = \"SPI\" }"
    [ ("x", on_pad "D7" 0L); ("y", on_pad "D8" 3L) ];
  is "a part's own clock and mode" ~classes:dial
    "knob = { at = \"SPI\", mode = 3, select = \"D7\", rate = 4000000 }\nled = \"D5\""
    [ ("knob", part_request Container.[ Number 3L; Number 4_000_000L; Text "D7" ]);
      ("led", released "D5") ];
  is "a timed line with its two pads" ~classes:sonar
    "sonar = { at = \"PULSES\", line = \"GP14\", trigger = \"GP15\" }\nlamp = \"GP16\""
    [ ("sonar", { device = "PULSES"; values = Container.[ Text "GP14"; Text "GP15" ]; end_policy = 1 });
      ("lamp", released "GP16") ];
  is "a timed line that pulses its own pad" ~classes:sonar
    "sonar = { at = \"PULSES\", line = \"GP14\" }\nlamp = \"GP16\""
    [ ("sonar", { device = "PULSES"; values = Container.[ Text "GP14"; Text "" ]; end_policy = 1 });
      ("lamp", released "GP16") ];
  let on_wire line trigger : Container.request =
    { device = "P"; values = [ Text line; Text trigger ]; end_policy = 1 }
  in
  is "an optional pad that is stated" ~classes:wires "w = { at = \"P\", line = \"D2\", trigger = \"D3\" }"
    [ ("w", on_wire "D2" "D3") ];
  is "an optional pad left out, by a name of no bytes" ~classes:wires "w = { at = \"P\", line = \"D2\" }"
    [ ("w", on_wire "D2" "") ];
  let classes = [ ("a", [ bus "x"; bus "y" ]); ("b", [ pin "led'" ]) ] in
  (* The parameters are address, fast, offset and pull, a word by its place among
     down, none and up. *)
  is "parameters and defaults" ~classes
    "x = { address = 8, at = \"I2C0\" }\n\"led'\" = \"D7\"\n\
     y = { at = \"I2C0\", address = 119, pull = \"up\", offset = 127, fast = true }"
    [ ("x", request "I2C0" [ 8L; 0L; -2L; 1L ]); ("led'", released "D7"); ("y", request "I2C0" [ 119L; 1L; 127L; 2L ]) ];
  (* A line that talks both ways: one speed is stated, and one is the kind's. *)
  is "a speed and none"
    ~classes:[ ("a", [ device "Stream.reader" "gps"; device "Stream.writer" "log" ]) ]
    "gps = { at = \"GP5\", baud = 57600 }\nlog = \"GP4\""
    [ ("gps", request "GP5" [ 57600L ]); ("log", request "GP4" [ 9600L ]) ];
  (* A part of a bus that states the clock that it bears, and one that leaves it to the kind. *)
  is "a bus's speed and none"
    ~classes:[ ("a", [ device "I2c.device" "screen"; device "I2c.device" "imu" ]) ]
    "screen = { at = \"I2C\", address = 0x3C, speed = 400000 }\nimu = { at = \"I2C\", address = 0x68 }"
    [ ("screen", request "I2C" [ 0x3CL; 400000L ]); ("imu", request "I2C" [ 0x68L; 100000L ]) ];
  is "one name as two kinds"
    ~classes:[ ("a", [ bus "x"; pin "led" ]) ]
    "led = \"D7\"\nx = { at = \"D7\", address = 8 }"
    [ ("led", released "D7"); ("x", request "D7" [ 8L; 0L; -2L; 1L ]) ];
  Alcotest.(check bool) "no device and no table" true (asked ~classes:[ ("a", []) ] "" = Ok []);
  Alcotest.(check bool) "no device and an empty table" true (asked ~classes:[ ("a", []) ] (table "") = Ok [])

(* {1 Refusals} *)

let where = "where NAME is the name that the board prints beside it, such as D7 or I2C0"
let led_line = "led = \"NAME\", " ^ where
let bus_line = "x = { at = \"NAME\", address = 8 }, " ^ where
let no_end =
  " is not what a Pin.output can do when the app ends: write one of \"high\", \"hold\", \"low\", \"release\""
let one_bus = [ ("a", [ bus "x" ]) ]
let one_line = [ ("a", [ device "Stream.reader" "gps" ]) ]
let no_name name =
  ": \"" ^ name ^ "\" is no name that a board prints, which has 1 to 31 letters, digits and marks of \
   ASCII and no blank: write "

let refusals =
  [ ( "a device that no entry takes", None, table "led = \"D7\"\nlamp = \"D8\"",
      "3:1: [devices] lamp: no entry of the program takes a device of this name, only led (Pin.output)" );
    ( "one of several", Some [ ("a", [ pin "led"; pin "red" ]); ("b", [ bus "x" ]) ], table "  lde = \"D7\"",
      "2:3: [devices] lde: no entry of the program takes a device of this name, only led (Pin.output), \
       red (Pin.output) and x (Bus.device)" );
    ( "a line of a program without devices", Some [ ("a", []) ], table "led = \"D7\"",
      "2:1: [devices] led: no entry of the program takes a device: remove the line" );
    ( "a device without a line", None, table "",
      "1:1: [devices] has no line for led, which the program takes: add " ^ led_line );
    ( "a device whose kind needs a parameter, without a line", Some one_bus, table "",
      "1:1: [devices] has no line for x, which the program takes: add " ^ bus_line );
    ( "a field that stands in quotes, without a line", Some [ ("a", [ pin "led'" ]) ], table "",
      "1:1: [devices] has no line for led', which the program takes: add \"led'\" = \"NAME\", " ^ where );
    ( "no table", None, "",
      "3:1: [[process]] the entry of the class blink takes a device led, and the file has no [devices] \
       table with a key led: add [devices] and under it " ^ led_line );
    ( "no table, for the second class", Some [ ("a", []); ("b", [ pin "led" ]) ], "",
      "11:1: [[process]] the entry of the class b takes a device led, and the file has no [devices] \
       table with a key led: add [devices] and under it " ^ led_line );
    ( "a device whose kind has a string of bytes", Some [ ("a", [ device "Radio.name" "r" ]) ],
      table "r = { at = \"RADIO\", channel = 1, text = \"lamp\" }", radio_refusal "5:1" );
    ( "a pad left out", Some [ ("a", [ part "x" ]) ], table "x = \"SPI\"",
      "2:1: [devices] x states no select, a parameter without a default of Part.device: " ^ part_line );
    ( "a pad that is no text", Some [ ("a", [ part "x" ]) ], table "x = { at = \"SPI\", select = 7 }",
      "2:19: [devices] x select is not the name of a pad: " ^ part_line );
    ( "a pad of no name", Some [ ("a", [ part "x" ]) ], table "x = { at = \"SPI\", select = \"\" }",
      "2:19: [devices] x select: \"\"" ^ unprinted ^ part_line );
    ( "a pad with a blank", Some [ ("a", [ part "x" ]) ], table "x = { at = \"SPI\", select = \"D 7\" }",
      "2:19: [devices] x select: \"D 7\"" ^ unprinted ^ part_line );
    ( "a pad of 32 bytes", Some [ ("a", [ part "x" ]) ],
      table ("x = { at = \"SPI\", select = \"" ^ String.make 32 'a' ^ "\" }"),
      "2:19: [devices] x select: \"" ^ String.make 32 'a' ^ "\"" ^ unprinted ^ part_line );
    ( "two parts with one pad", Some [ ("a", [ part "x"; part "y" ]) ],
      table "x = { at = \"SPI\", select = \"D7\" }\ny = { at = \"SPI\", select = \"D7\", mode = 1 }",
      "3:1: [devices] y: x has the device \"SPI\" already: write another name or another select for one of \
       the two" );
    ( "a part without its select", Some dial, table "knob = \"SPI\"\nled = \"D5\"",
      "2:1: [devices] knob states no select, a parameter without a default of Spi.device: " ^ knob_line );
    ( "a timed line without the pad that it listens to", Some sonar,
      table "sonar = { at = \"PULSES\", trigger = \"GP15\" }\nlamp = \"GP16\"",
      "2:1: [devices] sonar states no line, a parameter without a default of Pulse.line: " ^ sonar_line );
    ( "a pad that must be stated beside one that need not", Some wires,
      table "w = { at = \"P\", trigger = \"D3\" }",
      "2:1: [devices] w states no line, a parameter without a default of Wire.line: " ^ wire_line );
    ( "an optional pad of no name", Some wires, table "w = { at = \"P\", line = \"D2\", trigger = \"\" }",
      "2:30: [devices] w trigger: \"\"" ^ unprinted ^ trigger_line );
    ( "an optional pad that is no text", Some wires, table "w = { at = \"P\", line = \"D2\", trigger = false }",
      "2:30: [devices] w trigger is not the name of a pad: " ^ trigger_line );
    ( "a mode of no number that a data sheet gives", Some dial,
      table "knob = { at = \"SPI\", select = \"D7\", mode = 4 }\nled = \"D5\"",
      "2:37: [devices] knob mode is not from 0 to 3" );
    ( "a part's clock of nothing", Some dial,
      table "knob = { at = \"SPI\", select = \"D7\", rate = 0 }\nled = \"D5\"",
      "2:37: [devices] knob rate is not from 1 to 4294967295" );
    ( "such a device without a table", Some [ ("a", [ device "Radio.name" "r" ]) ], "", radio_refusal "3:1" );
    ("the table is a value", None, "devices = 7\n", "1:1: devices is not a [devices] table");
    ( "a number for a name", None, table "led = 7",
      "2:1: [devices] led is not the name of a device: write " ^ led_line );
    ( "a list for a name", None, table "led = [\n  \"D7\",\n  \"D8\" ]",
      "4:3: [devices] led is not the name of a device: write " ^ led_line );
    ( "a number under at", None, table "led = { at = 7 }",
      "2:9: [devices] led at is not the name of a device: write " ^ led_line );
    ( "a name without its quotes", None, table "led = D7",
      "2:7: not TOML: Malformed key-value pair (missing value?); a value that is text stands in quotes, as \
       in key = \"text\"" );
    ( "a colon after a name", None, table "led : \"D7\"",
      "2:5: not TOML: unexpected character ':'; a key and its value are joined by =, as in key = \"text\""
    );
    ( "a colon after a key in braces", None, table "led = { at : \"D7\" }",
      "2:12: not TOML: unexpected character ':'; a key and its value are joined by =, as in key = \"text\""
    );
    ("a colon after a value", None, table "led = 7 : 8", "2:9: not TOML: unexpected character ':'");
    ("a colon in a list", None, table "led = [1, 2 : 3]", "2:13: not TOML: unexpected character ':'");
    ( "a colon in a list of several lines", None, table "led = [\n2 : 3\n]",
      "3:3: not TOML: unexpected character ':'" );
    ( "a line twice", None, table "led = \"D7\"\nled = \"D8\"",
      "3:1: not TOML: duplicate key 'led' overrides a value of type string with a value of type string: \
       remove one of the two" );
    ( "an unknown parameter of a kind without one", None, table "led = { at = \"D7\", pull = \"up\" }",
      "2:20: [devices] led pull: the line of a Pin.output has no such key, only at and end" );
    ( "an unknown parameter of a serial line", Some one_line,
      table "gps = { at = \"GP5\", baudrate = 57600 }",
      "2:21: [devices] gps baudrate: the line of a Stream.reader has no such key, only at, baud and end" );
    ( "a speed below any", Some one_line, table "gps = { at = \"GP5\", baud = 299 }",
      "2:21: [devices] gps baud is not from 300 to 4000000" );
    ( "a speed above any", Some one_line, table "gps = { baud = 4000001, at = \"GP5\" }",
      "2:9: [devices] gps baud is not from 300 to 4000000" );
    ( "an unknown parameter", Some one_bus, table "x = { at = \"I2C0\", adress = 8 }",
      "2:20: [devices] x adress: the line of a Bus.device has no such key, only at, address, fast, \
       offset, pull and end" );
    ( "an end policy that the kind has not", None, table "led = { at = \"D7\", end = \"off\" }",
      "2:20: [devices] led end" ^ no_end );
    ( "an end policy's number", None, table "led = { at = \"D7\", end = 1 }",
      "2:20: [devices] led end" ^ no_end );
    ( "another kind's end policy", Some one_bus,
      table "x = { at = \"I2C0\", address = 8, end = \"release\" }",
      "2:33: [devices] x end is not what a Bus.device can do when the app ends: write one of \"cancel\"" );
    ( "a table without the name", None, table "led = { }",
      "2:1: [devices] led has no key at, the name of the device: write " ^ led_line );
    ( "a parameter without a value", Some one_bus, table "x = { at = \"I2C0\" }",
      "2:1: [devices] x states no address, a parameter without a default of Bus.device: write " ^ bus_line );
    ( "a name alone for a kind that needs a parameter", Some one_bus, table "x = \"I2C0\"",
      "2:1: [devices] x states no address, a parameter without a default of Bus.device: write " ^ bus_line );
    ( "a button without its pull", Some [ ("a", [ button ]) ], table "button = \"D5\"",
      "2:1: [devices] button states no pull, a parameter without a default of Pin.input: write button = { at = \
       \"NAME\", pull = \"PULL\" }, " ^ where ^ ", and PULL is one of the words down, none and up" );
    ( "a pull that is no word of the three", Some [ ("a", [ button ]) ],
      table "button = { at = \"D5\", pull = \"high\" }",
      "2:23: [devices] button pull: high is none of the words down, none, up" );
    ( "a number out of range", Some one_bus, table "x = { at = \"I2C0\", address = 0x78 }",
      "2:20: [devices] x address is not from 8 to 119" );
    ( "a speed that no bus has",
      Some [ ("a", [ device "I2c.device" "imu" ]) ],
      table "imu = { at = \"I2C\", address = 0x68, speed = 1000000 }",
      "2:37: [devices] imu speed is not from 100000 to 400000" );
    ( "a text for a number", Some one_bus, table "x = { at = \"I2C0\", address = \"8\" }",
      "2:20: [devices] x address is not an integer" );
    ( "a parameter of a field named as it", Some [ ("a", [ bus "address" ]) ],
      table "address = { at = \"I2C0\", address = 300 }",
      "2:26: [devices] address address is not from 8 to 119" );
    ( "a text that is not TOML after one of several lines", None, table "led = \"\"\"\nD7\"\"\"\nx = D7",
      " not TOML: Malformed key-value pair (missing value?)" );
    ( "a word that is none", Some one_bus, table "x = { at = \"I2C0\", address = 8, pull = \"left\" }",
      "2:33: [devices] x pull: left is none of the words down, none, up" );
    ( "a number for a flag", Some one_bus, table "x = { at = \"I2C0\", address = 8, fast = 1 }",
      "2:33: [devices] x fast is not true or false" );
    ( "a pin twice", Some [ ("a", [ pin "led"; pin "lamp" ]) ], table "led = \"D7\"\nlamp = \"D7\"",
      "3:1: [devices] lamp: led has the device \"D7\" already: write another name for one of the two" );
    ( "an address twice on one bus", Some [ ("a", [ bus "x" ]); ("b", [ bus "y" ]) ],
      table "y = { at = \"I2C0\", address = 8 }\nx = { at = \"I2C0\", address = 8, fast = true }",
      "3:1: [devices] x: y has the device \"I2C0\" already: write another name or another address for one \
       of the two" );
    ( "a field of two classes", Some [ ("a", [ pin "led" ]); ("b", [ pin "led" ]) ], table "led = \"D7\"",
      "13:1: [[process]] the entries of the classes a and b both take a device led: each class needs \
       an entry of its own, whose field has a name of its own, so that each has a line of its own" );
    ("an empty name", None, table "led = \"\"", "2:1: [devices] led" ^ no_name "" ^ led_line);
    ( "a name with a control character", None, table "led = \"D7\\u001b[2J\"",
      "2:1: [devices] led" ^ no_name "D7\\027[2J" ^ led_line );
    ( "a name that is not ASCII", None, table "led = \"D\xc3\xa9\"",
      "2:1: [devices] led" ^ no_name "D\\195\\169" ^ led_line );
    ("a name with a blank", None, table "led = \"D 7\"", "2:1: [devices] led" ^ no_name "D 7" ^ led_line);
    ( "a name of 32 characters", None, table ("led = \"" ^ String.make 32 'D' ^ "\""),
      "2:1: [devices] led" ^ no_name (String.make 32 'D') ^ led_line );
    ( "a key with a control character", None, table "\"l\\u001bd\" = \"D7\"",
      "2:1: [devices] l\\027d: no entry of the program takes a device of this name, only led (Pin.output)" )
  ]

let refusal (what, classes, devices, reason) =
  Alcotest.test_case what `Quick (fun () ->
      match asked ?classes devices with
      | Ok _ -> Alcotest.fail "not refused"
      | Error { Toml_table.text = text; _ } -> Alcotest.(check string) "the line" ("blink.toml:" ^ reason) text)

(* {1 Hostile tables} *)

module Gen = QCheck2.Gen

let words =
  [ "["; "]"; "{"; "}"; "="; "."; ","; "\n"; "\n"; "\""; "\"\"\""; "'"; "\\"; "#"; "led"; "x"; "x.at"; "at"; "end"; "\"low\"";
    "address"; "pull"; "fast"; "\"D7\""; "\"I2C0\""; "\"up\""; "\"\\u001b[2J\""; "\"\xc3\xa9\""; "8"; "-1"; "true";
    "led = \"D7\"\n"; "x = { at = \"I2C0\", address = 8 }\n"; "[devices]"; "[devices.x]\n"; "\255"; "\000"; " " ]

let table_gen =
  let valid = "led = { at = \"D7\", end = \"low\" }\nx = { at = \"I2C0\", address = 8, pull = \"up\" }\n" in
  Gen.(
    map (String.concat "") (list_size (int_range 0 10) (oneof_list words)) >>= fun piece ->
    pair (int_range 0 (String.length valid)) (int_range 0 20) >>= fun (at, cut) ->
    let resumed = min (String.length valid) (at + cut) in
    let after = String.sub valid resumed (String.length valid - resumed) in
    oneof_list [ piece; String.sub valid 0 at ^ piece ^ after ])

(* A refusal is a line of printable ASCII with the file's name and a place in the
   text, if any, and what is asked for is what a request can hold, of values that
   the kinds admit. *)
let answered lines =
  let is_printable c = c >= ' ' && c <= '~' in
  let admitted (field, ({ device; values; end_policy } : Container.request)) =
    device <> "" && String.length device <= 31
    && String.for_all (fun c -> c > ' ' && is_printable c) device
    &&
    let numbers =
      List.concat_map (function Container.Number number -> [ number ] | Text _ -> []) values
    in
    List.length numbers = List.length values
    &&
    match (field, numbers) with
    | "led", [] -> end_policy >= 1 && end_policy <= 4
    | "x", [ address; fast; offset; pull ] ->
        end_policy = 1 && address >= 8L && address <= 119L && (fast = 0L || fast = 1L) && offset >= -128L
        && offset <= 127L && pull >= 0L && pull <= 2L
    | _ -> false
  in
  let classes = [ ("a", [ pin "led"; bus "x" ]) ] in
  let is_place line column =
    match List.nth_opt (String.split_on_char '\n' (file classes (table lines))) (line - 1) with
    | Some text -> column >= 1 && column <= String.length text + 1
    | None -> false
  in
  match asked ~classes (table lines) with
  | Error { Toml_table.text = reason; _ } ->
    String.starts_with ~prefix:"blink.toml:" reason && String.for_all is_printable reason
    && (match Scanf.sscanf_opt reason "blink.toml:%u:%u:" (fun line column -> (line, column)) with
       | Some (line, column) -> is_place line column
       | None -> String.starts_with ~prefix:"blink.toml: " reason)
  | Ok requests -> List.length requests = 2 && List.for_all admitted requests

let any_table =
  QCheck_alcotest.to_alcotest
    ~rand:(Random.State.make [| 139 |])
    (QCheck2.Test.make ~name:"any table is answered" ~count:20_000 ~print:String.escaped table_gen answered)

let () =
  Alcotest.run "device table"
    [ ("asked", [ Alcotest.test_case "requests" `Quick asks;
                  Alcotest.test_case "the example of a part on SPI" `Quick the_example ]);
      ("refused", List.map refusal refusals);
      ("hostile", [ any_table ]) ]
