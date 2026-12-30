(** Work: how much one build of a program may do, counted in steps.

    A build can grow far past the source it starts from in two ways: a function
    is compiled once for each type it is used at, and the tree of a match
    repeats a guard on each path that reaches its rule.  Both are counted
    here, against one limit for the program, and so is each build made
    after a stage refused one, since a program is built in many ways before it is
    refused.  So a source of a few lines cannot take a computer's memory or
    hold it for minutes: its build ends, or is refused.

    Steps are counted and never timed, so a program is refused on every
    computer or on none. *)

(** The steps one build has taken. *)
type t

(** Raised where the steps pass the limit, and again at every step after. *)
exception Exhausted

(** The most steps the build of a program takes. *)
val limit : int

(** No step taken yet.  [limit] is another limit, for a test. *)
val fresh : ?limit:int -> unit -> t

(** The steps taken so far, to go on from apart: what the builds made of one
    prepared program each start with. *)
val copy : t -> t

(** [code t nodes] counts [nodes] nodes of code made: expressions and patterns
    of a function at one instance, or cells of a match's tree and nodes of its
    guards' copies. *)
val code : t -> int -> unit

(** [again t nodes] counts one more build of a program whose code, its matches
    compiled, has [nodes] nodes (Core_tree.size). *)
val again : t -> int -> unit

(** [types t nodes] counts [nodes] nodes of types walked, each a small part of
    what a node of code costs. *)
val types : t -> int -> unit

(** The steps taken. *)
val spent : t -> int

(** What [steps] are of the limit, in hundredths. *)
val percent : t -> int -> int
