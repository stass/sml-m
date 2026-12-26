(** SHA-1, by which a name-based identifier of version 5 is made (RFC 9562, 5.5).

    It hashes the short names of a project file, and nothing rests on its
    strength. *)

(** [digest text] is the 20 bytes of the digest of [text]. *)
val digest : string -> string
