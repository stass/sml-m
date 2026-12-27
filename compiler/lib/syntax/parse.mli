(** Parse: SMLMicro source text as a syntax tree. *)

type problem = Parse_types.problem

type error = Parse_types.error

(** The largest source text read, in bytes.  The parser's memory is linear
    in the text, so this bounds it. *)
val max_source_bytes : int

(** The deepest nesting of nodes a tree may have (Nesting), which bounds
    every recursive walk of the tree. *)
val max_nesting : int

(** [source ~file text] is the declarations [text] spells, or the first error
    in it; every span of either names [file].  [text] and the name of [file] are
    untrusted: any strings get an answer.  Nothing here bounds the name, which
    each diagnostic copies escaped: the reader that supplies it does
    (Driver.max_path_bytes). *)
val source : file:Source_text.path -> string -> (Ast.program, error) result

(** [program ~path text] is [source] for the file [path] of the program. *)
val program : path:string -> string -> (Ast.program, error) result

(** [describe error] is one line of text that says where and what, without
    a newline.  It quotes nothing from the source, and names the file only
    escaped (Span.describe). *)
val describe : error -> string
