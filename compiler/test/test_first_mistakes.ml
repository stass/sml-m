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
     fun main {led : Pin.output} = blink led\n"
    set wait again

let slip ?(set = "set (led, true)") ?(wait = "sleep (Time.fromMilliseconds 250);")
    ?(again = "blink led)") () =
  program ~set ~wait ~again

let told text =
  match Driver.program Driver.chosen ~path:"p.sml" text with
  | Error (Refused refused) -> String.concat "\n" (Driver.texts refused)
  | Error (Internal text) -> Alcotest.failf "internal: %s" text
  | Ok _ -> "nothing"

(* A program about the two kinds of a light. *)
let lights declaration =
  "datatype light = Red | Green\n" ^ declaration ^ "\nfun main () = ()\n"

let small_letter = "a name for a value begins with a small letter"

(* Where a pattern binds a name and no constructor can stand. *)
let capital name =
  Printf.sprintf
    "`%s` begins with a capital, which is for constructors, and none can stand here: %s" name
    small_letter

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
      "p.sml:1:15: there is no name `wink` here: its declaration is further down, at 2:1, and a name \
       is declared above the place that uses it: move it up, or join the two functions with `and`" );
    ( "a value declared below a function",
      "fun main () = speed\nval speed = 3\n",
      "p.sml:1:15: there is no name `speed` here: its declaration is further down, at 2:1, and a \
       name is declared above the place that uses it: move it up" );
    ( "a type declared below, inside a structure",
      "structure S = struct\n  fun f (x : t) = x\n  type t = int\nend\nfun main () = ()\n",
      "p.sml:2:14: there is no type `t` here: its declaration is further down, at 3:3, and a name \
       is declared above the place that uses it: move it up" );
    ( "a name that nothing declares",
      "fun main () = wink ()\nfun blink () = ()\n",
      "p.sml:1:15: there is no name `wink` here: a name is declared above the place that uses it" );
    ( "print",
      "fun main () = print \"hi\"\n",
      "p.sml:1:15: `print` is not offered, since a program on a board has no terminal: `Log.line` \
       says one line of text, which needs no newline" );
    ( "a number for a time",
      slip ~wait:"sleep 250;" (),
      "p.sml:3:18: type mismatch in the argument of `Process.sleep`: expected Time.duration, found \
       int; `Time.fromMicroseconds`, `Time.fromMilliseconds` or `Time.fromSeconds` makes a \
       Time.duration of an int" );
    ( "a point in a whole number",
      slip ~wait:"sleep (Time.fromMilliseconds 2.5);" (),
      "p.sml:3:41: type mismatch in the argument of `Time.fromMilliseconds`: expected int, found \
       real; an int is a whole number, written without a point; `Real.ceil`, `Real.floor`, \
       `Real.round` or `Real.trunc` makes an int of a real" );
    ( "a whole number for a real",
      "val x = Real.floor 2 fun main () = ()\n",
      "p.sml:1:20: type mismatch in the argument of `Real.floor`: expected real, found int; a real \
       is written with a point, as 2.0; `Real.fromInt` makes a real of an int" );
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
      "p.sml:1:17: there is no name `set` here: did you mean `sett`, `ColorLed.set`, \
       `Light.set`, `Pin.set`, `Pwm.set` or `Store.set`?" );
    ( "a misspelled constructor",
      "fun smoe x = x fun main x = case x of Smoe y => y | NONE => 1\n",
      "p.sml:1:39: there is no constructor `Smoe` here: did you mean `SOME`?" );
    ( "a misspelled constructor in a function's last line",
      lights "fun next Red = Green | next Gren = Red",
      "p.sml:2:29: there is no constructor `Gren` here: did you mean `Green`?" );
    ( "a misspelled constructor in its first line, where the ones behind it would be redundant",
      lights "fun next Gren = Red | next Red = Green",
      "p.sml:2:10: there is no constructor `Gren` here: did you mean `Green`?" );
    ( "a misspelled constructor in a case",
      lights "fun next light = case light of Red => Green | Gren => Red",
      "p.sml:2:47: there is no constructor `Gren` here: did you mean `Green`?" );
    ( "a misspelled constructor in a fn",
      lights "val next = fn Red => Green | Gren => Red",
      "p.sml:2:30: there is no constructor `Gren` here: did you mean `Green`?" );
    ( "a misspelled constructor inside another",
      lights "fun next (SOME Red) = Green | next (SOME Gren) = Red | next NONE = Red",
      "p.sml:2:42: there is no constructor `Gren` here: did you mean `Green`?" );
    ( "a misspelled constructor with a type",
      lights "fun next Red = Green | next (Gren : light) = Red",
      "p.sml:2:30: there is no constructor `Gren` here: did you mean `Green`?" );
    ( "a misspelled constructor before `as`",
      lights "fun next (Gren as Red) = Green | next _ = Red",
      "p.sml:2:11: " ^ capital "Gren" );
    ( "a constructor that its signature gives as a value, before `as`",
      "structure S :> sig type t val Red : t end = struct datatype t = Red end\nopen S\n\
       fun same (Red as light) = light\nfun main () = ()\n",
      "p.sml:3:11: " ^ capital "Red" );
    ( "a function's name with a capital as a pattern",
      "fun F x = x\nfun next F = 1\nfun main () = ()\n",
      "p.sml:2:10: there is no constructor `F` here: " ^ small_letter );
    ( "a misspelled constructor of a structure",
      "structure Light = struct datatype t = Red | Green end\n\
       fun next Light.Red = 1 | next Light.Gren = 2\nfun main () = ()\n",
      "p.sml:2:31: `Light` has no constructor `Gren`: did you mean `Light.Green`?" );
    ( "a constructor whose structure is not written",
      "structure Light = struct datatype t = Red | Green end\n\
       fun next Light.Red = 1 | next Green = 2\nfun main () = ()\n",
      "p.sml:2:31: there is no constructor `Green` here; there is `Light.Green`" );
    ( "a constructor that is declared below",
      "fun next Red = 1 | next _ = 2\ndatatype light = Red | Green\nfun main () = ()\n",
      "p.sml:1:10: there is no constructor `Red` here: its declaration is further down, at 2:1, and \
       a name is declared above the place that uses it: move it up" );
    ( "a constructor of another language",
      "fun get None = 0 | get (SOME n) = n\nfun main () = ()\n",
      "p.sml:1:9: there is no constructor `None` here: did you mean `NONE`?" );
    ( "a value with a capital",
      "val SIZE = 3\nfun main () = ()\n",
      "p.sml:1:5: there is no constructor `SIZE` here: " ^ small_letter );
    ( "a parameter with a capital",
      "fun twice F x = F (F x)\nfun main () = ()\n",
      "p.sml:1:11: there is no constructor `F` here: " ^ small_letter );
    ( "a recursive value with a capital",
      "val rec F = fn 0 => 0 | n => F (n - 1)\nfun main () = ()\n",
      "p.sml:1:9: " ^ capital "F" );
    ( "the value of a `val*` with a capital",
      "fun half x = let val* N = x in Ok (N div 2) end\nfun main () = ()\n",
      "p.sml:1:23: there is no constructor `N` here: " ^ small_letter );
    ( "a record's field with a capital, which its pattern does not rename",
      "fun area {Wide, high} = Wide * high\nfun main () = ()\n",
      "p.sml:1:11: there is no constructor `Wide` here: " ^ small_letter );
    ( "a field of a bit pattern with a capital",
      "fun first <<N:u8, _:bytes>> = SOME N | first _ = NONE\nfun main () = ()\n",
      "p.sml:1:13: " ^ capital "N" );
    ( "the count of a parse with a capital",
      "fun first (b : bytes) = parse b with <<n:u8>> of Done _ => 1 | Need K => K | Bad (_, _) => 0\n\
       fun main () = ()\n",
      "p.sml:1:69: " ^ capital "K" );
    ( "a function and a renamed field with a capital, and a constructor with a small letter",
      "datatype light = red | Green\nfun F red = 1 | F Green = 2\n\
       fun area {Wide = wide, high} = wide * high\nfun main () = ()\n",
      "nothing" );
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
      "p.sml:2:12: type mismatch in the argument of `Pin.set`: expected Pin.output * bool, found \
       Pin.output * int; a bool is `true` or `false`, or what a comparison gives, as `n > 0` \
       does" );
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

