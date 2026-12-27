(* Other_language: how SMLMicro writes what C, Python and JavaScript spell
   otherwise.  Entry points: [of_name], [names_of_count], [opens_comment], [text].
   Callers: Syntax_help, at a syntax error; Unbound, of a name that nothing has;
   Parse and Type_error, which print a text.

   The table is closed, and each text states a rule of SMLMicro, so that it is
   true in every program, one that means another thing among them.  A spelling with
   two meanings has a text that tells of both, as `//` has, or no entry: `++`
   counts up or appends, and `/=` divides or compares. *)

type t =
  | Equality
  | Inequality
  | Both_conditions
  | Either_condition
  | Remainder
  | Changed_ref
  | Comment
  | Comment_or_quotient
  | Function_value
  | Negative_number
  | Negation
  | Joined_strings
  | Joined_conditions
  | Quotes
  | Block
  | Declared_name

let names_of_count = function "size" | "length" | "len" -> [ "size"; "length" ] | _ -> []

let opens_comment run =
  String.starts_with ~prefix:"//" run || String.starts_with ~prefix:"/*" run

let of_name = function
  | "==" | "===" -> Some Equality
  | "!=" | "!==" -> Some Inequality
  | "&&" -> Some Both_conditions
  | "||" | "or" -> Some Either_condition
  | "%" -> Some Remainder
  | "+=" | "-=" | "*=" -> Some Changed_ref
  | "//" -> Some Comment_or_quotient
  | "return" -> Some Function_value
  | run when opens_comment run -> Some Comment
  | _ -> None

let text = function
  | Equality -> "equality is written `=`"
  | Inequality -> "inequality is written `<>`"
  | Both_conditions -> "`andalso` joins two conditions that must both hold"
  | Either_condition -> "`orelse` joins two conditions of which one must hold"
  | Remainder -> "`mod` gives the remainder of dividing two integers"
  | Changed_ref -> "`:=` changes what a `ref` holds, as in `r := !r + 1`"
  | Comment -> "a comment is written `(* ... *)`"
  | Comment_or_quotient -> "a comment is written `(* ... *)`, and `div` divides integers"
  | Function_value -> "a function gives the value of its body, with no word for it"
  | Negative_number -> "the sign of a negative number is `~`, as in `~1`"
  | Negation -> "`not` gives the opposite of a bool"
  | Joined_strings -> "`^` joins strings"
  | Joined_conditions ->
      "`and` joins declarations, and `andalso` joins two conditions that must both hold"
  | Quotes -> "a string stands in double quotes, as `\"a\"`, and a character is written `#\"a\"`"
  | Block ->
      "`{` opens a record, as in `{x = 1}`; expressions one after another stand in \
       parentheses, as in `(a; b)`"
  | Declared_name ->
      "a declaration opens with `val` or `fun`, as in `let val x = 1 in x + 1 end`"
