(** The types of Parse's answers, declared once for parse.mli and
    parse.ml. *)

(** The reserved words of SMLMicro that SML leaves free as names or gives
    another use. *)
type reserved_word = At_word | Region_word | Parse_word | With_word

(** A bracket that is still open where its closing one should have come. *)
type open_bracket = { opener : Lexer.token_kind; closer : Lexer.token_kind; opened_at : Span.t }

type problem =
  | Source_too_large  (** above Parse.max_source_bytes *)
  | Invalid_utf_8  (** the span is the first byte that is not *)
  | Lexical of Lexer.problem
  | Unexpected of { kind : Lexer.token_kind; open_bracket : open_bracket option }
      (** a syntax error at a token of this kind, and the bracket whose closing one
          is missing before it, where one is *)
  | Misplaced_annotation of Annotation.t
      (** an annotation that does not stand before `fun` *)
  | Reserved_word of reserved_word
      (** a syntax error at one of these words, such as one used as a
          name *)
  | Refused_form of Grammar_refusal.t
      (** an SML core form that SMLMicro leaves out *)
  | Too_deep  (** a node nested deeper than Parse.max_nesting *)

type error = { span : Span.t; problem : problem }
