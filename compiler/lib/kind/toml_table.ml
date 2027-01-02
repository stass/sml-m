(* Toml_table: see toml_table.mli.  Otoml parses the text. *)

(* The digits of another base are read as a pattern of bits, so a great
   number would be a negative one: an integer without a sign has none. *)
module Number = struct
  include Otoml.Base.OCamlNumber

  type int = int64

  let int_to_string = Int64.to_string
  let int_of_boolean truth = if truth then 1L else 0L
  let int_to_boolean number = not (Int64.equal number 0L)
  let float_of_int = Int64.to_float
  let int_of_float = Int64.of_float

  let int_of_string text =
    let number = Int64.of_string text in
    if Int64.compare number 0L < 0 && not (String.starts_with ~prefix:"-" text) then
      failwith "an integer is too great";
    number
end

module Otoml = struct
  include Otoml.Base.Make (Number) (Otoml.Base.StringDate)
end

(* Otoml's work grows with the square of a hostile text: it compares each key
   with the ones before it and walks a dotted header for each key under it.
   The bound keeps one parse below a second, at many times the size of a
   file that a person writes. *)
let max_bytes = 8192

(* The way from the top level to a value. *)
type step = Key of string | Item of int

type source = File of { path : string; text : string } | No_file

(* [at] is the way to the table; [header] is empty for the top level alone, and
   [at] for the top level and a table that the file does not have. *)
type t = {
  source : source;
  header : string;
  at : step list;
  members : (string * Otoml.t) list;
}

(* What is at fault: a value or the whole text, by the way to it; a place that
   the parser named, a line and a column; or a key that the text repeats. *)
type fault = At of step list | Position of int * int | Repeated_key

type refused = { text : string; place : Span.t option }

exception Refused of { source : source; fault : fault; reason : string }

let refuse_at source fault format =
  Printf.ksprintf (fun reason -> raise (Refused { source; fault; reason })) format

(* Untrusted text as a diagnostic shows it. *)
let shown text = Source_text.escaped_path (Source_text.path text)

let none = { source = No_file; header = ""; at = []; members = [] }

let is_absent table = table.at = [] && table.header <> ""

let after_header table text =
  if table.header = "" || is_absent table then text else table.header ^ " " ^ text

let refuse table format =
  Printf.ksprintf
    (fun text -> refuse_at table.source (At table.at) "%s" (after_header table text))
    format

let refuse_key table key format =
  Printf.ksprintf
    (fun text ->
      let at = At (table.at @ [ Key key ]) in
      refuse_at table.source at "%s" (after_header table (shown key ^ text)))
    format

let keys table = List.map fst table.members
let states table key = List.mem_assoc key table.members

let takes_only ?(elsewhere = fun _ -> "") table known ~file ~idle =
  List.iter
    (fun key ->
      if List.mem key idle then
        refuse_key table key
          ": nothing in this smlmc acts on the key, so it is refused";
      if not (List.mem key known) then
        match (Near_name.nearest ~name:key known).names with
        | [] ->
            refuse_key table key ": %s has no such key, only %s%s" file
              (Prose.joined ~last:"and" known) (elsewhere key)
        | near ->
            refuse_key table key ": %s has no such key: did you mean %s?" file
              (Prose.joined ~last:"or" near))
    (keys table)

let member table key =
  match List.assoc_opt key table.members with
  | Some value -> value
  | None -> refuse table "has no key %s, which has no default" key

let text_or_none table key =
  match Otoml.get_string (member table key) with
  | text -> Some text
  | exception Otoml.Type_error _ -> None

let text table key =
  match text_or_none table key with
  | Some text -> text
  | None -> refuse_key table key " is not a string"

let integer_or_none table key =
  match Otoml.get_integer (member table key) with
  | number -> Some number
  | exception Otoml.Type_error _ -> None

let number table key =
  match integer_or_none table key with
  | Some number -> number
  | None -> refuse_key table key " is not an integer"

let flag table key =
  match Otoml.get_boolean (member table key) with
  | flag -> flag
  | exception Otoml.Type_error _ -> refuse_key table key " is not true or false"

let wide_between table key ~least ~most =
  let number = number table key in
  if Int64.compare number least < 0 || Int64.compare number most > 0 then
    refuse_key table key " is not from %Ld to %Ld" least most;
  number

let between table key ~least ~most =
  Int64.to_int (wide_between table key ~least:(Int64.of_int least) ~most:(Int64.of_int most))

let texts table key =
  let string value = Otoml.get_string value in
  match Otoml.get_array string (member table key) with
  | texts -> texts
  | exception Otoml.Type_error _ ->
    refuse_key table key " is not an array of strings"

