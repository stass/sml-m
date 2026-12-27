(** Excerpt: the line of a source that a diagnostic is about. *)

(** [lines ~text span] is the first line of [span] in the source [text], after its
    number, and below it a mark under the part that [span] takes of it; each ends
    in a newline.  It is nothing where that line is blank or [text] has no such
    line.  [text] is untrusted: the result is printable ASCII, where a [?] stands
    for a character that is not, and a long line is cut to the part around the
    mark. *)
val lines : text:string -> Span.t -> string
