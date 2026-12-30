(** WAV files made by hand, sound and broken, for the tests of what reads them. *)

(** A number of two and of four bytes, as a WAV holds them. *)
val u16 : int -> string

val u32 : int -> string

(** [chunk name bytes] is a chunk of that name, with the byte that makes it even. *)
val chunk : string -> string -> string

(** [riff chunks] is the file of [chunks], one after the other. *)
val riff : string list -> string

(** The chunk that says what the samples are.  [number] is the format's: 1 for
    whole numbers, 3 for floats. *)
val format : number:int -> channels:int -> rate:int -> bits:int -> string

(** The same in the extensible form. *)
val extensible_format : number:int -> channels:int -> rate:int -> bits:int -> string

(** [wav ~number ~channels ~rate ~bits samples] is a file of a format and the
    bytes [samples] alone. *)
val wav : number:int -> channels:int -> rate:int -> bits:int -> string -> string

(** [mono_16 ~rate levels] is a file of one channel of 16 bits. *)
val mono_16 : rate:int -> int list -> string

(** Small files of every form that is read, each with its name: every width in one
    channel and two, the extensible form, and chunks of odd and of no length
    around those that count. *)
val corpus : (string * string) list
