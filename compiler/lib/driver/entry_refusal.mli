(** Entry_refusal: what a build says of a function that is no entry of its
    process class: what is wrong with it, and what to write, in the forms that an
    entry of the class can have and no others. *)

(** What the entry of a class is handed: what a program gives the process where it
    spawns it, or, where the process starts with the app, its devices or nothing. *)
type handed = By_a_spawn | Devices | Nothing

(** [forms handed name] says to write the function [name] in the forms that an entry
    handed so can have. *)
val forms : handed -> string -> string

(** [text ~handed ~curried ~name ty] follows the function's name in a diagnostic.
    [name] is its last word and [ty] its type, for which [Process_entry.find] gave a
    refusal or a form that no entry of the class has; [curried] is whether the form is
    [Curried]. *)
val text : handed:handed -> curried:bool -> name:string -> Types.t -> string
