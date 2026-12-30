(** A sound file as its samples.  The file is untrusted.

    A WAV is read whose samples are whole numbers of 8, 16, 24 or 32 bits or
    floats of 32, in one channel or two, from [Sample_rate.least] to
    [Sample_rate.most] a second.  Any other file is refused in words that follow
    the file's name in a sentence, such as "is empty".  They say what the file is
    and what to do; no text that the file holds is in them. *)

(** A file whose head and sizes were judged. *)
type t

(** The most bytes of a file: a caller reads no more. *)
val max_bytes : int

(** [read bytes] is the file that [bytes] are, or why it is refused.  Every size
    that the file states is held to what is left of it, and no sample is looked
    at. *)
val read : string -> (t, string) result

(** The samples of a second. *)
val rate : t -> int

(** The samples of one channel, at least one. *)
val count : t -> int

(** [samples file] is the [count file] samples, of two channels their mean, with
    full scale 2^31; or the refusal of a float that is no number or lies beyond
    full scale, with its place. *)
val samples : t -> (int64 iarray, string) result
