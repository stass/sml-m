(* The method is Threefry with two words of 32 bits: rounds that add, turn and
   exclusive-or two words of a counter, with two words of a key added before the
   first and after every fourth. *)

let word value = value land 0xFFFFFFFF

let turns =
  [| Chance.rotation_0; Chance.rotation_1; Chance.rotation_2; Chance.rotation_3;
     Chance.rotation_4; Chance.rotation_5; Chance.rotation_6; Chance.rotation_7 |]

let turned value ~by = word (value lsl by) lor (value lsr (32 - by))

let number ~start ~app ({ slot; generation } : Value.address) ~count =
  let first = word (start + app) and second = word slot in
  let key = [| first; second; first lxor second lxor Chance.key_parity |] in
  let keyed round (x, y) =
    if round mod Chance.rounds_a_key <> 0 then (x, y)
    else
      let added = round / Chance.rounds_a_key in
      (word (x + key.(added mod 3)), word (y + key.((added + 1) mod 3) + added))
  in
  let rec mixed round (x, y) =
    if round = Chance.rounds then x
    else
      let x = word (x + y) in
      let y = turned y ~by:turns.(round mod Chance.rotations) lxor x in
      mixed (round + 1) (keyed (round + 1) (x, y))
  in
  mixed 0 (keyed 0 (word count, word generation))

type t = { start : int; app : int; address : Value.address; mutable drawn : int }

let row ~start ~app address = { start; app; address; drawn = 0 }

let next row =
  let { start; app; address; drawn } = row in
  row.drawn <- drawn + 1;
  number ~start ~app address ~count:drawn