(* What a person who knows C, Python or JavaScript types first, and what those
   languages leave unsure. *)
let equality = "equality is written `=`"
let inequality = "inequality is written `<>`"
let both = "`andalso` joins two conditions that must both hold"
let either = "`orelse` joins two conditions of which one must hold"
let changed = "`:=` changes what a `ref` holds, as in `r := !r + 1`"
let comment = "a comment is written `(* ... *)`"
let comment_or_quotient = comment ^ ", and `div` divides integers"
let negative = "the sign of a negative number is `~`, as in `~1`"

let block =
  "`{` opens a record, as in `{x = 1}`; expressions one after another stand in parentheses, as \
   in `(a; b)`"

let declared = "a declaration opens with `val` or `fun`, as in `let val x = 1 in x + 1 end`"
let quotes = "a string stands in double quotes, as `\"a\"`, and a character is written `#\"a\"`"
let unbound at name = Printf.sprintf "p.sml:%s: there is no name `%s` here" at name
let unexpected at token = Printf.sprintf "p.sml:%s: syntax error: %s is not expected here" at token

let top_level =
  "p.sml:1:1: SML/M has no bare top-level expression: write `val _ = e`"

let screen =
  "structure Screen = struct\n\
  \  datatype screen = Screen_at of Pin.output\n\
  \  fun create pin = Screen_at pin\n\
  \  fun print (screen : screen, text : string) = ()\n\
  \  fun word (screen : screen) = \"on\"\n\
   end\n\
   fun main (led : Pin.output, screen : Screen.screen) = "

let mismatch place at ~expected ~found advice =
  Printf.sprintf "p.sml:7:%d: type mismatch in %s: expected %s, found %s%s" at place expected found
    advice

let wrong_argument name = mismatch (Printf.sprintf "the argument of `%s`" name)
let wrong_sides operator = mismatch (Printf.sprintf "the two sides of `%s`" operator)

