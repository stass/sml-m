(** The table [sounds] of a project file: the recordings that a program names,
    each a WAV file beside it, as the bytes that a board plays.  The table and the
    files are untrusted.

    A key is the name that the program gives the sound, one that a value can
    have.  Its value is the path of a file from the directory of the project file
    on, with [/] between its parts.  One that begins at the root or goes up is
    refused, and nothing in a path is expanded. *)

val key : string

type t

(** [of_top top] is the table of the top level of a file, or an empty one where
    the file has none, with every name and path judged and no file looked at.  It
    refuses as {!Toml_table} does, and so inside a [Toml_table.read]. *)
val of_top : Toml_table.t -> t

(** A recording as a board plays it: a byte of G.711's mu-law for each sample,
    [Sample_rate.per_second] a second. *)
type sound = { name : string; bytes : string }

(** [converted reader table] is the sounds of [table], in the order of the file,
    or why one is refused, as [Toml_table.read] says it.  The files are read by
    [reader], whose paths start at the directory of the project file, and every
    size is judged before a sample is converted: the files have at most
    [Wav.max_bytes] together, a sound has at most {!most_samples}, and all have
    at most [Slot.greatest_capacity], since no board takes a longer image. *)
val converted : Libraries.reader -> t -> (sound list, string) result

(** The most samples of one sound: the bytes of the longest constant string. *)
val most_samples : int
