(** Checked_int: OCaml's integers held to 31 bits, in every build of the compiler.

    An [int] has 63 bits in a native build and 31 in a WebAssembly module, where
    a result that does not fit loses its high bits without a word.  So that a
    program gives the same image in both or none in one, the compiler computes
    in 31 bits everywhere: this module is opened in each of its files, and what
    it declares stands in the place of the standard library's.  Every operation
    is exact, or raises [Int_too_wide].

    What may need more has a type of its own width: a word of 32 bits is
    an [int32], a number of up to 64 an [int64], any other an [Exact.t].

    A name whose value differs between the two builds is [Width_dependent]
    here, so a file that reads it does not compile.  Not listed below, and the
    standard library's own: what cannot leave 31 bits when its operands are
    within them ([mod], [land], [lor], [lxor], [lnot], the comparisons).  A
    negative number printed as a pattern ([%x], [%o], [%u]) is not hidden, and
    has the build's width. *)

(** A number that 31 bits do not hold.  It should have had a wider type, so it is
    a defect of the compiler unless a size that the program states is absurd; its
    entry says both. *)
exception Int_too_wide

type width_dependent = Width_dependent

(** The greatest of the integers, 2^30 - 1. *)
val largest_int : int

val ( + ) : int -> int -> int
val ( - ) : int -> int -> int
val ( * ) : int -> int -> int
val ( / ) : int -> int -> int
val ( ~- ) : int -> int
val succ : int -> int
val pred : int -> int
val abs : int -> int
val incr : int ref -> unit
val decr : int ref -> unit

(** [n lsl by] is [n * 2^by], so no set bit is lost. *)
val ( lsl ) : int -> int -> int

(** [n lsr by], of an [n] that is not negative: the bits that a negative number
    has above the sign depend on the width. *)
val ( lsr ) : int -> int -> int

val ( asr ) : int -> int -> int
val max_int : width_dependent
val min_int : width_dependent
val int_of_float : float -> int
val truncate : float -> int

(** [Failure] or [None] for a text that is no number of 31 bits. *)
val int_of_string : string -> int

val int_of_string_opt : string -> int option

module Int : sig
  type t = int

  val zero : int
  val one : int
  val neg : int -> int
  val add : int -> int -> int
  val sub : int -> int -> int
  val mul : int -> int -> int
  val div : int -> int -> int
  val rem : int -> int -> int
  val succ : int -> int
  val pred : int -> int
  val abs : int -> int
  val equal : int -> int -> bool
  val compare : int -> int -> int
  val min : int -> int -> int
  val max : int -> int -> int
  val to_float : int -> float
  val to_string : int -> string
end

module Int32 : sig
  include module type of struct
    include Stdlib.Int32
  end

  val to_int : int32 -> int
  val unsigned_to_int : int32 -> int option
end

module Int64 : sig
  include module type of struct
    include Stdlib.Int64
  end

  val to_int : int64 -> int
  val unsigned_to_int : int64 -> int option
end

(** Arithmetic over [int64], for a file whose numbers are wide.  It wraps at 64
    bits, alike in every build. *)
module Wide : sig
  val ( +| ) : int64 -> int64 -> int64
  val ( -| ) : int64 -> int64 -> int64
  val ( *| ) : int64 -> int64 -> int64
  val ( /| ) : int64 -> int64 -> int64
end

module Nativeint : sig end

module Float : sig
  include module type of struct
    include Stdlib.Float
  end

  val to_int : float -> int
end

module Sys : sig
  include module type of struct
    include Stdlib.Sys
  end

  val int_size : width_dependent
  val word_size : width_dependent
  val max_string_length : width_dependent
  val max_array_length : width_dependent
  val max_floatarray_length : width_dependent
end

(** The way around this module is closed. *)
module Stdlib : sig
  type ('a, 'error) result = ('a, 'error) Stdlib.result = Ok of 'a | Error of 'error

  val compare : 'a -> 'a -> int
end