let arguments =
  let print = wrong_argument "Screen.print" ~expected:"screen * string" in
  let together = "; `Screen.print` takes 2 values together, as in `Screen.print (a, b)`, and " in
  [ ("the device in the place of what is made of it", screen ^ "Screen.print (led, \"a\")\n",
      print 68 ~found:"Pin.output * string"
        "; `Screen.create` makes a screen of a Pin.output");
    ("one value in the place of two", screen ^ "Screen.print \"a\"\n",
      print 68 ~found:"string" (together ^ "only one stands here"));
    ("two values one after the other", screen ^ "Screen.print screen \"a\"\n",
      print 68 ~found:"screen" (together ^ "only one stands here"));
    ("no value in the place of two", screen ^ "Screen.print ()\n",
      print 68 ~found:"unit" (together ^ "none stands here"));
    ("three values in the place of two", screen ^ "Screen.print (screen, 0, \"a\")\n",
      print 68 ~found:"screen * int * string" (together ^ "3 stand here"));
    ("two values that changed places", screen ^ "Screen.print (\"a\", screen)\n",
      print 68 ~found:"string * screen"
        "; the first value and the second value are in each other's place");
    ("a value of a wrong type that nothing makes", screen ^ "Screen.print (3, \"a\")\n",
      print 68 ~found:"int * string" "; the first value is an int, where a screen belongs");
    ("two values in the place of one", screen ^ "Screen.word (screen, 1)\n",
      wrong_argument "Screen.word" 67 ~expected:"screen" ~found:"screen * int"
        "; `Screen.word` takes one value, and 2 stand here");
    ("no value in the place of one", screen ^ "Screen.word ()\n",
      wrong_argument "Screen.word" 67 ~expected:"screen" ~found:"unit"
        "; `Screen.word` takes a value, and `()` is none");
    ("a function without its argument", screen ^ "Log.line Screen.word screen\n",
      wrong_argument "Log.line" 64 ~expected:"string" ~found:"screen -> string"
        "; a function stands here without its argument: write the two in parentheses, as in \
         `Log.line (g x)`");
    ("a call before an operator", screen ^ "Log.line \"a\" ^ Screen.word screen\n",
      wrong_sides "^" 55 ~expected:"string * string" ~found:"unit * string"
        "; `Log.line x ^ y` is read as `(Log.line x) ^ y`: write `Log.line (x ^ y)`");
    ("a text compared with a number", screen ^ "1 = \"a\"\n",
      wrong_sides "=" 55 ~expected:"int * int" ~found:"int * string"
        "; the right side of `=` is a string, where an int belongs");
    ("a wrong value among several, one after the other",
      "fun add a b = a + b + 0\nfun main () = add 1 \"a\"\n",
      "p.sml:2:21: type mismatch in the second argument of `add`: expected int, found string");
    ("the first of several values, one after the other",
      "fun add a b = a + b + 0\nfun main () = add \"a\"\n",
      "p.sml:2:19: type mismatch in the first argument of `add`: expected int, found string");
    ("an argument of what a function gives", "fun f x = not x\nval y = List.hd [f] 1\n",
      "p.sml:2:21: type mismatch in the argument of a function: expected bool, found int; a bool is \
       `true` or `false`, or what a comparison gives, as `n > 0` does");
    ("a function without a name", "fun main () = (fn x => not x) 1\n",
      "p.sml:1:31: type mismatch in the argument of a function: expected bool, found int; a bool is \
       `true` or `false`, or what a comparison gives, as `n > 0` does");
    ("a function that more arguments stand before than are counted",
      "fun f a b c d e g h i j (k : int) = k\nfun main () = f 1 1 1 1 1 1 1 1 1 #\"a\"\n",
      "p.sml:2:35: type mismatch in the argument of a function: expected int, found char");
    ("a function in the place of two values",
      "fun twice (f, x) = f (f x + 0)\nfun inc n = n + 1\nfun main () = twice inc 3\n",
      "p.sml:3:21: type mismatch in the argument of `twice`: expected (int -> int) * int, found \
       int -> int; `twice` takes 2 values together, as in `twice (a, b)`, and only one stands \
       here");
    ("a function among several values", screen ^ "Screen.print (screen, Screen.word)\n",
      print 68 ~found:"screen * (screen -> string)"
        "; the second value is a function that still awaits its argument");
    ("a function whose result does not help",
      "fun beep () = ()\nfun main () = Log.line beep\n",
      "p.sml:2:24: type mismatch in the argument of `Log.line`: expected string, found unit -> \
       unit");
    ("a function that is called and gives a function",
      "fun greet a b = a ^ b\nfun main () = Log.line (greet \"x\")\n",
      "p.sml:2:25: type mismatch in the argument of `Log.line`: expected string, found string -> \
       string; what stands here is a function that still awaits its argument");
    ("a pair for a function of one value after the other",
      "fun add a b = a + b + 0\nfun main () = add (1, 2)\n",
      "p.sml:2:19: type mismatch in the first argument of `add`: expected int, found int * int; \
       `add` takes its values one after the other, as in `add a b`");
    ("a pair for a function of a function and a value, one after the other",
      "fun show n = Log.line (Int.toString n)\nfun main () = List.app (show, [1])\n",
      "p.sml:2:24: type mismatch in the first argument of `List.app`: expected 'a -> unit, found \
       (int -> unit) * int list; `List.app` takes its values one after the other, as in `List.app \
       a b`");
    ("a literal that would fit in the place of the wrong value",
      "fun f (x : i16, y : int) = y\nfun main (n : int) = f (n, 1)\n",
      "p.sml:2:24: type mismatch in the argument of `f`: expected i16 * int, found int * int; \
       `I16.fromInt` makes an i16 of an int");
    ("a call that gives no value",
      "fun beep () = ()\nfun main () = Log.line (beep ())\n",
      "p.sml:2:25: type mismatch in the argument of `Log.line`: expected string, found unit; what \
       stands here gives no value, only `()`");
    ("a call before an operator, of a function that takes no text",
      "fun beep () = ()\nfun main () = beep () ^ \"a\"\n",
      "p.sml:2:15: type mismatch in the two sides of `^`: expected string * string, found unit * \
       string; the left side of `^` is a unit, where a string belongs");
    ("a wrong number inside a pair of pairs",
      "fun move (a : int * int, b : int * int) = 1\nval y = move ((0, 1.5), (3, 4))\nfun main () = ()\n",
      "p.sml:2:14: type mismatch in the argument of `move`: expected (int * int) * (int * int), \
       found (int * real) * (int * int); an int is a whole number, written without a point; \
       `Real.ceil`, `Real.floor`, `Real.round` or `Real.trunc` makes an int of a real");
    ("a structure of the program's own with a name of the Basis",
      "structure Time = struct val a = 1 end\nfun main () = Process.sleep 5\n",
      "p.sml:2:29: type mismatch in the argument of `Process.sleep`: expected Time.duration, found \
       int");
    ("an argument that an earlier call took for two", slip ~set:"set led" (),
      "p.sml:4:12: type mismatch in the argument of `Pin.set`: expected Pin.output * bool, found \
       (Pin.output * bool) * bool; the first value is itself all that the function takes, perhaps \
       since it stands alone in a call above: `Pin.set` takes 2 values together, as in `Pin.set \
       (a, b)`") ]

