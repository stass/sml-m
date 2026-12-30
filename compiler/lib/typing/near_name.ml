(* Near_name: the names that a misspelled name may have been meant to be.
   Entry point: [nearest].  Callers: Unbound,
   Toml_table, Driver.

   A wrong suggestion sends a newcomer the wrong way, so the rule is strict.
   Capitals count for nothing, and past them an edit is a letter that is
   missing, extra or another, or two neighbors that changed places.  A near name

   - is at most one edit away, or two for a name of eight letters or more, and
     none for one or two letters;
   - is not one letter changed for another where the name has three or four:
     `get` is no `set`, and `map` no `max`;
   - begins with the same letter: `light` is no `right`;
   - has the same digits in the same order: `button2` is no `button1`;
   - ends alike: with the same letter where the two are of one length, but for its
     last two letters swapped, and in the same last word where that has one or two letters: `speedy` is no `speedx`,
     `buttonB` no `buttonA` and `pin_on` no `pin_in`. *)

(* The names given and the work for each are the program's, so a longer name,
   which nobody misspells by two letters, gets no search. *)
let longest = 32

(* Of so many names at one distance none is the likely one. *)
let most_named = 3

let edits_allowed length = if length <= 2 then 0 else if length <= 7 then 1 else 2

let has_replacements length = length >= 5

(* The fewest edits from [a] to [b], in the table of all their prefixes: row [i]
   and column [j] are for the first [i] letters of [a] and [j] of [b]. *)
let edits a b =
  let replacing = if has_replacements (String.length a) then 1 else 2 in
  let table = Array.make_matrix (String.length a + 1) (String.length b + 1) 0 in
  for i = 0 to String.length a do
    for j = 0 to String.length b do
      table.(i).(j) <-
        (if i = 0 || j = 0 then i + j
         else
           let same = Char.equal a.[i - 1] b.[j - 1] in
           let least =
             min
               (min table.(i - 1).(j) table.(i).(j - 1) + 1)
               (table.(i - 1).(j - 1) + if same then 0 else replacing)
           in
           let swapped =
             i > 1 && j > 1
             && Char.equal a.[i - 1] b.[j - 2]
             && Char.equal a.[i - 2] b.[j - 1]
           in
           if swapped then min least (table.(i - 2).(j - 2) + 1) else least)
    done
  done;
  table.(String.length a).(String.length b)

let is_digit letter = letter >= '0' && letter <= '9'

let digits name = String.of_seq (Seq.filter is_digit (String.to_seq name))

(* What follows the last [_] of [name], or begins at its last capital after a small
   letter. *)
let last_word name =
  let rec from index =
    if index <= 0 then name
    else
      match (name.[index - 1], name.[index]) with
      | _, '_' -> String.sub name (index + 1) (String.length name - index - 1)
      | 'a' .. 'z', 'A' .. 'Z' -> String.sub name index (String.length name - index)
      | _, _ -> from (index - 1)
  in
  String.lowercase_ascii (from (String.length name - 1))

let ends_alike name other =
  let from_end text index =
    if index > String.length text then None
    else Some (Char.lowercase_ascii text.[String.length text - index])
  in
  let same a b = Option.equal Char.equal (from_end name a) (from_end other b) in
  let word = last_word name and other_word = last_word other in
  let short = min (String.length word) (String.length other_word) <= 2 in
  ((not short) || String.equal word other_word)
  && (String.length name <> String.length other
     || same 1 1
     || (same 1 2 && same 2 1))

(* How many edits [candidate] is away from [name], if it is near. *)
let distance ~name candidate =
  let a = String.lowercase_ascii name and b = String.lowercase_ascii candidate in
  let allowed = edits_allowed (String.length a) in
  let comparable =
    String.length a > 0
    && String.length a <= longest
    && abs (String.length a - String.length b) <= allowed
    && String.length b > 0
    && Char.equal a.[0] b.[0]
    && String.equal (digits a) (digits b)
    && ends_alike name candidate
  in
  if String.equal a b then Some 0
  else if not comparable then None
  else
    let edits = edits a b in
    if edits <= allowed then Some edits else None

type t = { names : string list; only_capitals : bool }

let nearest ~name candidates =
  let near =
    List.filter_map
      (fun candidate -> Option.map (fun edits -> (edits, candidate)) (distance ~name candidate))
      candidates
  in
  let least = List.fold_left (fun least (edits, _) -> min least edits) largest_int near in
  let names =
    List.filter_map
      (fun (edits, candidate) -> if Int.equal edits least then Some candidate else None)
      near
  in
  if List.compare_length_with names most_named > 0 then { names = []; only_capitals = false }
  else { names; only_capitals = Int.equal least 0 }