let numbers_or_none table key =
  match Otoml.get_array (fun value -> Otoml.get_integer value) (member table key) with
  | numbers -> Some numbers
  | exception Otoml.Type_error _ -> None

let listed = Prose.joined ~last:"and"

let absent parent ~header = { parent with header; at = []; members = [] }

let without table key =
  if table.source = No_file then "the build has no project file"
  else if is_absent table then Printf.sprintf "the file has no %s table with a key %s" table.header key
  else Printf.sprintf "%s has no key %s" table.header key

let adding table line =
  if table.source = No_file then
    Printf.sprintf "write a project file with %s and under it %s" table.header line
  else if is_absent table then Printf.sprintf "add %s and under it %s" table.header line
  else "add " ^ line

let refuse_without table key ~line format =
  Printf.ksprintf
    (fun text ->
      refuse_at table.source (At table.at) "%s, %s: %s" (without table key) text (adding table line))
    format

let table parent key ~header =
  match Otoml.get_table (member parent key) with
  | members -> Some { parent with header; at = parent.at @ [ Key key ]; members }
  | exception Otoml.Type_error _ -> None

let tables parent key ~header =
  match Otoml.get_array Otoml.get_table (member parent key) with
  | tables ->
    Some
      (List.mapi
         (fun index members ->
           { parent with header; at = parent.at @ [ Key key; Item index ]; members })
         tables)
  | exception Otoml.Type_error _ -> None