let other_languages =
  let operator name help = (name, "fun main x = x " ^ name ^ " 1\n", unbound "1:16" name ^ help) in
  [ operator "==" ("; " ^ equality); operator "===" ("; " ^ equality);
    operator "!=" ("; " ^ inequality); operator "!==" ("; " ^ inequality);
    operator "&&" ("; " ^ both); operator "||" ("; " ^ either); operator "or" ("; " ^ either);
    operator "%" "; `mod` gives the remainder of dividing two integers";
    operator "+=" ("; " ^ changed); operator "-=" ("; " ^ changed);
    operator "*=" ("; " ^ changed); operator "//" ("; " ^ comment_or_quotient);
    (* two meanings, or a run that is two operators *)
    operator "++" ""; operator "--" ""; operator "/=" ""; operator "**" ""; operator "&" "";
    operator "=-" "";
    ( "return", "fun main x = return x\n",
      unbound "1:14" "return" ^ "; a function gives the value of its body, with no word for it" );
    ( "a structure's `return`",
      "structure P = struct fun return x = x end\nfun main x = return x\n",
      unbound "2:14" "return" ^ "; there is `P.return`" );
    ( "a name of the program's own",
      "fun == (a, b) = a + b\nfun main x = == (x, true)\n",
      "p.sml:2:17: type mismatch in the argument of `==`: expected int * int, found int * bool; \
       the second value is a bool, where an int belongs" );
    ("a type `==`", "fun main x = case x of == y => 1\n",
      "p.sml:1:24: there is no constructor `==` here");
    ( "`!` of a bool", "fun main () = if !(1 = 2) then 1 else 2\n",
      "p.sml:1:20: type mismatch in the argument of `!`, which reads what a `ref` holds: expected \
       'a ref, found bool; `not` gives the opposite of a bool" );
    ( "`!` of a number", "fun main () = !5\n",
      "p.sml:1:16: type mismatch in the argument of `!`, which reads what a `ref` holds: expected \
       'a ref, found int" );
    ( "a program's own `!`", "fun ! x = not x\nfun main () = !5\n",
      "p.sml:2:16: type mismatch in the argument of `!`: expected bool, found int; a bool is \
       `true` or `false`, or what a comparison gives, as `n > 0` does" );
    ( "`and` of two conditions", "fun main (a, b) = if (a and b) then 1 else 2\n",
      unexpected "1:25" "`and`" ^ "; `and` joins declarations, and " ^ both );
    ( "`and` after `if`", "fun main (a, b) = if a = 1 and b then 1 else 2\n",
      unexpected "1:28" "`and`" ^ "; `and` joins declarations, and " ^ both );
    ( "`and` after a declaration that ended", "fun f (x) = 1;\nand g (x) = 2\n",
      unexpected "2:1" "`and`" );
    ( "`and` after a replication", "val b = (1 = 2) datatype t = datatype u and v = A\n",
      unexpected "1:41" "`and`" );
    ( "`and` in a parenthesis left open", "fun main () = (1 and x = 2\n",
      unexpected "1:18" "`and`" ^ ": a `)` is missing, for the `(` at 1:15 is still open" );
    ( "`and` in a pattern", "fun main (x and y) = 1\n", unexpected "1:13" "`and`" );
    ( "`and` after an operator", "fun f x = x andalso\nand main y = 1\n",
      unexpected "2:1" "`and`" );
    ( "a program's own `!` of a ref", "fun ! r = r := 1\nfun main () = !true\n",
      "p.sml:2:16: type mismatch in the argument of `!`: expected int ref, found bool" );
    ( "strings added", "fun main x = \"a\" + x\n",
      "p.sml:1:14: `+` does not apply to string; `^` joins strings" );
    ( "strings subtracted", "fun main x = \"a\" - x\n",
      "p.sml:1:14: `-` does not apply to string" );
    ("a negative number", "fun main x = x * -1\n", unexpected "1:18" "`-`" ^ "; " ^ negative);
    ("a negative number in a pair", "val x = (1,-1)\n", unexpected "1:12" "`-`" ^ "; " ^ negative);
    ("a minus that ends the text", "val x = -", unexpected "1:9" "`-`");
    ("a minus before a blank", "- val x = 1\n", unexpected "1:1" "`-`");
    ("a negative number in a pattern", "fun main x = case x of -1 => 1 | _ => 2\n",
      unexpected "1:24" "`-`" ^ "; " ^ negative);
    ("a negative name behind an operator", "fun main (x, y) = x * -y\n",
      unexpected "1:23" "`-`" ^ "; " ^ negative);
    ("a minus before a function", "fun main x = -size x\n", unexpected "1:14" "`-`");
    ("a minus before a type", "type t = -int\n", unexpected "1:10" "`-`");
    ("a string in single quotes", "val x = 'on'\n",
      unexpected "1:9" "a type variable" ^ "; " ^ quotes);
    ("a type variable in a wrong place", "val x = 'a\n", unexpected "1:9" "a type variable");
    ("a name without `val`", "let x = 1\n", unexpected "1:5" "an identifier" ^ "; " ^ declared);
    ("a pair without `val`", "let (x, y) = (1, 2)\n", unexpected "1:5" "`(`" ^ "; " ^ declared);
    ("a unit without `val`", "fun main () = let _ = 1 in 2 end\n",
      unexpected "1:19" "`_`" ^ "; " ^ declared) ]

