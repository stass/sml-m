(* The method is Threefry with two words of 32 bits: rounds that add, turn and
   exclusive-or two words of a counter, with two words of a key added before the
   first and after every fourth. *)

open Wide

let word value = Int64.logand value 0xFFFF_FFFFL

let turns =
  [| Chance.rotation_0; Chance.rotation_1; Chance.rotation_2; Chance.rotation_3;
     Chance.rotation_4; Chance.rotation_5; Chance.rotation_6; Chance.rotation_7 |]

let parity = Int64.of_int Chance.key_parity

let turned value ~by =
  Int64.logor (word (Int64.shift_left value by)) (Int64.shift_right_logical value (32 - by))

let number ~start ~app ({ slot; generation } : Value.address) ~count =
  let first = word (start +| Int64.of_int app) and second = Int64.of_int slot in
  let key = [| first; second; Int64.logxor (Int64.logxor first second) parity |] in
  let keyed round (x, y) =
    if round mod Chance.rounds_a_key <> 0 then (x, y)
    else
      let added = round / Chance.rounds_a_key in
      ( word (x +| key.(added mod 3)),
        word (y +| key.((added + 1) mod 3) +| Int64.of_int added) )
  in
  let rec mixed round (x, y) =
    if round = Chance.rounds then x
    else
      let x = word (x +| y) in
      let y = Int64.logxor (turned y ~by:turns.(round mod Chance.rotations)) x in
      mixed (round + 1) (keyed (round + 1) (x, y))
  in
  mixed 0 (keyed 0 (Int64.of_int count, Int64.of_int generation))

type t = { start : int64; app : int; address : Value.address; mutable drawn : int }

let row ~start ~app address = { start; app; address; drawn = 0 }

let next row =
  let { start; app; address; drawn } = row in
  row.drawn <- drawn + 1;
  number ~start ~app address ~count:drawn
