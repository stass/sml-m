(* Store_lines: see store_lines.mli. *)

open Toml_table

type number = { name : string; first : int64 }

type t = {
  top : Toml_table.t;
  table : Toml_table.t option;
  numbers : number list;
}

let key = "store"
let header = "[store]"
let example = "0"

(* A snapshot has room for each value of a program with what it is kept under. *)
let most_numbers = Store.entries_bytes / (Store.entry_size + Store.number_bytes)

let number table name =
  match integer_or_none table name with
  | None ->
    refuse_key table name
      " is not a whole number: write the one that it is until the program sets it, as in %s = %s"
      (spelled_key name) example
  | Some _ ->
    { name;
      first =
        wide_between table name ~least:(Int64.of_int32 Int32.min_int) ~most:(Int64.of_int32 Int32.max_int) }

let of_top top =
  if not (states top key) then { top; table = None; numbers = [] }
  else
    match table top key ~header with
    | None ->
      refuse_key top key " is not a table: write %s and under it a line for each value, as in best = %s"
        header example
    | Some table as found ->
      let numbers = List.map (number table) (keys table) in
      (match List.nth_opt numbers most_numbers with
       | Some { name; _ } ->
         refuse_key table name
           " is one too many: a board keeps %d numbers for a program, and the file states %d: leave \
            lines out"
           most_numbers (List.length numbers)
       | None -> ());
      { top; table = found; numbers }
