(* Syntax_help: what was probably meant where a source could not be read.  Entry
   point: [at].  Caller: Parse.

   What could have stood at the error, an expression or a pattern, the grammar
   answers ([takes]).  What does stand there, and which bracket is never closed, the
   tokens say. *)

type token = { token : Parser.token; spelling : string; at : Span.t }

(* The tokens of a text, in order: all of them, the last one [EOF], or those before
   the first that the lexer refuses. *)
type tokens = { read : token list; is_whole : bool }

let tokens_of ~(file : Span.t) text =
  let lexbuf = Lexing.from_string text in
  Lexing.set_filename lexbuf (Source_text.carried file.file);
  let rec read before =
    match Lexer.token lexbuf with
    | Problem _ -> { read = List.rev before; is_whole = false }
    | Token token ->
        let at = Span.of_lexing (Lexing.lexeme_start_p lexbuf, Lexing.lexeme_end_p lexbuf) in
        let before = { token; spelling = Lexing.lexeme lexbuf; at } :: before in
        if token = Parser.EOF then { read = List.rev before; is_whole = true } else read before
  in
  read []

let are_joined left right = left.at.stop = right.at.start

(* A comment as C, JavaScript or Python writes it that opens on the line of the error,
   before it or at it, or a `/*` of an earlier line that nothing ends before the error.
   A program may name a function `//`, so none is told where one is declared or named
   with `op`; and a `#` selects a field, so it opens a comment only at the start of a
   line and before a blank. *)
let foreign_comment (span : Span.t) tokens =
  let is_before at = Span.compare { at with stop = at.Span.start } span <= 0 in
  let leads at = at.Span.start.line = span.start.line && is_before at in
  let starts_line previous at =
    match previous with
    | None -> true
    | Some { at = before; _ } -> before.stop.line < at.Span.start.line
  in
  let on_the_line previous tokens : Other_language.t option =
    match tokens with
    | { spelling; at; _ } :: _ when leads at && Other_language.opens_comment spelling ->
        if starts_line previous at then Some Comment else Other_language.of_name spelling
    | ({ spelling = "#"; at; _ } as hash) :: next :: _
      when leads at && starts_line previous at && not (are_joined hash next) ->
        Some Comment
    | _ -> None
  in
  let is_long_open ~before_it { spelling; at; _ } =
    if not (is_before at) then before_it
    else if String.ends_with ~suffix:"*/" spelling then false
    else before_it || String.starts_with ~prefix:"/*" spelling
  in
  let rec find ~found ~is_open previous = function
    | { spelling = "fun" | "val" | "and" | "op"; _ } :: { spelling; _ } :: _
      when Other_language.opens_comment spelling ->
        None
    | first :: rest as tokens ->
        let found = if Option.is_some found then found else on_the_line previous tokens in
        find ~found ~is_open:(is_long_open ~before_it:is_open first) (Some first) rest
    | [] -> if Option.is_none found && is_open then Some Other_language.Comment else found
  in
  find ~found:None ~is_open:false None tokens

(* A name and a number, to ask the grammar for the places of any. *)
let a_name = Parser.ALNUM "x"

let a_number = Parser.NAT 1L

let is_of_kind token { token = other; _ } = Lexer.token_kind token = Lexer.token_kind other

(* Whether [tokens] begin with what a function before them would take as its argument. *)
let begin_argument = function
  | { spelling = "(" | "[" | "{" | "#"; _ } :: _ -> true
  | first :: _ ->
      List.exists
        (fun token -> is_of_kind token first)
        [ a_name; a_number; Parser.LONG_ALNUM { qualifiers = []; name = "x" } ]
  | [] -> false

(* Whether the tokens from the error on are a negative number, or the negative of a
   name or a parenthesis, where one may stand.  `-f x` is none: `~f x` would be the
   negative of `f`. *)
let is_negative ~takes = function
  | ({ spelling = "-"; _ } as sign) :: operand :: rest when are_joined sign operand ->
      if is_of_kind a_number operand then takes [ a_number ]
      else
        takes [ Parser.LET ]
        && (String.equal operand.spelling "("
           || (is_of_kind a_name operand && not (begin_argument rest)))
  | _ -> false

let is_in_single_quotes ~takes = function
  | { spelling; _ } :: _ ->
      String.starts_with ~prefix:"'" spelling
      && String.ends_with ~suffix:"'" spelling
      && takes [ a_number ]
  | [] -> false

let is_right_after_let ~before rest =
  match (before, rest) with
  | { spelling = "let"; _ } :: _, first :: _ -> first.token <> Parser.EOF
  | _, _ -> false