let no_equals at =
  Printf.sprintf ": an `=` is missing, for the `fun` at %s has none, as in `fun f x = x + 1`" at

let field_type = "; a field and its type are joined by `:`, as in `{x : int}`"

let braces_and_comments =
  [ ("a block", "fun main x = {\n  x\n}\n", unexpected "3:1" "`}`" ^ "; " ^ block);
    ( "a block after a condition", "fun main x = if (x) { r := 1; } else ()\n",
      unexpected "1:25" "`:=`" ^ "; " ^ block );
    ( "a body that begins with a structure's name", "fun main x = {\n  Pin.set (x, true)\n}\n",
      unexpected "2:3" "a qualified identifier" ^ "; " ^ block );
    ( "a function's body as a block, which is read as a pattern", "fun main(x) { return x; }\n",
      unexpected "1:22" "an identifier" ^ no_equals "1:1" );
    ("a wrong separator in a pattern", "fun main {led; button} = ()\n",
      unexpected "1:14" "`;`");
    ("a brace left out of a pattern", "fun main ({led) = (Pin.set led; ())\n",
      unexpected "1:15" "`)`" ^ ": a `}` is missing, for the `{` at 1:11 is still open");
    ("a reserved word for a field's name", "val p = {in = 2, out = 3}\n",
      unexpected "1:10" "`in`");
    ("a field as another language writes it", "val x = {a: 1}\n",
      unexpected "1:11" "`:`" ^ "; " ^ block);
    ( "a colon left out of a pattern", "fun main {led Pin.output} = ()\n",
      unexpected "1:15" "a qualified identifier" ^ field_type );
    ("a colon left out of a type", "type t = {a int; b int}\n",
      unexpected "1:13" "an identifier" ^ field_type);
    ( "a colon left out of a type behind a value", "val x = 1 : {a int}\n",
      unexpected "1:16" "an identifier" ^ field_type );
    ("a parenthesis too many after an empty record", "val x = f {} )\n", unexpected "1:14" "`)`");
    ("`then` left out after an empty record", "fun f x = if {} else 1\n",
      unexpected "1:17" "`else`" ^ ": a `then` is missing, for the `if` at 1:11 has none");
    ("a wrong separator in a record", "val x = {a = 1; b = 2}\n", unexpected "1:15" "`;`");
    ("a comment before a program", "// Blink the LED.\nval x = 1\n",
      "p.sml:1:17: a character that starts no token; " ^ comment);
    ("a comment without a stop", "// Blink the LED\nval x = 1\n", top_level ^ "; " ^ comment);
    ("a long comment", "/* Blink, slowly */\nval x = 1\n",
      top_level ^ "; " ^ comment);
    ("a comment of Python", "# Blink the LED: slowly.\nval x = 1\n",
      "p.sml:1:24: a character that starts no token; " ^ comment);
    ("a word that is refused in a comment", "// raise the flag\nval x = 1\n",
      "p.sml:1:4: SML/M has no exceptions, so no `raise`: return `Err` or `NONE` for an \
       expected failure, and apply `General.unreachable ()` in a branch that cannot happen; "
      ^ comment);
    ("a comment behind a declaration", "val x = 1 // one\nval y = 2\n",
      unbound "1:11" "//" ^ "; " ^ comment_or_quotient);
    ("a comment with a comma behind a declaration", "val x = 1 // one, or so\nval y = 2\n",
      unexpected "1:17" "`,`" ^ "; " ^ comment_or_quotient);
    ("a comment of several lines", "val x = 1\n/* Returns\n * (x, -1)\n */\n",
      unexpected "3:8" "`-`" ^ "; " ^ comment);
    ("a comment of several lines that ended", "val x = 1\n/* one\n * two */\nval y = )\n",
      unexpected "4:9" "`)`");
    ("a comment on an earlier line", "val x = 1 // one\nval y = )\n", unexpected "2:9" "`)`");
    ("a comment after the error", "val x = ) // one\n", unexpected "1:9" "`)`");
    ("two slashes in a string", "val x = (\"//\", ))\n", unexpected "1:16" "`)`");
    ("a program's own `//`", "fun // (a, b) = a div b\nval x = // (4, 2))\n",
      unexpected "2:18" "`)`");
    ("a field that is selected", "#1 (2, 3)\n", top_level);
    ("a field selected within a line", "val x = # a r )\n", unexpected "1:15" "`)`") ]

