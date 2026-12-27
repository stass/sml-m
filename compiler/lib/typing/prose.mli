(** Prose: names in a sentence. *)

(** [joined ~last names] is [names] with commas between them and the word [last]
    before the last one: "a, b or c". *)
val joined : last:string -> string list -> string

(** [with_article name] is the name of a type after its article: "an int", "a u8". *)
val with_article : string -> string
