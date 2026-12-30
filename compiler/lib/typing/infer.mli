(** Infer: type inference for SMLMicro programs: Hindley-Milner with the value
    restriction and monomorphic recursion inside a recursive group, over
    the core forms of the syntax tree and structures without signatures,
    giving the typed tree. *)

(** A [Process.spawn (name, _)] of the program: the function [entry] that [name]
    names at [span], and the type of the messages of the process as that name
    shows it.  Whether an app has a class for the function, and one of these
    messages, is not Infer's to say. *)
type spawn = { entry : Value_var.t; name : Ast.long_name; span : Span.t; messages : Types.t }

(** A closed program: its typed tree, and the environment it leaves, in
    which an app's entry is looked up (Mono.program).  Private: only [program]
    makes one, so the tree and the environment are of one elaboration. *)
type closed = private {
  typed : Typed_tree.program;
  basis : Typed_tree.program;
      (** the Basis's items, before which [typed] has the structures of the
          Basis's own kinds alone *)
  environment : Env.t;
  basis_environment : Env.t;
      (** the environment the Basis leaves, in which the program is
          elaborated: the Basis's own structures, whatever names the
          program later declares *)
  binders : Value_var.supply;
      (** the supply [typed]'s binders came from, so a binder a later
          stage makes for the tree differs from every binder in it *)
  spawns : spawn list;  (** in the order the program has them *)
}

(** The Basis: its declarations, and the kinds whose structures are its own.  Those
    structures (Kind_structure) are made for [items] alone, which see each under
    its name and may declare their own of that name: a program has what [items]
    bind and no more. *)
type basis = { own_kinds : Device_kind.structure list; items : Ast.program }

(** The Basis of these declarations that has no kind of its own. *)
val kindless : Ast.program -> basis

(** [program ~basis ast] is the closed program that [basis] and the program's
    [ast] make, or the first type error in their order.  The Basis is elaborated
    first, in the environment the compiler declares (Initial), and the program in
    the environment the Basis leaves; the typed tree holds the structures of the
    Basis's own kinds, the Basis's declarations, then the program's.  [basis] is
    Basis.declarations for every program a user writes. *)
val program : basis:basis -> Ast.program -> (closed, Type_error.t) result

(** The name of the structure of an app's services, which no kind of device may
    have for its own. *)
val services_structure : string

(** A process class whose one process the program names by its service. *)
type service = { class_name : string; entry : Ast.long_name }

(** A library, elaborated once, after the Basis and the kinds of device and before the
    program, with no primitive.  It sees the structures [named], which are those of
    libraries before it, and no name of another library.  Nothing but its structure
    [structure] is seen of it.  [file] is its source. *)
type library = {
  library : string;  (** what a person calls it *)
  structure : string;
  named : string list;
  file : Source_text.path;
  items : Ast.program;
}

(** The libraries of an app, each after those that it names, and the structures of
    those that the program sees, whose own declarations may take their names. *)
type libraries = { libraries : library list; named : string list }

val no_libraries : libraries

(** [app ~basis ~kinds ~libraries ~services ~sounds ast] is [program ~basis ast] where the program
    has the structure of each of [kinds] (Kind_structure) beside those of the
    Basis, whose names are others.  [kinds] may be all that a build knows: one
    that says that it is the Basis's own adds nothing, since [basis] has it.  The
    program can read [Services.NAME], for each of [services], of type
    ['a service].  The ['a] is one type, that of the messages of the mailbox which the class's
    entry takes, unit where the entry leaves it free.  What names it first
    settles it: the entry's declaration, or a use before that one, whose own
    declaration must then fix it.  An entry
    whose mailbox has messages of another type is refused at its name, and so is
    one that takes no mailbox where the program names the service; an entry
    that the program lacks is left to Process_entry.  A top-level structure
    [Services] of the program is refused, also where [services] is empty.  A
    library that declares no structure of its name at its top level is refused, and
    so is one whose structure is the Basis's, a kind's or [Services].

    The program can read [Sounds.NAME], for each of [sounds] (Recorded_sounds), which
    is empty unless the program names the library of their type.  Where there are
    any, a top-level structure [Sounds] of the program, of a library that it names or
    of a kind is refused, and so is a library [sound] that has no such case. *)
val app :
  basis:basis ->
  kinds:Device_kind.structure list ->
  libraries:libraries ->
  services:service list ->
  sounds:Recorded_sounds.t list ->
  Ast.program ->
  (closed, Type_error.t) result