(* A structure where a type belongs: its types, and which of them a program is handed. *)
let structures_as_types =
  [ ("a structure of devices", "fun main {led : Pin} = ()\n",
      "p.sml:1:17: there is no type `Pin` here: `Pin` is a structure, and its types are `Pin.input` \
       and `Pin.output`");
    ("a structure with one device",
      "structure Lamp = struct type lamp = Pin.output type level = int end\nfun f (x : Lamp) = x\n",
      "p.sml:2:12: there is no type `Lamp` here: `Lamp` is a structure, and its types are \
       `Lamp.lamp` and `Lamp.level`, of which `Lamp.lamp` is a device");
    ("a structure of one type", "structure S = struct type t = int end\nfun f (x : S) = x\n",
      "p.sml:2:12: there is no type `S` here: `S` is a structure, and its type is `S.t`");
    ("a structure of no type", "structure S = struct val a = 1 end\nfun f (x : S) = x\n",
      "p.sml:2:12: there is no type `S` here: `S` is a structure, which is no type");
    ("a structure of types with parameters",
      "structure S = struct type 'a t = 'a type ('a, 'b) u = 'a * 'b end\nfun f (x : S) = x\n",
      "p.sml:2:12: there is no type `S` here: `S` is a structure, and its types are `'a S.t` and \
       `('a, 'b) S.u`");
    ("a structure whose types are many",
      "structure S = struct "
      ^ String.concat " " (List.init 13 (Printf.sprintf "type t%d = int"))
      ^ " end\nfun f (x : S) = x\n",
      "p.sml:2:12: there is no type `S` here: `S` is a structure, which is no type");
    ("a type that a capital keeps from its name", "fun f (x : String) = x\n",
      "p.sml:1:12: there is no type `String` here: did you mean `string`?") ]

let left_out =
  [ ("the `=` of a function", slip () |> String.split_on_char '=' |> String.concat "",
      unexpected "2:23" "`;`" ^ no_equals "1:1");
    ("the `=` of a function of one call", "fun f led\n  Pin.set (led, true)\nfun g x = x\n",
      unexpected "3:1" "`fun`" ^ no_equals "1:1");
    ("the `=` of a function inside another", "fun f x = let fun g y y 1\nin g x end\n",
      unexpected "2:1" "`in`" ^ no_equals "1:15");
    ("an `=` after a parenthesis too many", "fun f (x)) = 2\n", unexpected "1:10" "`)`");
    ("an `=` after a reserved word", "fun f type = 3\n", unexpected "1:7" "`type`");
    ("an `=` after a reserved word and a name", "fun f x in out = 3\n", unexpected "1:9" "`in`");
    ("an `=` after a word that opens a phrase, which an `end` further on closes",
      "structure S = struct\n  fun f local = 1\nend\nfun g x = x\n", unexpected "2:9" "`local`");
    ("an `=` after a `let` that is no phrase",
      "val a = let\n  fun f let = 1\nin f 1 end\nfun g x = x\n", unexpected "2:9" "`let`");
    ("the `=` before a `let`", "fun f x let val y = 1 in y end\nfun g x = x\n",
      unexpected "1:9" "`let`" ^ no_equals "1:1");
    ("an `=` after an `end`", "fun range start end = 3\n", unexpected "1:17" "`end`");
    ("an `=` after a wrong separator", "fun f x and y = x + y\n", unexpected "1:9" "`and`");
    ("an `=` after a `;`", "fun f x; y = 3\n", unexpected "1:8" "`;`");
    ("the `=` before a body that has one", "fun f x if x = 1 then 1 else 2\n",
      unexpected "1:18" "`then`");
    ("an `=` that another sign hides", "fun f x =~1\nfun g x = x\n", unexpected "2:1" "`fun`");
    ("an `=` that is inside a bracket", "fun f (x = 1)\n", unexpected "1:10" "`=`");
    ("a bracket left open after a function without `=`", "fun f x (g x\nfun h x = x\n",
      unexpected "2:1" "`fun`" ^ ": a `)` is missing, for the `(` at 1:9 is still open");
    ("the `:` of a field of a pattern", "fun main {led : Pin.output, b Pin.input} = ()\n",
      unexpected "1:31" "a qualified identifier" ^ field_type);
    ("a word too many before a field with its `:`", "type t = {mutable a : int}\n",
      unexpected "1:19" "an identifier");
    ("a field that may be another field", "fun main {led button} = ()\n",
      unexpected "1:15" "an identifier");
    ("a constructor after a field", "fun main {led Color.Red} = ()\n",
      unexpected "1:15" "a qualified identifier") ]

