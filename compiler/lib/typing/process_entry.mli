(** Process_entry: the function at which the processes of an app start, by the
    name that the app's manifest or the compiler's default gives it.  An entry
    of a process class takes the process's argument and its mailbox, and returns
    unit.  The argument is a unit where the process starts with the app, or the
    record of its devices, and whatever [Process.spawn] hands it elsewhere; the
    messages of the mailbox give the class its message type.  An entry whose
    process starts with the app may take the argument alone, and its class has no
    mailbox.  Where the program leaves the type of the messages or of the result
    free, it is unit.  A program compiled without process classes starts at a
    function of a unit. *)

(** A device that the process is handed: the field that has it, and the name of
    its kind with its structure's. *)
type device = { field : string; kind : string }

(** The name of the kind that devices of the type [ty] are of; [None] for a type
    of none, and for one that leaves the kind open. *)
val kind_of : Types.t -> string option

(** What an entry's type makes of it. *)
type form =
  | Process of { argument : Types.t; devices : device list; message : Types.t option }
      (** [argument * message Process.mailbox -> unit], both types as the
          program writes them outside the entry's structure, their seals kept,
          or [argument -> unit] without a [message]: [argument] is a unit, or the
          record of the [devices] *)
  | Spawned_process of { argument : Types.t; message : Types.t }
      (** the same with an [argument] of another type, which only a program
          hands a process, by starting it *)
  | Unit_function  (** [unit -> t] of another [t] than unit *)
  | Curried  (** takes its values one after the other, and so starts no process *)
  | Other_type

type t = {
  var : Value_var.t;
  ty : Types.t;
      (** as its name has it where the program ends, with unit for a free type
          of its messages or of its result *)
  form : form;
}

type refusal =
  | Unbound  (** the name is bound to no value *)
  | Not_function
      (** a constructor, or a value that no top-level [fun] declares *)
  | Polymorphic of { var : Value_var.t; ty : Types.t }
      (** its type [ty] has a free type in another place *)

(** [spelled name] is [name] as a program writes it. *)
val spelled : Ast.long_name -> string

(** [declared environment name] is what [name] names in [environment], where
    that is a value of one type, or of one whose free types are unit as an
    entry's. *)
val declared : Env.t -> Ast.long_name -> t option

(** [is_plain_unit ty]: [ty] is unit, and no abstract type that is unit inside. *)
val is_plain_unit : Types.t -> bool

(** [settled scheme] is the type at which processes start at a function of the
    type [scheme]: with unit for its messages and its result where [scheme]
    leaves them free, [None] where it leaves another type free. *)
val settled : Types.scheme -> Types.t option

(** [binder environment name] is the value that [name] names. *)
val binder : Env.t -> Ast.long_name -> Value_var.t option

(** What the declaration of a function that processes can start at says of their
    messages: where it leaves their type free, it is unit. *)
type declaration = { free_messages : bool }

(** [declaration program var] is what the [fun] that declares [var] says, at the
    top level of [program] or of one of its structures, whatever a signature
    shows elsewhere, or as an error its type, where that leaves free more than
    the messages and the result.  [None] where no [fun] declares it. *)
val declaration :
  Typed_tree.program -> Value_var.t -> (declaration, Types.t) result option

(** [messages ty] is the type of the messages of a process that starts at a
    function of the type [ty], where one does. *)
val messages : Types.t -> Types.t option

(** [path environment var] is a name of [var] in [environment], one through the
    fewest structures; [None] where a signature or a [local] hides it. *)
val path : Env.t -> Value_var.t -> Ast.long_name option

(** [find environment program name] is the entry [name] in the environment
    that [program] leaves, a binder being of one elaboration. *)
val find : Env.t -> Typed_tree.program -> Ast.long_name -> (t, refusal) result

(** [argument entry], of an entry whose form is not [Curried] or [Other_type], is the type of
    what a process at it is handed beside its mailbox, if it has one. *)
val argument : t -> Types.t

(** [process_type ~argument ~message] is the type of a class's entry that takes
    [argument] and a mailbox of messages of the type [message]. *)
val process_type : argument:Types.t -> message:Types.t -> Types.t

(** The type [unit], the argument of a process that is handed nothing. *)
val unit : Types.t

(** {1 What is wrong with a function that is no entry} *)

(** The fields of the record that a function of the type takes, beside a mailbox or
    alone; none where it takes no record. *)
val fields : Types.t -> string list

(** Whether a function of the type is written for a process with devices: it takes
    a record, or a device in another place. *)
val asks_for_devices : Types.t -> bool

type fault =
  | Other_argument  (** what it takes is none of what an entry of its class takes *)
  | Open_argument  (** the type of a spawned process's argument is left free *)
  | Open_field of string
      (** the type of the field of this name of its record is left free in a part *)
  | No_device of { field : string; field_ty : Types.t }
      (** a field of its record is of the type [field_ty], which is no device *)
  | Returns of Types.t  (** it returns this and not unit *)
  | Ends_in_function of Types.t
      (** its body gives a function of this type, which nothing calls *)
  | Open_messages
      (** the type of its mailbox's messages is free in a part, or its result's *)

(** [fault ~spawned ~curried ty] is the first thing to change in a function of the type
    [ty], which [find] refused or whose [form] its class does not have, to make it
    an entry: of a class whose processes a program spawns where [spawned], and
    otherwise of one whose processes start with the app.  [curried] is whether the
    function's form is [Curried]. *)
val fault : spawned:bool -> curried:bool -> Types.t -> fault
