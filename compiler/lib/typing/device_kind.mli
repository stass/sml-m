(** Device_kind: what a declaration states of a kind of device, in its canonical
    form, and what the compiler reads off it.  Kind makes one of a text. *)

type scalar = Bool | Integer of Types.integer
type form = Call | Take | Take_prefix | Fill
type error_case = { case : string; carries : scalar list }

type operation = {
  operation : string;
  form : form;
  arguments : scalar list;
  results : scalar list;
  errors : error_case list;
  price : int;
}

(** What a parameter admits: a flag; the integers from [least] to [greatest], of a
    type of one word; one of a closed list of words, in the declaration's order;
    a string of [least] to [greatest] bytes; or a pad of the board, a device of
    [pad_kind] beside the device's own, which the driver leaves at the end policy
    [left_at] of that kind, which it also reads where a [pull] is stated, one of
    the words of [pull_parameter] of [input_kind], and which a line may leave out
    where it is [optional]. *)
type values =
  | Flag
  | Integers of { integer : Types.integer; least : int64; greatest : int64 }
  | Words of string list
  | Bytes of { least : int; greatest : int }
  | Pad of { left_at : string; pull : string option; optional : bool }

(** A parameter of a kind, and the number of the value that a build states where
    a program's project file states none: a flag's is 0 or 1, and a word's its
    place in its list.  A string of bytes has none, nor has a pad. *)
type parameter = { parameter : string; values : values; default : int64 option }

(** Whether a line may leave the parameter out: it has a default, or is an optional
    pad. *)
val may_be_left_out : parameter -> bool

val is_string : parameter -> bool

(** The kind of the devices that a pad is one of. *)
val pad_kind : string

(** The kind by whose devices a pad is read, and its parameter for the pull. *)
val input_kind : string

val pull_parameter : string

(** A kind.  [setting] says that a need of it may be a setting: a device that an
    app configures and that no process of it holds. *)
type t = {
  name : string;
  identification : string;
  operations : operation list;
  ends : string list;
  default_end : string;
  parameters : parameter list;
  identity : string list;
  setting : bool;
}

(** The kinds of one structure.  That of [basis] is the Basis's own: it is made
    for the Basis alone, which declares what programs have in its place. *)
type structure = { structure : string; basis : bool; kinds : t list }

(** The kind of the name, with its structure's, that one of the structures declares. *)
val named : structure list -> string -> t

(** [end_number kind word] is the number by which a request asks for that end
    policy of [kind], if it is one: it counts from 1, in the order of [ends]. *)
val end_number : t -> string -> int option

(** The words that an operation's arguments cross in, and those of its answer:
    a status where it can fail, and the widest of its results and of what a case
    carries. *)
val argument_words : operation -> int

val answer_words : operation -> int

val words : scalar list -> int

(** The type of whole words at which a driver answers a scalar: the scalar's own
    where any word is a value of it. *)
val raw : scalar -> Types.integer

(** The type at which each part of a call's answer comes from the driver: of
    whole words, so that no word it answers is a value its type lacks.  The
    status comes first, where there is one: 0 for success, and otherwise the
    place of the case among the declared ones, from 1. *)
val answers : operation -> Types.integer list

(** An operation of the kind of the name [kind], with the number that an
    instruction names it by. *)
type call = { kind : string; number : int; called : operation }

(** The operations of a kind, in the order of their numbers. *)
val calls : t -> call list

(** ["Pin.output.set"], for a diagnostic. *)
val spelled : call -> string

(** Whether the operation is one step, which lends no memory. *)
val is_call : call -> bool
