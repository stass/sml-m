(* Sample_rate: see the interface.

   The weights are one curve, a sine over its angle under a Blackman window,
   tabled from its middle to its end and read between two entries by a straight
   line.  For each pair of rates the curve is stretched to the lower one, so no
   rate has a table of its own.  All numbers are whole: [one] stands for 1 in the
   curve's making, [weight_one] in the table.

   Entry point: [converted].  Caller: Sound_table. *)

open Wide

let per_second = 16_000
let least = 8_000
let most = 48_000

let length ~rate count =
  let rate = Int64.of_int rate in
  Int64.to_int (((Int64.of_int count *| Int64.of_int per_second) +| rate -| 1L) /| rate)

(* {1 The curve} *)

let one_bits = 28
let one = Int64.shift_left 1L one_bits
let weight_bits = 24

(* The angle of half a turn, in units of [one]. *)
let half_turn = 843_314_857L

(* The sine of [part] of [whole] half turns.  Of a turn's four quarters the
   series sees the first, where eight terms are more than [one] can tell
   apart. *)
let sine ~part ~whole =
  let part = part mod (2 * whole) in
  let sign = if part >= whole then -1L else 1L in
  let part = part mod whole in
  let nearer = Int64.of_int (Int.min part (whole - part)) in
  let angle = half_turn *| nearer /| Int64.of_int whole in
  let square = Int64.shift_right (angle *| angle) one_bits in
  let sum = ref 0L and term = ref angle in
  for index = 1 to 8 do
    let divisor = Int64.of_int (2 * index * ((2 * index) + 1)) in
    sum := !sum +| !term;
    term := Int64.neg (Int64.shift_right (!term *| square) one_bits) /| divisor
  done;
  sign *| !sum

let cosine ~part ~whole = sine ~part:((2 * part) + whole) ~whole:(2 * whole)

(* The curve is zero at each whole number of crossings from its middle, and is
   cut off at the last. *)
let crossings = 32
let entries_per_crossing = 256
let entries = crossings * entries_per_crossing

let window entry =
  let once = cosine ~part:entry ~whole:entries in
  let twice = cosine ~part:(2 * entry) ~whole:entries in
  ((42L *| one) +| (50L *| once) +| (8L *| twice)) /| 100L

let sine_over_angle entry =
  if entry = 0 then one
  else
    let angle = half_turn *| Int64.of_int entry /| Int64.of_int entries_per_crossing in
    sine ~part:entry ~whole:entries_per_crossing *| one /| angle

(* One entry more than are read as the lower of two.  Made once, whatever the
   number of sounds: many short ones cost no more than their samples. *)
let curve =
  lazy
    (Iarray.init (entries + 1) (fun entry ->
         let shift = (2 * one_bits) - weight_bits in
         Int64.shift_right (sine_over_angle entry *| window entry) shift))

(* {1 The conversion} *)

(* The parts of the way from one entry to the next. *)
let part_bits = 12
let parts = 1 lsl part_bits

(* The curve's first zero is that of a low pass at this part of the lower rate's
   half, which leaves the rest of the half for the pass to end in. *)
let pass_part = 23
let pass_whole = 25

(* How far on the curve, in parts of an entry, two samples of the file are
   apart. *)
let stretch ~rate =
  let passed = Int64.of_int (Int.min rate per_second * pass_part) in
  let turned = Int64.of_int (entries_per_crossing * parts) in
  passed *| turned /| Int64.of_int (pass_whole * rate)

(* The weight at [distance] from the middle, in parts of the curve's entries. *)
let weight curve distance =
  let entry = distance asr part_bits in
  if entry >= entries then 0L
  else
    let part = distance land (parts - 1) in
    let lower = Iarray.get curve entry and upper = Iarray.get curve (entry + 1) in
    let below = Int64.of_int (parts - part) and above = Int64.of_int part in
    Int64.shift_right ((lower *| below) +| (upper *| above)) part_bits

(* A sample is below 2^31 and a weight at most 2^24, and the weights of one
   result, whatever their signs, come to less than 2^28, so a sum has room.  The
   weights' own sum is from 2^24 to 2^26, so it divides. *)
let resampled ~rate samples =
  let count = Iarray.length samples in
  let curve = Lazy.force curve in
  let stretch = stretch ~rate in
  let reach = Int64.to_int (Int64.of_int (entries * parts) /| stretch) + 1 in
  let wide_second = Int64.of_int per_second in
  let farthest = Int64.of_int (entries * parts) in
  let result number =
    (* In parts of a sample of the file, of which there are [per_second]. *)
    let instant = Int64.of_int number *| Int64.of_int rate in
    let middle = Int64.to_int (instant /| wide_second) in
    let sum = ref 0L and weights = ref 0L in
    for index = middle - reach to middle + reach do
      let apart = Int64.abs ((Int64.of_int index *| wide_second) -| instant) in
      let distance = Int64.min farthest (apart *| stretch /| wide_second) in
      let weight = weight curve (Int64.to_int distance) in
      weights := !weights +| weight;
      if index >= 0 && index < count then
        sum := !sum +| (weight *| Iarray.get samples index)
    done;
    !sum /| !weights
  in
  Iarray.init (length ~rate count) result

let converted ~rate samples = if rate = per_second then samples else resampled ~rate samples
