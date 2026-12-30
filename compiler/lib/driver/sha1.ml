(* Sha1: see sha1.mli.  The names are those of FIPS 180-4, 6.1. *)

let block_bytes = 64
let word_bits = 32

let rotated value by =
  Int32.logor (Int32.shift_left value by) (Int32.shift_right_logical value (word_bits - by))

let either = Int32.logxor
let both = Int32.logand

(* The text, a one bit, zeros to the end of a block and, last in it, the count of
   the text's bits in eight bytes. *)
let padded text =
  let length = String.length text in
  let count = Bytes.create 8 in
  Bytes.set_int64_be count 0 (Int64.of_int (8 * length));
  let zeros = (block_bytes - 1 - 8 - length) land (block_bytes - 1) in
  String.concat "" [ text; "\x80"; String.make zeros '\000'; Bytes.to_string count ]

(* The 80 words that the steps over the block at [from] take, one each. *)
let schedule text ~from =
  let words = Array.make 80 0l in
  for t = 0 to 79 do
    words.(t) <-
      (if t < 16 then String.get_int32_be text (from + (4 * t))
       else
         rotated
           (either (either words.(t - 3) words.(t - 8)) (either words.(t - 14) words.(t - 16)))
           1)
  done;
  words

(* The function and the constant of the step [t]. *)
let mixed t b c d =
  if t < 20 then (either (both b c) (both (Int32.lognot b) d), 0x5A827999l)
  else if t < 40 then (either b (either c d), 0x6ED9EBA1l)
  else if t < 60 then (either (both b c) (either (both b d) (both c d)), 0x8F1BBCDCl)
  else (either b (either c d), 0xCA62C1D6l)

let after_block text (h0, h1, h2, h3, h4) from =
  let words = schedule text ~from in
  let step (a, b, c, d, e) t =
    let f, k = mixed t b c d in
    (List.fold_left Int32.add (rotated a 5) [ f; e; k; words.(t) ], a, rotated b 30, c, d)
  in
  let a, b, c, d, e = List.fold_left step (h0, h1, h2, h3, h4) (List.init 80 Fun.id) in
  (Int32.add h0 a, Int32.add h1 b, Int32.add h2 c, Int32.add h3 d, Int32.add h4 e)

let digest text =
  let text = padded text in
  let blocks = List.init (String.length text / block_bytes) (fun at -> at * block_bytes) in
  let first = (0x67452301l, 0xEFCDAB89l, 0x98BADCFEl, 0x10325476l, 0xC3D2E1F0l) in
  let h0, h1, h2, h3, h4 = List.fold_left (after_block text) first blocks in
  let digest = Bytes.create 20 in
  List.iteri
    (fun at half -> Bytes.set_int32_be digest (4 * at) half)
    [ h0; h1; h2; h3; h4 ];
  Bytes.to_string digest