let ends =
  [ ("`let` without `end`", "fun f x = let val y = 1 in y\n\nfun main () = ()\n",
      unexpected "3:1" "`fun`" ^ ": an `end` is missing, for the `let` at 1:11 is still open");
    ("`let` without `end` in a parenthesis", "val x = (let val y = 1 in y)\n",
      unexpected "1:28" "`)`" ^ ": an `end` is missing, for the `let` at 1:10 is still open");
    ("`struct` without `end`", "structure S = struct val x = 1\n",
      unexpected "2:1" "the end of the text"
      ^ ": an `end` is missing, for the `struct` at 1:15 is still open");
    ("a region without `end`", "fun f x = region r limit 256 in x\nfun main () = ()\n",
      unexpected "2:1" "`fun`" ^ ": an `end` is missing, for the `region` at 1:11 is still open");
    ("the type `region`, which nothing closes",
      "fun f (r : region, limit : int) = let val a = 1, b = 2 in a end\n",
      unexpected "1:48" "`,`");
    ("a slip inside a `let` that is closed, in a structure that is not",
      "structure S = struct\nfun f x = let val a = 1, b = 2 in a end\n",
      unexpected "2:24" "`,`");
    ("a slip in a structure that is closed, after a signature that is not",
      "signature S = sig val a : int\nstructure T : S = struct val a = = 1 end\n",
      unexpected "2:17" "`=`" ^ ": an `end` is missing, for the `sig` at 1:15 is still open");
    ("a slip in a form that its `end` would refuse",
      "structure S = struct\n  val a = 1\n  val* b = 2, c = 3\n", unexpected "3:13" "`,`");
    ("a slip in an arm that its parenthesis would refuse",
      "fun f b = (parse b with <<a:u8>> of Foo y => 1 ->\n", unexpected "1:48" "`->`");
    ("`let` without `in`", "fun f x = let val y = 1 y end\nval z = )\n",
      unexpected "1:27" "`end`");
    ("`let` without `in`, in a text that is closed", "fun f x = let val y = 1 y end\n",
      unexpected "1:27" "`end`"
      ^ ": an `in` is missing, for the `let` at 1:11 has none, as in `let val x = 1 in x + 1 end`");
    ("`local` without `in`", "local val a = 1 a end\n",
      unexpected "1:19" "`end`" ^ ": an `in` is missing, for the `local` at 1:1 has none");
    ("`let` without `in` around a whole one",
      "fun f x = let val y = let val z = 1 in z end; y end\n",
      unexpected "1:47" "an identifier"
      ^ ": an `in` is missing, for the `let` at 1:11 has none, as in `let val x = 1 in x + 1 end`");
    ("`if` without `else`", slip ~set:"set (led, true); if 1 = 1 then ()" (),
      unexpected "2:41" "`;`"
      ^ ": an `else` is missing, for the `if` at 2:25 has none; where there is nothing to do, write \
         `else ()`");
    ("`if` without `else` before a declaration",
      "fun f x = if x then 1\nfun g x = if x then 1 else 2\n",
      unexpected "2:1" "`fun`"
      ^ ": an `else` is missing, for the `if` at 1:11 has none; where there is nothing to do, write \
         `else ()`");
    ("a parenthesis too many before an `else`", "fun f x = (if x then g (1)) else 2)\n",
      unexpected "1:27" "`)`");
    ("two expressions before an `else`", "fun f x = (if x then g 1; g 2 else g 3)\n",
      unexpected "1:25" "`;`");
    ("an `end` too many", "val x = 1 end\n", unexpected "1:11" "`end`") ]

