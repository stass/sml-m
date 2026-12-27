(* Excerpt: the line of a source that a diagnostic is about, with a mark under the
   place.  Entry point: [lines].  Caller: Cli.

   A source is untrusted text, and this is the one way it reaches a terminal.
   Every character takes one column, so that the mark stands under its place: a
   printable ASCII character is shown as it is, a tab as a blank, and any other
   character as [?]. *)

(* The characters of a line shown before the marked place, and in all. *)
let most_before = 60

let most_shown = 100

let shown_character = function ' ' .. '~' as byte -> byte | '\t' -> ' ' | _ -> '?'

let without_return line =
  if String.ends_with ~suffix:"\r" line then String.sub line 0 (String.length line - 1) else line

(* The line of [text] numbered [line], from 1, without its end, if it has one. *)
let line_of text line =
  let rec from start number =
    let stop = Option.value ~default:(String.length text) (String.index_from_opt text start '\n') in
    if Int.equal number line then Some (without_return (String.sub text start (stop - start)))
    else if stop >= String.length text then None
    else from (stop + 1) (number + 1)
  in
  from 0 1

(* The characters of [line] as they are shown, and the columns that take the
   bytes from [first] on and from [after] on. *)
let columns line ~first ~after =
  let shown = Buffer.create (String.length line) in
  let rec walk offset ~start ~stop =
    let column = Buffer.length shown in
    let start = if offset <= first then column else start in
    let stop = if offset <= after then column else stop in
    if offset >= String.length line then (start, stop)
    else begin
      Buffer.add_char shown (shown_character line.[offset]);
      let length = Uchar.utf_decode_length (String.get_utf_8_uchar line offset) in
      walk (offset + length) ~start ~stop
    end
  in
  let start, stop = walk 0 ~start:0 ~stop:0 in
  (Buffer.contents shown, start, stop)

let lines ~text (span : Span.t) =
  let marked line =
    let first = span.start.column - 1 in
    let after =
      if Int.equal span.stop.line span.start.line then span.stop.column - 1 else String.length line
    in
    let shown, start, stop = columns line ~first ~after in
    let cut = max 0 (start - most_before) in
    let length = min most_shown (String.length shown - cut) in
    let before = if cut > 0 then "..." else "" in
    let behind = if cut + length < String.length shown then "..." else "" in
    let number = Printf.sprintf "%d | " span.start.line in
    let marks = max 1 (min stop (cut + length) - start) in
    Printf.sprintf "%s%s%s%s\n%s%s\n" number before (String.sub shown cut length) behind
      (String.make (String.length number + String.length before + start - cut) ' ')
      (String.make marks '^')
  in
  match line_of text span.start.line with
  | Some line when not (String.equal (String.trim line) "") -> marked line
  | Some _ | None -> ""
