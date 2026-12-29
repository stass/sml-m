(** Clash: what to write where a value of one type stands in the place of
    another. *)

(** How the value is written: `()` itself, a name, or anything else. *)
type argument = Unit | Named | Computed

(** The function [name], with [earlier] the number of its arguments before this one: 1 at
    `b` of `f a b`. *)
type called = { name : Ast.long_name; earlier : int }

(** What was applied to the value: a function, by its name as written where it has one,
    with the type of its result; or an operator, with the type of its result and, where
    a function is called by name on its left, as `f` in `f x ^ y`, that function's name and
    the type of what it takes. *)
type applied =
  | Function of { called : called option; range : Types.t; argument : argument }
  | Operator of { symbol : string; range : Types.t; left_call : (Ast.long_name * Types.t) option }

(** [takes_more_than earlier entry] is whether the function [entry] itself takes another
    argument after [earlier] of them.  [List.hd] takes one, though what it gives may be a
    function that takes the next. *)
val takes_more_than : int -> Env.entry -> bool

(** [place applied] is where the value stands: "the argument of `Log.line`", "the second
    argument of `List.map`", "the two sides of `^`". *)
val place : applied -> string

(** [conversions env ~expected ~found] is the functions in the structures of [env]
    that make the type expected of the type found, looking into the parts of two tuples
    of one length: every such function where the type expected is a structure's own, as
    [Screen.create], and one whose name says so where it is [string] or a number, as
    [Int.toString].  None where there are more than a text names. *)
val conversions : Env.t -> expected:Types.t -> found:Types.t -> string list

(** [advice ~applied ~expected ~found ~conversions] is what follows the mismatch of two
    types, opening with a semicolon, or nothing: which value of several is wrong, how
    many a function takes, that a function lacks its argument, how a value of the type
    expected is written, or the names of [conversions]. *)
val advice :
  applied:applied option ->
  expected:Types.t ->
  found:Types.t ->
  conversions:string list ->
  string

type number = Integer_number | Float_number | Not_a_number

(** What kind of number the type is. *)
val number : Types.tycon -> number
