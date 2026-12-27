(* What a newcomer is told of the first mistakes: one slip at a time in the program
   that blinks an LED, and the whole text of the refusal.  And the rule by which one
   name is near another, with names that must get no suggestion. *)

let program ~set ~wait ~again =
  Printf.sprintf
    "fun blink led =\n\
    \  (Pin.%s;\n\
    \   Process.%s\n\
    \   Pin.set (led, false);\n\
    \   %s\n\n\
     fun main ({led : Pin.output}, _) = blink led\n"
    set wait again

let slip ?(set = "set (led, true)") ?(wait = "sleep (Time.fromMilliseconds 250);")
    ?(again = "blink led)") () =
  program ~set ~wait ~again

let told text =
  match Driver.program Driver.chosen ~path:"p.sml" text with
  | Error (Refused refused) -> String.concat "\n" (Driver.texts refused)
  | Error (Internal text) -> Alcotest.failf "internal: %s" text
  | Ok _ -> "nothing"

let mistakes =
  [ ( "a misspelled name of a structure",
      slip ~wait:"slep (Time.fromMilliseconds 250);" (),
      "p.sml:3:4: `Process` has no `slep`: did you mean `Process.sleep`?" );
    ( "a capital",
      slip ~set:"Set (led, true)" (),
      "p.sml:2:4: `Pin` has no `Set`: did you mean `Pin.set`?" );
    ( "a misspelled name in scope",
      slip ~set:"set (led, tru)" (),
      "p.sml:2:18: there is no name `tru` here: did you mean `true`?" );
    ( "a misspelled structure",
      "fun main () = Proces.sleep (Time.fromSeconds 1)\n",
      "p.sml:1:15: there is no structure `Proces` here: did you mean `Process`?" );
    ( "a short structure with another letter, which gets no suggestion",
      slip ~wait:"sleep (Tine.fromMilliseconds 250);" (),
      "p.sml:3:19: there is no structure `Tine` here: a name is declared above the place that uses it"
    );
    ( "a misspelled type",
      "fun f (led : Pin.ouput) = ()\nfun main () = ()\n",
      "p.sml:1:14: `Pin` has no type `ouput`: did you mean `Pin.output`?" );
    ( "a name that a small structure has not",
      slip ~set:"on led" (),
      "p.sml:2:4: `Pin` has no `on`; it has `read` and `set`" );
    ( "a name without its structure",
      slip ~again:"sleep (Time.fromSeconds 1))" (),
      "p.sml:5:4: there is no name `sleep` here; there is `Process.sleep`" );
    ( "a name of many structures",
      "val x = toString 5 fun main () = ()\n",
      "p.sml:1:9: there is no name `toString` here; several structures have one: write the \
       structure's name before it, as in `Int.toString`" );
    ( "a name of another structure",
      slip ~wait:"sleep (Process.fromSeconds 1);" (),
      "p.sml:3:19: `Process` has no `fromSeconds`; there is `Time.fromSeconds`" );
    ( "a name declared below",
      "fun main () = wink ()\nfun wink () = ()\n",
      "p.sml:1:15: there is no name `wink` here: a name is declared above the place that uses it" );
    ( "print",
      "fun main () = print \"hi\"\n",
      "p.sml:1:15: `print` is not offered, since a program on a board has no terminal: it shows \
       what it does with its devices, such as an LED with `Pin.set`" );
    ( "a number for a time",
      slip ~wait:"sleep 250;" (),
      "p.sml:3:18: type mismatch in the argument of a function: expected Time.duration, found int; \
       `Time.fromMicroseconds`, `Time.fromMilliseconds` or `Time.fromSeconds` makes a \
       Time.duration of an int" );
    ( "a point in a whole number",
      slip ~wait:"sleep (Time.fromMilliseconds 2.5);" (),
      "p.sml:3:41: type mismatch in the argument of a function: expected int, found real; an int \
       is a whole number, written without a point; `Real.ceil`, `Real.floor`, `Real.round` or \
       `Real.trunc` makes an int of a real" );
    ( "a whole number for a real",
      "val x = Real.floor 2 fun main () = ()\n",
      "p.sml:1:20: type mismatch in the argument of a function: expected real, found int; a real is \
       written with a point, as 2.0; `Real.fromInt` makes a real of an int" );
    ( "numbers with and without a point",
      "val x = 2 * 0.5 fun main () = ()\n",
      "p.sml:1:9: no type admits both the integer literal at p.sml:1:9 and the float literal at p.sml:1:13; \
       a whole number is written with a point there, as 3.0 for 3" );
    ( "numbers with a point and without",
      "val x = [1.0, 2] fun main () = ()\n",
      "p.sml:1:15: no type admits both the float literal at p.sml:1:10 and this integer literal; a \
       whole number is written with a point there, as 3.0 for 3" );
    ( "whole numbers divided as if they had points",
      "val x = 10 / 4 fun main () = ()\n",
      "p.sml:1:9: no type admits both `/` and the integer literal at p.sml:1:9; a whole number is \
       written with a point there, as 3.0 for 3; `div` divides integers" );
    ( "a name near one in scope that structures have too",
      "fun main sett = set 1\n",
      "p.sml:1:17: there is no name `set` here: did you mean `sett`, `ColorLed.set`, `Pin.set` or \
       `Pwm.set`?" );
    ( "an operator of another language, for which no function is offered",
      "fun main x = x == 1\n",
      "p.sml:1:16: there is no name `==` here" );
    ( "a misspelled constructor",
      "fun smoe x = x fun main x = case x of Smoe y => y | NONE => 1\n",
      "p.sml:1:39: there is no constructor `Smoe` here: did you mean `SOME`?" );
    ( "a function's name in a pattern",
      "fun wrap x = x fun main x = case x of Wrap y => y | NONE => 1\n",
      "p.sml:1:39: there is no constructor `Wrap` here: a name is declared above the place that uses \
       it" );
    ( "a number for a condition",
      "fun main () = if 1 then () else ()\n",
      "p.sml:1:18: type mismatch in the condition of `if`: expected bool, found int; a bool is \
       `true` or `false`, or what a comparison gives, as `n > 0` does" );
    ( "a number for one part of an argument",
      slip ~set:"set (led, 1)" (),
      "p.sml:2:12: type mismatch in the argument of a function: expected Pin.output * bool, found \
       Pin.output * int; a bool is `true` or `false`, or what a comparison gives, as `n > 0` does" );
    ( "a semicolon left out",
      slip ~wait:"sleep (Time.fromMilliseconds 250)" (),
      "p.sml:3:4: what stands here is no function but a value of type unit, and what follows it at \
       4:4 is read as its argument: a `;` is probably missing after it, or, between `let` and \
       `in`, `val _ =` before what follows" );
    ( "an argument too many",
      "val x = Int.abs 2 3 fun main () = ()\n",
      "p.sml:1:9: what stands here is no function but a value of type int, and what follows it at \
       1:19 is read as its argument: a `;` or an operator is missing between the two, or the \
       function takes its values together, as `f (a, b)`" );
    ( "the last parenthesis left out",
      slip ~again:"blink led" (),
      "p.sml:7:1: syntax error: `fun` is not expected here: a `)` is missing, for the `(` at 2:3 is \
       still open" );
    ( "a parenthesis left out within a line",
      "fun main () = if (1 = 1 then () else ()\n",
      "p.sml:1:25: syntax error: `then` is not expected here: a `)` is missing, for the `(` at 1:18 \
       is still open" );
    ( "a bracket of another kind inside",
      "val x = ([1, 2) fun main () = ()\n",
      "p.sml:1:15: syntax error: `)` is not expected here: a `]` is missing, for the `[` at 1:10 is \
       still open" );
    ( "a wrong separator between brackets that are closed",
      "val x = [1; 2] fun main () = ()\n",
      "p.sml:1:11: syntax error: `;` is not expected here" );
    ( "a parenthesis too many",
      slip ~again:"blink led))" (),
      "p.sml:5:14: syntax error: `)` is not expected here" ) ]