let behind_structures =
  [ ("the length of a string", "fun main x = String.length x\n",
      "p.sml:1:14: `String` has no `length`; there is `String.size`");
    ("the size of a list", "fun main x = List.size x\n",
      "p.sml:1:14: `List` has no `size`; there is `List.length`");
    ("a length of a structure whose size may be another thing",
      "structure Box = struct val size = (3, 4) val a = 1 end\nval x = Box.length\n",
      "p.sml:2:9: `Box` has no `length`; it has `a` and `size`");
    ("a length of a structure that measures nothing",
      "structure S = struct val a = 1 end\nval x = S.length\n",
      "p.sml:2:9: `S` has no `length`; it has `a`");
    ("a constructor behind a structure",
      "fun main x = case x of Option.Some y => y | _ => 1\n",
      "p.sml:1:24: `Option` has no constructor `Some`; there is `SOME`");
    ("a constructor that another structure has",
      "structure Shape = struct datatype t = Circle end\nstructure Other = struct val a = 1 end\n\
       datatype d = CIRCLE\nval x = Other.Circle\n",
      "p.sml:4:9: `Other` has no `Circle`; it has `a`; there is `Shape.Circle`");
    ("a constructor's name without its capital behind a structure",
      "datatype d = On\nstructure S = struct val a = 1 end\nval x = S.on\n",
      "p.sml:3:9: `S` has no `on`; it has `a`") ]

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

(* Every token at the end of every form left open: whatever the grammar makes of what
   the help asks it, the answer is a text. *)
let every_error () =
  let opened =
    [ ""; "val x = "; "val x = ("; "val x = (1"; "val x = [1"; "val x = {"; "val x = {a";
      "val x = {a = 1"; "val x = {}"; "fun f "; "fun f ({a"; "fun f x if x"; "fun f x = let ";
      "fun f x = let val y = 1"; "fun f x = let val y = 1 in y"; "fun f x = let val* y = x";
      "fun f x = let val* y = x in y"; "structure S = struct val a = 1";
      "structure S = struct val* b = 2"; "structure S = struct 1"; "local val* b = 2";
      "signature S = sig val a : int"; "type t = {a"; "datatype t = A"; "fun f x = case x of 1";
      "fun f x = (case x of 1 => 2"; "fun f b = (parse b with <<a:u8>> of Foo y => 1";
      "fun f b = (parse b with <<a:u8>> of Done n => 1";
      "fun f b = (parse b with <<a:u8>> of Done (a, b) => 1";
      "fun f x = region r limit 8 in x"; "fun f x = (region r max 8 in x"; "val x = (fn y => y";
      "val x = ((op +) (1"; "val x = (a at b"; "val x = (<<1:u8"; "datatype 'a t = datatype u" ]
  and tokens =
    [ "("; ")"; "["; "]"; "{"; "}"; ","; ";"; ":"; ":>"; "="; "=>"; "->"; "|"; "-1"; "- "; "+"; "::";
      "#"; "_"; "..."; "'a"; "'a'"; "\"s\""; "1"; "x"; "S.x"; "and"; "andalso"; "as"; "at"; "case";
      "datatype"; "do"; "else"; "end"; "fn"; "fun"; "if"; "in"; "include"; "let"; "local"; "of";
      "op"; "open"; "orelse"; "parse"; "rec"; "region"; "sig"; "signature"; "struct"; "structure";
      "then"; "type"; "val"; "val*"; "while"; "with"; "withtype"; "<<"; ">>"; "// "; "/*"; "@noalloc" ]
  in
  List.iter
    (fun opened ->
      List.iter
        (fun token ->
          match Parse.program ~path:"p.sml" (opened ^ " " ^ token) with
          | Ok _ -> ()
          | Error error ->
              Alcotest.(check bool)
                (opened ^ " " ^ token)
                true
                (String.starts_with ~prefix:"p.sml:1:" (Parse.describe error)))
        tokens)
    opened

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
  is_refused "a type that many structures make"
    ("structure B = struct datatype t = T of int "
    ^ numbered 6_000 (Printf.sprintf "fun f%d n = T n")
    ^ " end "
    ^ numbered 2_900 (Printf.sprintf "structure C%d = B")
    ^ " val x = (fn (x : B.t) => 1) 3");
  is_refused "calls inside one another" ("val x = f" ^ many " 1" ^ " + \"a\"");
  is_refused "functions without `=`" (many "fun f x (y) " ^ ")");
  is_refused "a function without `=` and many brackets" ("fun f x " ^ many "() " ^ "in");
  is_refused "conditions without a branch" ("val x = " ^ many "if " ^ "then");
  is_refused "conditions without `else`" ("val x = (" ^ many "if y then z; " ^ ")");
  is_refused "comments of another language" ("val x = " ^ many "// " ^ ")");
  is_refused "brackets of two kinds" ("val x = " ^ opened ^ other ^ "then" ^ many "]")

let () =
  Alcotest.run "first mistakes"
    [ ( "what the compiler says",
        List.map
          (fun (name, text, expected) ->
            Alcotest.test_case name `Quick (fun () ->
                Alcotest.(check string) text expected (told text)))
          (mistakes @ arguments @ other_languages @ braces_and_comments @ left_out @ ends
         @ structures_as_types @ behind_structures)
        @ [ Alcotest.test_case "every error" `Quick every_error;
            Alcotest.test_case "large sources" `Quick large_sources ] );
      ( "near names",
        List.map
          (fun (name, candidates, expected) ->
            Alcotest.test_case name `Quick (fun () ->
                Alcotest.(check (list string)) name expected
                  (Near_name.nearest ~name candidates).names))
          near ) ]
