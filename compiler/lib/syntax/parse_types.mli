(** The types of Parse's answers, declared once for parse.mli and
    parse.ml. *)

(** The reserved words of SMLMicro that SML leaves free as names or gives
    another use. *)
type reserved_word = At_word | Region_word | Parse_word | With_word

(** A bracket, or a word that `end` closes, that is still open where its closing one
    should have come. *)
type open_bracket = { opener : Lexer.token_kind; closer : Lexer.token_kind; opened_at : Span.t }

(** A word that a phrase has within it, as `let` has `in` and `if` has `else`, and that
    this one lacks. *)
type missing_word = { word : Lexer.token_kind; phrase : Lexer.token_kind; begun_at : Span.t }

type problem =
  | Source_too_large  (** above Parse.max_source_bytes *)
  | Invalid_utf_8  (** the span is the first byte that is not *)
  | Lexical of Lexer.problem
  | Unexpected of Lexer.token_kind  (** a syntax error at a token of this kind *)
  | Misplaced_annotation of Annotation.t
      (** an annotation that does not stand before `fun` *)
  | Reserved_word of reserved_word
      (** a syntax error at one of these words, such as one used as a
          name *)
  | Refused_form of Grammar_refusal.t
      (** an SML core form that SMLMicro leaves out *)
  | Too_deep  (** a node nested deeper than Parse.max_nesting *)

(** What was probably meant at an error. *)
type help =
  | Missing_closer of open_bracket  (** the bracket is never closed *)
  | Missing_word of missing_word
  | Missing_equals of { opener : Lexer.token_kind; begun_at : Span.t }
      (** the function declared by the `fun` there has no `=` before its body *)
  | Missing_colon  (** between a field and its type *)
  | Written_otherwise of Other_language.t

type error = { span : Span.t; problem : problem; help : help option }
