(** Env: the environment, what each value name, type name and structure
    name in scope means, and what each signature name does.  The four are
    separate name spaces, as in SML: a value, a type, a structure and a
    signature may have one name.  A structure means the environment its body
    made, what its declarations bound and nothing of the scope around it.  It
    declares no signature, so opening one brings none. *)

type entry =
  | Value of { var : Value_var.t; scheme : Types.scheme }
  | Constructor of { con : Constructor.t; scheme : Types.scheme }
  | Constructor_value of { con : Constructor.t; scheme : Types.scheme }
      (** a constructor an opaque signature exports as a value, at the
          scheme the signature specifies: it builds as the constructor
          does, and no pattern names it *)
  | Primitive of Primitive.reference
      (** a primitive the compiler computes: an overloaded initial name
          ([~], [abs]), typed at each use, or a member of the structure
          [Primitive] the Basis is elaborated with *)
  | Build of unit Build_form.destination
      (** a build function, which is no value: it stands only as the head
          of a build, applied to its destination's builder shape *)
  | Spawn
      (** [Process.spawn], which is no value: it stands only applied to a pair
          whose first component names the function that the new process starts
          at *)

type t

(** What a type name means.  [definition] quantifies its parameters, in
    order, over the type it stands for (Types.apply): a datatype applied
    to them, or an abbreviation's expansion.  [constructors] binds what a
    datatype replication of the name binds beside it, one environment that
    every replication opens: the constructors of a datatype under its own
    name or a replication's, each with its scheme as this name's scope sees
    it, and nothing for an abbreviation or an abstract type.  [::] is not
    among them, since no name binds it (Initial). *)
type type_meaning = { definition : Types.scheme; constructors : t }

(** A signature as written: its specifications, elaborated in the environment
    [written_in] of its declaration at each ascription. *)
type signature = { written_in : t; specifications : Ast.specification Ast.node list }

(** One name a declaration or pattern binds. *)
type binding =
  | Value_name of { name : string; entry : entry }
  | Type_name of { name : string; meaning : type_meaning }
  | Structure_name of { name : string; structure : t }
  | Signature_name of { name : string; signature : signature }
  | Opened of t
      (** every name a structure binds, as [open] adds them, each
          shadowing a binding of its name in its name space *)

val empty : t

(** [find env name] is what the value name [name] means in [env], if it is
    bound. *)
val find : t -> string -> entry option

(** [find_type env name] is what the type name [name] means in [env], if
    it is bound. *)
val find_type : t -> string -> type_meaning option

(** [abbreviation name definition] binds the type name [name] to a type
    whose constructors it does not bring. *)
val abbreviation : string -> Types.scheme -> binding

(** [constructor_scope constructors] binds each constructor to its name. *)
val constructor_scope : (Constructor.t * Types.scheme) list -> t

(** [constructors env] is the constructors [env] binds, in order of name. *)
val constructors : t -> (Constructor.t * Types.scheme) list

(** [find_structure env path] is the structure [path] names in [env], if
    each name along it is bound: [["A"; "B"]] is the structure [B] that
    [A] declares.  The empty path names [env] itself. *)
val find_structure : t -> string list -> t option

(** [find_signature env name] is the signature that [name] means in [env], if it
    is bound. *)
val find_signature : t -> string -> signature option

(** [extend env bindings] is [env] with [bindings] added in order, each
    shadowing an earlier binding of its name in its name space. *)
val extend : t -> binding list -> t

(** [bindings env] is what [env] binds, one binding per name, each
    value, type, structure and signature name in order of name: [extend empty
    (bindings env)] binds what [env] does. *)
val bindings : t -> binding list

(** The kinds of name, each looked up apart from the others, but for the
    constructors, which are those values that a pattern may apply. *)
type space = Values | Constructors | Types | Structures | Signatures

(** [names env space] is every name of [space] that [env] binds, in order. *)
val names : t -> space -> string list

(** [binds env space name] is whether [name] is one of [names env space]. *)
val binds : t -> space -> string -> bool

(** [structures env] is the structures that [env] binds, in order of name. *)
val structures : t -> (string * t) list

(** Of structures in order of name, each that has two names, as I32 and Int or F64
    and Real, once: by the name that sorts later, which is the one SML knows.  Its work is the square
    of their number. *)
val without_second_names : (string * t) list -> (string * t) list

(** [size env] is how many names opening [env] brings, those of its values,
    types and structures: the work of opening it. *)
val size : t -> int