(* Whether the error is at the first or the second token of braces that hold no field,
   where an expression stands: a field of one goes on with `=` alone, while one of a
   pattern may end.  Braces that are closed and hold nothing are no block, and a
   reserved word before `=` was meant for a field's name. *)
let is_block ~takes ~before rest =
  let is_field_awaited label =
    takes (label @ [ Parser.EQUALS ]) && not (takes (label @ [ Parser.RBRACE ]))
  in
  match (before, rest) with
  | { spelling = "{"; _ } :: _, _ :: { spelling = "="; _ } :: _ -> false
  | { spelling = "{"; _ } :: _, _ -> is_field_awaited [ a_name ]
  | first :: { spelling = "{"; _ } :: _, _ ->
      not (String.equal first.spelling "}") && is_field_awaited []
  | _, _ -> false

(* Whether `and` stands where an expression may go on, and so no declaration begins. *)
let joins_conditions ~takes = function
  | { spelling = "and"; _ } :: _ -> takes [ Parser.ANDALSO ]
  | _ -> false

(* What closes each bracket, and each word that opens a phrase. *)
let closers =
  Parser.
    [ (LPAREN, RPAREN); (LBRACKET, RBRACKET); (LBRACE, RBRACE); (LET, END); (LOCAL, END);
      (STRUCT, END); (SIG, END) ]

(* What closes the bracket that the first token opens, if it opens one.  The word
   `region` is a type's name too, and opens a block only before a name and `limit`. *)
let closer_of = function
  | { spelling = "region"; _ } :: name :: { spelling = "limit"; _ } :: _
    when is_of_kind a_name name ->
      Some Parser.END
  | { token; _ } :: _ -> List.assoc_opt token closers
  | [] -> None

type bracket = { opener : token; closer : Parser.token }

(* The brackets read so far: those open, the innermost first, and those that
   nothing closes, since a closing bracket of another kind closed one around them. *)
type nesting = { opened : bracket list; unclosed : bracket list }

(* [nesting] once [token] closes a bracket, or [None] where there is none that it
   closes.  So a bracket is passed once only, when what closes one around it takes it
   from the list, and a whole text is read in time linear in it. *)
let close nesting token =
  let rec outward inside = function
    | [] -> None
    | bracket :: around ->
        if bracket.closer = token then
          Some { opened = around; unclosed = List.rev_append inside nesting.unclosed }
        else outward (bracket :: inside) around
  in
  outward [] nesting.opened

(* The brackets of a text that nothing closes, or [None] where a closing bracket
   closes nothing. *)
let never_closed tokens =
  let rec read nesting = function
    | [] -> Some (List.rev_append nesting.opened nesting.unclosed)
    | ({ token; _ } as first) :: rest as tokens ->
        let nesting =
          match closer_of tokens with
          | Some closer ->
              Some { nesting with opened = { opener = first; closer } :: nesting.opened }
          | None ->
              if List.exists (fun (_, closer) -> closer = token) closers then close nesting token
              else Some nesting
        in
        Option.bind nesting (fun nesting -> read nesting rest)
  in
  read { opened = []; unclosed = [] } tokens

(* The bracket whose closing one is missing at the error, if one is: the last before it
   that nothing closes in the whole text, where the grammar would take what closes it.
   Where each is closed after all, as in `[1; 2]`, the mistake is another. *)
let missing_closer ~takes (span : Span.t) tokens : Parse_types.open_bracket option =
  let later one other = if Span.compare one.opener.at other.opener.at > 0 then one else other in
  let last =
    Option.value ~default:[] (never_closed tokens)
    |> List.filter (fun { opener; _ } -> Span.compare opener.at span < 0)
    |> List.fold_left
         (fun last bracket -> Some (Option.fold ~none:bracket ~some:(later bracket) last))
         None
  in
  match last with
  | Some { opener; closer } when takes [ closer ] ->
      Some
        { opener = Lexer.token_kind opener.token; closer = Lexer.token_kind closer;
          opened_at = opener.at }
  | Some _ | None -> None

(* A phrase being read, the words it still awaits, in order, and what ends it, unless its
   last word does. *)
type phrase = { opened_by : token; awaits : Parser.token list; ended_by : Parser.token option }

let phrase_of = function
  | ({ token; _ } as opened_by) :: _ as tokens ->
      if token = Parser.IF then Some { opened_by; awaits = [ THEN; ELSE ]; ended_by = None }
      else
        let of_closer closer =
          let has_two_parts = closer = Parser.END && token <> STRUCT && token <> SIG in
          { opened_by; awaits = (if has_two_parts then [ Parser.IN ] else []);
            ended_by = Some closer }
        in
        Option.map of_closer (closer_of tokens)
  | [] -> None

let words_within = Parser.[ THEN; ELSE; IN ]

(* Each word that a phrase of the text lacks, with what opened the phrase; nothing where
   a word or a closing bracket belongs to none: a closing bracket ends the phrases inside its
   own, and a word belongs to no phrase outside the bracket around it.  A phrase is
   passed once only, so a text is read in time linear in it. *)
let lacking_words tokens =
  let missing phrase words = List.map (fun word -> (phrase.opened_by, word)) words in
  (* what [token] says of the phrases around it, the innermost first *)
  let is_word token = List.mem token words_within in
  let rec meet token lacking = function
    | [] -> None
    | phrase :: around when phrase.ended_by = Some token ->
        Some (around, missing phrase phrase.awaits @ lacking)
    | phrase :: around when List.mem token phrase.awaits ->
        let rec split passed = function
          | word :: later when word <> token -> split (word :: passed) later
          | [] | _ :: _ as rest -> (passed, List.drop 1 rest)
        in
        let passed, awaits = split [] phrase.awaits in
        let is_read = List.is_empty awaits && Option.is_none phrase.ended_by in
        let around = if is_read then around else { phrase with awaits } :: around in
        Some (around, missing phrase passed @ lacking)
    | { ended_by = Some _; _ } :: _ when is_word token -> None
    | phrase :: around -> meet token (missing phrase phrase.awaits @ lacking) around
  in
  let is_met token =
    is_word token || List.exists (fun (_, closer) -> closer = token) closers
  in
  let rec read phrases lacking = function
    | [] -> List.concat_map (fun phrase -> missing phrase phrase.awaits) phrases @ lacking
    | ({ token; _ } :: rest) as tokens -> (
        match phrase_of tokens with
        | Some phrase -> read (phrase :: phrases) lacking rest
        | None when is_met token -> (
            match meet token lacking phrases with
            | Some (phrases, lacking) -> read phrases lacking rest
            | None -> [])
        | None -> read phrases lacking rest)
  in
  read [] [] tokens

(* The word that the innermost phrase around the error lacks, where the grammar would
   take it at the error. *)
let missing_word ~takes (span : Span.t) tokens : Parse_types.missing_word option =
  let taken = List.filter (fun word -> takes [ word ]) words_within in
  lacking_words tokens
  |> List.filter (fun (opener, word) ->
         Span.compare opener.at span < 0 && List.mem word taken)
  |> List.fold_left
       (fun last (opener, word) ->
         match last with
         | Some (other, _) when Span.compare other.at opener.at > 0 -> last
         | Some _ | None -> Some (opener, word))
       None
  |> Option.map (fun (opener, word) : Parse_types.missing_word ->
         { word = Lexer.token_kind word; phrase = Lexer.token_kind opener.token;
           begun_at = opener.at })

(* The help for a syntax error.  A sign, a quote and `let` stand at the error itself,
   and so go before a bracket that may be missing for a reason of its own; braces and
   `and` are read as another language's only where none is. *)
let of_syntax_error ~takes (span : Span.t) { read; is_whole } : Parse_types.help option =
  let rec split before = function
    | first :: rest when Span.compare first.at span < 0 -> split (first :: before) rest
    | rest -> (before, rest)
  in
  let before, rest = split [] read in
  let otherwise habit = Some (Parse_types.Written_otherwise habit) in
  if is_negative ~takes rest then otherwise Negative_number
  else if is_in_single_quotes ~takes rest then otherwise Quotes
  else if is_right_after_let ~before rest then otherwise Declared_name
  else
    match if is_whole then missing_closer ~takes span read else None with
    | Some bracket -> Some (Missing_closer bracket)
    | None ->
        if is_block ~takes ~before rest then otherwise Block
        else if joins_conditions ~takes rest then otherwise Joined_conditions
        else if is_whole then
          Option.map (fun word -> Parse_types.Missing_word word) (missing_word ~takes span read)
        else None

let at ({ span; problem; help = _ } : Parse_types.error) text ~takes =
  let tokens = tokens_of ~file:span text in
  match (foreign_comment span tokens.read, problem) with
  | Some comment, _ -> Some (Parse_types.Written_otherwise comment)
  | None, Unexpected _ -> of_syntax_error ~takes span tokens
  | ( None,
      ( Lexical _ | Misplaced_annotation _ | Reserved_word _ | Refused_form _ | Source_too_large
      | Invalid_utf_8 | Too_deep ) ) ->
      None
