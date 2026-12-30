(* Work: a counter with a limit. *)

type t = { most : int; mutable spent : int }

exception Exhausted

(* Some thirty times what the largest program of the tree takes. *)
let limit = 1 lsl 23

(* What a node of code takes against a node of a type, by the time and the
   memory that the builds of programs made mostly of either took. *)
let steps_per_code_node = 16

(* What a node of code takes in a build made again, whose code is made
   already. *)
let steps_per_node_again = 8

let fresh ?(limit = limit) () = { most = limit; spent = 0 }
let copy t = { t with spent = t.spent }
let spent t = t.spent
let percent t steps = 100 * steps / t.most

let add t steps =
  t.spent <- t.spent + steps;
  if t.spent > t.most then raise Exhausted

let types t nodes = add t nodes
let code t nodes = add t (steps_per_code_node * nodes)
let again t nodes = add t (steps_per_node_again * nodes)
