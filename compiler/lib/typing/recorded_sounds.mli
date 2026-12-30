(** Recorded_sounds: the structure [Sounds], which the build makes of the sound
    files that a project file names, one value for each.

    A value is of the library's type [Sound.sound] and is the library's recording
    around the bytes of the file's samples.  The library hides how it is made, so
    this module alone knows what it has to hide: a datatype with the case
    [Recording of bytes].  A program sees no name for that. *)

(** A recording under the name that the program gives it: a byte for each sample. *)
type t = { name : string; bytes : string }

(** The structure that the build makes, and the library whose type its values have. *)
val structure : string

val library : string

(** [made vars ~library ~items ~at sounds] is the definition of each of [sounds],
    with binders of [vars] and at the place [at], and what binds them; or none where
    [library], the structure of the library whose typed declarations are [items], has
    no type of sounds that hides such a case. *)
val made :
  Value_var.supply ->
  library:Env.t ->
  items:Typed_tree.dec list ->
  at:Span.t ->
  t list ->
  (Typed_tree.dec list * Env.binding) option
