(* Mu_law: see the interface.

   The law's own numbers are of 16 bits: 132 is added to a level, the highest bit
   of the sum then tells one of eight segments, each twice as long as the one
   before, and the four bits below it a step of the segment.  Here they stand 16
   bits higher.  A byte is sent with every bit turned over.

   Entry point: [encoded].  Caller: Sound_table. *)

open Wide

let scale_bits = 16
let bias = Int64.shift_left 132L scale_bits
let greatest = Int64.shift_left 32_767L scale_bits -| bias

(* The highest bit of a level in the first segment, and the bits of a step. *)
let first_segment_bit = scale_bits + 7
let step_bits = 4

let byte sample =
  let level = Int64.min (Int64.abs sample) greatest +| bias in
  let from bit = Int64.shift_right_logical level bit in
  let rec segment_of segment =
    if Int64.equal (from (first_segment_bit + segment + 1)) 0L then segment else segment_of (segment + 1)
  in
  let segment = segment_of 0 in
  let step = Int64.to_int (Int64.logand (from (first_segment_bit + segment - step_bits)) 0xFL) in
  let sign = if Int64.compare sample 0L < 0 then 0x80 else 0 in
  Char.chr (lnot (sign lor (segment lsl step_bits) lor step) land 0xFF)

let encoded samples = String.init (Iarray.length samples) (fun index -> byte (Iarray.get samples index))
