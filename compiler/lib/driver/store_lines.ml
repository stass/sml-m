(* Store_lines: see store_lines.mli. *)

open Toml_table

type stated = Number of int64 | Bytes of int
type line = { name : string; stated : stated }

type t = {
  top : Toml_table.t;
  table : Toml_table.t option;
  lines : line list;
}

let key = "store"
let header = "[store]"
let bytes_key = "bytes"
let number_line name = Printf.sprintf "%s = 0" (spelled_key name)
let bytes_line name = Printf.sprintf "%s = { %s = 4 }" (spelled_key name) bytes_key

let bytes table name =
  match Toml_table.table table name ~header:(Printf.sprintf "%s %s" header (shown name)) with
  | None ->
    refuse_key table name
      " is neither a whole number nor a number of bytes: write %s for a number that is 0 until the \
       program sets it, or %s for as many as 4 bytes"
      (number_line name) (bytes_line name)
  | Some line ->
    takes_only line [ bytes_key ] ~file:"a line of bytes" ~idle:[];
    if not (states line bytes_key) then
      refuse_key table name " states no %s, the most that the value can have: write %s, or as many as it needs"
        bytes_key (bytes_line name);
    Bytes (between line bytes_key ~least:1 ~most:Store.greatest_bytes)

let line table name =
  { name;
    stated =
      (match integer_or_none table name with
       | None -> bytes table name
       | Some _ ->
         Number
           (wide_between table name ~least:(Int64.of_int32 Int32.min_int)
              ~most:(Int64.of_int32 Int32.max_int))) }

(* What the value takes of a snapshot, at its most. *)
let room { stated; _ } =
  Store.entry_size + (match stated with Number _ -> Store.number_bytes | Bytes most -> most)

(* A snapshot has room for all the values of a program, each at its most. *)
let refuse_without_room table lines =
  let total = List.fold_left (fun sum line -> sum + room line) 0 lines in
  let rec fits left = function
    | [] -> ()
    | line :: _ when room line > left ->
      refuse_key table line.name
        " does not fit: a board keeps %d bytes for a program, where a number takes %d and a value of \
         bytes %d more than its most, and the lines of the file take %d: leave lines out%s"
        Store.entries_bytes (Store.entry_size + Store.number_bytes) Store.entry_size total
        (if List.exists (fun { stated; _ } -> match stated with Bytes _ -> true | Number _ -> false) lines
         then ", or state fewer bytes" else "")
    | line :: rest -> fits (left - room line) rest
  in
  fits Store.entries_bytes lines

let of_top top =
  if not (states top key) then { top; table = None; lines = [] }
  else
    match table top key ~header with
    | None ->
      refuse_key top key " is not a table: write %s and under it a line for each value, as in %s"
        header (number_line "best")
    | Some table as found ->
      let lines = List.map (line table) (keys table) in
      refuse_without_room table lines;
      { top; table = found; lines }
