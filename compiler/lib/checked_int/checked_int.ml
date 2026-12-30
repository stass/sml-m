(* Checked_int: see checked_int.mli.

   Whether a result fits is asked in one of two ways, by the width of the
   build's own [int].  A wide one holds the exact result, which is compared with
   the ends of 31 bits.  One of 31 bits has wrapped it already, and the operands
   tell.  The build knows its width, so each keeps one way alone. *)

exception Int_too_wide

type width_dependent = Width_dependent

let too_wide () = raise Int_too_wide
let bits = 31
let largest_int = 0x3FFF_FFFF
let least_int = -largest_int - 1
let wide = Stdlib.Sys.int_size > bits
let[@inline] fits n = n >= least_int && n <= largest_int

(* Int64 and Float know the exact value of [n]. *)
let[@inline] kept exact n = if exact && fits n then n else too_wide ()

(* The sum of two numbers of one sign has that sign. *)
let[@inline] ( + ) a b =
  let sum = Stdlib.( + ) a b in
  kept (wide || (a lxor sum) land (b lxor sum) >= 0) sum

let[@inline] ( - ) a b =
  let difference = Stdlib.( - ) a b in
  kept (wide || (a lxor b) land (a lxor difference) >= 0) difference

(* A float holds every product below 2^53, and no greater one equals an [int]. *)
let[@inline] ( * ) a b =
  let product = Stdlib.( * ) a b in
  kept (wide || Float.of_int a *. Float.of_int b = Float.of_int product) product

let[@inline] ( ~- ) n = 0 - n

(* The one quotient that does not fit is the least number's by -1. *)
let[@inline] ( / ) a b = if b = -1 then -a else Stdlib.( / ) a b
let[@inline] succ n = n + 1
let[@inline] pred n = n - 1
let[@inline] abs n = if n < 0 then -n else n
let[@inline] incr counter = counter := !counter + 1
let[@inline] decr counter = counter := !counter - 1
let[@inline] shift_of by = if by < 0 then too_wide () else if by < bits then by else bits - 1

let[@inline] ( lsl ) n by =
  if by >= bits && n <> 0 then too_wide ()
  else
    let by = shift_of by in
    let shifted = Stdlib.( lsl ) n by in
    kept (Stdlib.( asr ) shifted by = n) shifted

let[@inline] ( lsr ) n by = if n < 0 then too_wide () else Stdlib.( lsr ) n (shift_of by)
let[@inline] ( asr ) n by = Stdlib.( asr ) n (shift_of by)
let max_int = Width_dependent
let min_int = Width_dependent

let int_of_float x =
  if x > Float.of_int least_int -. 1. && x < Float.of_int largest_int +. 1. then
    Stdlib.int_of_float x
  else too_wide ()

let truncate = int_of_float

let of_int64_opt wide =
  let n = Stdlib.Int64.to_int wide in
  if Stdlib.Int64.equal (Stdlib.Int64.of_int n) wide && fits n then Some n else None

(* Read as 64 bits, digits mean the same in every build.  Those of another base that
   fill all 64 are a negative pattern, which is no number written without a sign. *)
let int_of_string_opt text =
  match Option.bind (Stdlib.Int64.of_string_opt text) of_int64_opt with
  | Some n when n < 0 && not (Stdlib.String.starts_with ~prefix:"-" text) -> None
  | read -> read

let int_of_string text =
  match int_of_string_opt text with Some n -> n | None -> failwith "int_of_string"

module Int = struct
  type t = int

  let zero = 0
  let one = 1
  let neg = ( ~- )
  let add = ( + )
  let sub = ( - )
  let mul = ( * )
  let div = ( / )
  let rem = ( mod )
  let succ = succ
  let pred = pred
  let abs = abs
  let equal = Stdlib.Int.equal
  let compare = Stdlib.Int.compare
  let min = Stdlib.Int.min
  let max = Stdlib.Int.max
  let to_float = Stdlib.Int.to_float
  let to_string = Stdlib.Int.to_string
end

module Int32 = struct
  include Stdlib.Int32

  let[@inline] to_int value =
    let n = Stdlib.Int32.to_int value in
    kept (Stdlib.Int32.equal (Stdlib.Int32.of_int n) value) n

  let unsigned_to_int value =
    let n = Stdlib.Int32.to_int value in
    if Stdlib.Int32.equal (Stdlib.Int32.of_int n) value && n >= 0 && fits n then Some n else None
end

module Int64 = struct
  include Stdlib.Int64

  let[@inline] to_int value =
    let n = Stdlib.Int64.to_int value in
    kept (Stdlib.Int64.equal (Stdlib.Int64.of_int n) value) n

  let unsigned_to_int value = if Stdlib.Int64.compare value 0L < 0 then None else of_int64_opt value
end

module Wide = struct
  let[@inline] ( +| ) a b = Int64.add a b
  let[@inline] ( -| ) a b = Int64.sub a b
  let[@inline] ( *| ) a b = Int64.mul a b
  let[@inline] ( /| ) a b = Int64.div a b
end

module Nativeint = struct end

module Float = struct
  include Stdlib.Float

  let to_int = int_of_float
end

module Sys = struct
  include Stdlib.Sys

  let int_size = Width_dependent
  let word_size = Width_dependent
  let max_string_length = Width_dependent
  let max_array_length = Width_dependent
  let max_floatarray_length = Width_dependent
end

module Stdlib = struct
  type ('a, 'error) result = ('a, 'error) Stdlib.result = Ok of 'a | Error of 'error

  let compare = Stdlib.compare
end
