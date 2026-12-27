(** Syntax_help: what was probably meant where a source could not be read. *)

(** [at error text ~takes] is the help for [error], the first that the lexer or the
    grammar met in [text], where one is sure.  [takes tokens] is whether the grammar
    would take [tokens] in place of what stands at the error.  It reads the text once
    more, in time and memory linear in it. *)
val at :
  Parse_types.error ->
  string ->
  takes:(Parser.token list -> bool) ->
  Parse_types.help option
