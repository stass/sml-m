(** Basis: the declarations of the Basis, the SMLMicro source of basis/, and the
    kinds of device of a release, both of which the build carries inside the
    compiler. *)

(** [declarations ()] is what Infer.program takes as the Basis: the kinds of the
    release whose structures are the Basis's own, and the declarations of every
    Basis file, in the order in which they are elaborated.  The files are parsed
    once, at the first call.  A file that does not parse is a defect of the
    compiler's own source: an internal error that names the file
    (Internal_error). *)
val declarations : unit -> Infer.basis

(** The structures of the kinds of the release, the Basis's own among them, read
    once.  A declaration that is refused is such an internal error too. *)
val kinds : unit -> Kind.structure list
