(* The contract is in the interface.  No intermediate leaves 63 bits: a sum is
   compared with [time_end] before it is made. *)

open Wide

type ticks = int64

let time_end = 0x3FFF_FFFF_FFFF_FFFFL
let microseconds_per_second = 1_000_000L
let missed_max = 0x7FFF_FFFFL

let after clock duration =
  if Int64.compare duration (time_end -| clock) > 0 then time_end else clock +| duration

(* The seconds and the rest are converted apart, so no product of the rest
   passes 10^15. *)
let ticks ~hz microseconds =
  let hz = Int64.of_int hz in
  let part divide =
    match divide microseconds (Exact.of_unsigned_int64 microseconds_per_second) with
    | Some part -> Exact.low_bits part
    | None -> Internal_error.unlocated "Logical_time: a second of no microseconds"
  in
  let seconds = part Exact.floor_divide and rest = part Exact.floor_modulo in
  if Int64.compare seconds (time_end /| hz) > 0 then time_end
  else
    let rounded_up = ((rest *| hz) +| microseconds_per_second -| 1L) /| microseconds_per_second in
    after (seconds *| hz) rounded_up

let period ~hz microseconds = Int64.max 1L (ticks ~hz microseconds)

let of_word word =
  if Exact.compare word (Exact.of_unsigned_int64 time_end) >= 0 then time_end
  else Exact.low_bits word

let late ~clock ~due ~period =
  let passed = (clock -| due) /| period in
  (passed +| 1L, after (due +| (passed *| period)) period)

let pending ~held ~more =
  if Int64.compare more (missed_max +| 1L -| held) > 0 then missed_max +| 1L else held +| more

let missed ~count = Int64.pred count

type receive_by = Takes | Waits | Times_out

let receive_by ~has_record ~clock ~deadline =
  if has_record then Takes else if Int64.compare clock deadline < 0 then Waits else Times_out