(* The library's message on one line, its quotes ones that need no escape. *)
let told message =
  let plain = function '"' -> '\'' | '\n' -> ' ' | c -> c in
  shown (String.map plain message)

(* The tree of a text.  Otoml raises Failure for some malformed texts, such
   as a string of three quotes left open and a table that a dotted key has
   already made, beside its own exceptions. *)
let tree text =
  match Otoml.Parser.from_string text with
  | toml -> Ok toml
  | exception Otoml.Parse_error (position, message) ->
    Error (`Malformed (position, told message))
  | exception Otoml.Duplicate_key message ->
    Error (`Contradicts (told message ^ ": remove one of the two"))
  | exception (Otoml.Type_error message | Failure message) ->
    Error (`Contradicts (told message))

let lines_of text = String.split_on_char '\n' text
let is_blank c = c = ' ' || c = '\t'

let is_bare_key_byte = function
  | 'a' .. 'z' | 'A' .. 'Z' | '0' .. '9' | '_' | '-' -> true
  | _ -> false

let spelled_text text =
  let spelled at =
    let decoded = String.get_utf_8_uchar text at in
    let character = Uchar.utf_decode_uchar decoded in
    let code = Uchar.to_int character in
    ( Uchar.utf_decode_length decoded,
      if code = Char.code '"' || code = Char.code '\\' then Printf.sprintf "\\%c" (Char.chr code)
      else if code >= 0x20 && code < 0x7F then String.make 1 (Char.chr code)
      else if code <= 0xFFFF then Printf.sprintf "\\u%04X" code
      else Printf.sprintf "\\U%08X" code )
  in
  let rec from at =
    if at >= String.length text then []
    else
      let length, written = spelled at in
      written :: from (at + length)
  in
  "\"" ^ String.concat "" (from 0) ^ "\""

let spelled_key key =
  if key <> "" && String.for_all is_bare_key_byte key then key else spelled_text key

(* The way to a table is carried from its last step to its first, and its header
   is made for the table that is found alone: a hostile text nests deep. *)
let inner_table_with key top =
  let rec first_in steps = function
    | Otoml.TomlTable members | Otoml.TomlInlineTable members ->
      if List.mem_assoc key members then Some (steps, members)
      else List.find_map (fun (name, value) -> first_in (Key name :: steps) value) members
    | Otoml.TomlArray items | Otoml.TomlTableArray items ->
      Seq.find_map
        (fun (index, item) -> first_in (Item index :: steps) item)
        (Seq.mapi (fun index item -> (index, item)) (List.to_seq items))
    | Otoml.TomlString _ | Otoml.TomlInteger _ | Otoml.TomlFloat _ | Otoml.TomlBoolean _
    | Otoml.TomlOffsetDateTime _ | Otoml.TomlLocalDateTime _ | Otoml.TomlLocalDate _
    | Otoml.TomlLocalTime _ -> None
  in
  let header steps =
    let names = List.filter_map (function Key name -> Some (spelled_key name) | Item _ -> None) in
    let path = String.concat "." (names (List.rev steps)) in
    match steps with
    | Item _ :: _ -> "[[" ^ path ^ "]]"
    | Key _ :: _ | [] -> "[" ^ path ^ "]"
  in
  List.find_map (fun (name, value) -> first_in [ Key name ] value) top.members
  |> Option.map (fun (steps, members) -> { top with header = header steps; at = List.rev steps; members })

(* Whether a word stands at the column [column] of [line], from 1, where a value
   does: text whose quotes were left out. *)
let is_unquoted line column =
  let before = String.trim (String.sub line 0 (min (column - 1) (String.length line))) in
  column <= String.length line
  && is_bare_key_byte line.[column - 1]
  && String.ends_with ~suffix:"=" before

(* Whether a colon stands at the column [column] of [line], from 1, right after what is
   but a key: the first word of a table in braces, or of the line, where the text up to
   the line, [above], is whole and so leaves no list open. *)
let is_colon_after_key ~above line column =
  column <= String.length line
  && line.[column - 1] = ':'
  &&
  let before = String.trim (String.sub line 0 (column - 1)) in
  let is_part c = is_bare_key_byte c || c = '.' in
  let rec start at = if at > 0 && is_part before.[at - 1] then start (at - 1) else at in
  let key = start (String.length before) in
  let around = String.trim (String.sub before 0 key) in
  key < String.length before
  && (String.ends_with ~suffix:"{" around || (around = "" && Result.is_ok (tree above)))

(* Whether the parser's own places hold in [text]: it counts no line that ends
   inside a string of three quotes. *)
let counts_lines text =
  let is_long at =
    (text.[at] = '"' || text.[at] = '\'')
    && text.[at + 1] = text.[at]
    && text.[at + 2] = text.[at]
  in
  not (List.exists is_long (List.init (max 0 (String.length text - 2)) Fun.id))

let parsed source text =
  match tree text with
  | Ok toml -> toml
  | Error (`Contradicts message) ->
    refuse_at source Repeated_key "not TOML: %s" message
  | Error (`Malformed (position, message))
    when position = None || not (counts_lines text) ->
    refuse_at source (At []) "not TOML: %s" message
  | Error (`Malformed (position, message)) ->
    let line, column = Option.get position in
    let lines = lines_of text in
    let above () = String.concat "\n" (List.take (line - 1) lines) in
    let hint =
      match List.nth_opt lines (line - 1) with
      | Some written when is_unquoted written column ->
        "; a value that is text stands in quotes, as in key = \"text\""
      | Some written when is_colon_after_key ~above:(above ()) written column ->
        "; a key and its value are joined by =, as in key = \"text\""
      | Some _ | None -> ""
    in
    refuse_at source (Position (line, column)) "not TOML: %s%s" message hint

let rec holds toml = function
  | [] -> true
  | step :: steps -> (
    let next =
      match step with
      | Key key -> List.assoc_opt key (Otoml.get_table toml)
      | Item index -> List.nth_opt (Otoml.get_array Fun.id toml) index
    in
    match next with
    | Some value -> holds value steps
    | None -> false
    | exception Otoml.Type_error _ -> false)

(* The most parses that the search for a line may take: enough to halve the
   lines of any text and to pass a value of a few lines.  They bound the
   wait on a hostile text, each at most the parse of the whole. *)
let max_line_parses = 14

(* The line of [text] with which [shows] first holds of the lines so far: it
   answers of an opening of the text, or [None] where that ends inside a value.
   Otoml's tree has no positions, so ever shorter openings are parsed again,
   which no second reading of the syntax can disagree with.  [None] where the
   search takes more than [max_line_parses]. *)
let line_where shows text =
  let lines = Array.of_list (lines_of text) in
  let opening count =
    String.concat "\n" (Array.to_list (Array.sub lines 0 count)) ^ "\n"
  in
  (* The first [present] lines show it and the first [absent] do not.  An
     opening that ends inside a value answers nothing, and the one a line
     shorter is asked instead: those that do not answer show nothing, so where
     the first that does shows nothing either, none of them does. *)
  let rec search ~absent ~present ~parses =
    if present - absent <= 1 then Some present
    else
      let middle = (absent + present) / 2 in
      let rec ask count ~parses =
        if parses = 0 then None
        else if count = absent then search ~absent:middle ~present ~parses
        else
          match shows (opening count) with
          | Some true -> search ~absent ~present:count ~parses:(parses - 1)
          | Some false -> search ~absent:middle ~present ~parses:(parses - 1)
          | None -> ask (count - 1) ~parses:(parses - 1)
      in
      ask middle ~parses
  in
  search ~absent:0 ~present:(Array.length lines) ~parses:max_line_parses

(* The line on which the value at [at] is first complete. *)
let line_of at =
  line_where (fun opening ->
      match tree opening with
      | Ok toml -> Some (holds toml at)
      | Error (`Contradicts _ | `Malformed _) -> None)

(* The line of the first key that contradicts what stands above it. *)
let line_of_repeated_key =
  line_where (fun opening ->
      match tree opening with
      | Ok _ -> Some false
      | Error (`Contradicts _) -> Some true
      | Error (`Malformed _) -> None)

(* Where [line] writes the key [key] at [from] or after it: the first place
   outside a string where the key's own letters stand alone before a = or a
   dot.  [None] for a key that it spells otherwise. *)
let place_of_key line key ~from =
  let length = String.length line and size = String.length key in
  let rec past_blanks at =
    if at < length && is_blank line.[at] then past_blanks (at + 1) else at
  in
  let is_key at =
    let next = past_blanks (at + size) in
    at + size <= length
    && String.equal (String.sub line at size) key
    && next < length
    && (line.[next] = '=' || line.[next] = '.')
  in
  let rec search at ~quote =
    if at >= length then None
    else
      match (line.[at], quote) with
      | '\\', Some '"' -> search (at + 2) ~quote
      | c, Some opened ->
        search (at + 1) ~quote:(if c = opened then None else quote)
      | (('"' | '\'') as c), None -> search (at + 1) ~quote:(Some c)
      | '#', None -> None
      | c, None ->
        let starts = at = 0 || not (is_bare_key_byte line.[at - 1]) in
        if is_bare_key_byte c && starts && is_key at then Some at
        else search (at + 1) ~quote
  in
  if key <> "" && String.for_all is_bare_key_byte key then
    search from ~quote:None
  else None

(* The column, from 1, that a diagnostic gives of the value at [steps], whose
   line is [line].  The keys of the way to it are looked for in turn, since one
   may be spelled as the next, and those of earlier lines are not there.  The
   column is that of the last key, or where the line starts, if that key is not
   there or the line is a header. *)
let column_of line steps =
  let rec first at =
    if at < String.length line && is_blank line.[at] then first (at + 1) else at
  in
  let start = first 0 in
  let is_header = start < String.length line && line.[start] = '[' in
  let rec last_key from = function
    | [] | [ Item _ ] -> None
    | [ Key key ] -> place_of_key line key ~from
    | Item _ :: steps -> last_key from steps
    | Key key :: steps -> (
      match place_of_key line key ~from with
      | Some at -> last_key (at + String.length key) steps
      | None -> last_key from steps)
  in
  let place = if is_header then None else last_key 0 steps in
  1 + Option.value place ~default:start

let position text fault =
  let at_line steps line =
    (line, column_of (List.nth (lines_of text) (line - 1)) steps)
  in
  match fault with
  | At [] -> None
  | At steps -> Option.map (at_line steps) (line_of steps text)
  | Repeated_key -> Option.map (at_line []) (line_of_repeated_key text)
  | Position (line, column) ->
    (* The parser counts on past the end of a line that a comment ends. *)
    let length = String.length (List.nth (lines_of text) (line - 1)) in
    Some (line, min column (length + 1))

let judged judge =
  match judge () with
  | judged -> Ok judged
  | exception Refused { source = No_file; reason; _ } -> Error { text = reason; place = None }
  | exception Refused { source = File { path; text }; fault; reason } ->
    Error
      (match position text fault with
      | Some (line, column) ->
        let place : Span.t =
          { file = Source_text.path path; start = { line; column };
            stop = { line = line + 1; column = 1 } }
        in
        { text = Printf.sprintf "%s:%d:%d: %s" (shown path) line column reason; place = Some place }
      | None -> { text = Printf.sprintf "%s: %s" (shown path) reason; place = None })

let read judge ~path text =
  let source = File { path; text } in
  judged (fun () ->
      judge { source; header = ""; at = []; members = Otoml.get_table (parsed source text) })

let line_at { source; _ } steps =
  match source with
  | File { text; _ } when steps <> [] -> line_of steps text
  | File _ | No_file -> None

let path table =
  match table.source with File { path; text = _ } -> Some (shown path) | No_file -> None

let name_untrusted table =
  match table.source with
  | File { path; text = _ } ->
    let file = Filename.basename path in
    Some (Option.value (Filename.chop_suffix_opt ~suffix:".toml" file) ~default:file)
  | No_file -> None

let line table = line_at table table.at

let line_of_key table key =
  if states table key then line_at table (table.at @ [ Key key ]) else None