let near =
  [ ("slep", [ "sleep" ], [ "sleep" ]);
    ("ture", [ "true"; "false" ], [ "true" ]);
    ("ste", [ "set" ], [ "set" ]); ("slepe", [ "sleep" ], [ "sleep" ]);
    ("Some", [ "SOME"; "NONE" ], [ "SOME" ]);
    ("from_milliseconds", [ "fromMicroseconds"; "fromMilliseconds" ], [ "fromMilliseconds" ]);
    ("button", [ "buttons"; "buttone" ], [ "buttons"; "buttone" ]);
    (* a capital is no edit, so it is nearer than any letter *)
    ("Led", [ "led"; "leds" ], [ "led" ]);
    (* two letters, or one *)
    ("on", [ "one"; "of" ], []); ("x", [ "y" ], []);
    (* a short name with a letter changed is another name *)
    ("get", [ "set"; "let" ], []); ("max", [ "map" ], []); ("rad", [ "red" ], []);
    (* another first letter, other digits, two edits in a middling name *)
    ("right", [ "light" ], []); ("button1", [ "button2"; "button" ], []);
    ("count", [ "const" ], []);
    (* names that people use side by side *)
    ("buttonB", [ "buttonA" ], []); ("motorLeftR", [ "motorLeftL" ], []);
    ("speedx", [ "speedy" ], []); ("pin_on", [ "pin_in" ], []);
    ("buttona", [ "buttonA"; "buttonB" ], [ "buttonA" ]);
    (* as near as many others, and longer than a name is searched for *)
    ("pina", [ "pinab"; "pinac"; "pinad"; "pinae" ], []);
    (String.make 33 'a', [ String.make 34 'a' ], []); ("", [ "a" ], []) ]

(* A source of the largest size is refused in time linear in it: each of these takes
   hours, or minutes, where a bracket or a name is sought anew for each other. *)
let large_sources () =
  let many text = String.concat "" (List.init 150_000 (fun _ -> text)) in
  let opened = many "(" and other = many "[" in
  let is_refused name text =
    let started = Sys.time () in
    let told = told text in
    Alcotest.(check bool) (name ^ " is refused at a place") true
      (String.starts_with ~prefix:"p.sml:1:" told);
    Alcotest.(check bool) (name ^ " in less than 20 seconds") true (Sys.time () -. started < 20.)
  in
  is_refused "brackets closed by another kind" ("val x = " ^ opened ^ "then" ^ many "]");
  let numbered count format = String.concat " " (List.init count format) in
  is_refused "many names of one structure"
    ("structure B = struct "
    ^ numbered 20_000 (Printf.sprintf "val a%d = 1")
    ^ " end "
    ^ numbered 20_000 (Printf.sprintf "structure C%d = B")
    ^ " val x = nothing");
  is_refused "brackets of two kinds" ("val x = " ^ opened ^ other ^ "then" ^ many "]")

let () =
  Alcotest.run "first mistakes"
    [ ( "what the compiler says",
        List.map
          (fun (name, text, expected) ->
            Alcotest.test_case name `Quick (fun () ->
                Alcotest.(check string) text expected (told text)))
          mistakes
        @ [ Alcotest.test_case "large sources" `Quick large_sources ] );
      ( "near names",
        List.map
          (fun (name, candidates, expected) ->
            Alcotest.test_case name `Quick (fun () ->
                Alcotest.(check (list string)) name expected
                  (Near_name.nearest ~name candidates).names))
          near ) ]
