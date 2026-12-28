(** Where a project file states what an image holds of it, for a program that
    words what became of the image and has no reader of project files.

    The text has a line for each need of the image, in the image's order, the
    settings of the app last, and
    then a line for each of its process classes, in the image's order too, each
    followed by the class's memory keys, that of a mailbox where it has one:

    {v
need LINE KIND FIELD NAME KEY=VALUE...
class LINE SLOTS NAME
size LINE BYTES KEY
    v}

    LINE is a line of the project file, or 0 for what the file does not state.
    KIND is the name of the need's kind, FIELD the field of the record of devices
    or the name of the setting,
    and the NAME of a need what the file asks for.  Each parameter of the kind
    follows, in the kind's order, with the value that the image asks for, a
    default among them: a number, the place of a word in the list of the kind's
    declaration, 0 or 1 for a bool, the name of a pad, which is empty for one
    that the line leaves out, or the bytes of a string as two hexadecimal digits
    each.  No word holds a space: the names are of
    Standard ML, but for those of the board, which have none either. *)

(** [text manifest ~kind_of ~settings ~shared_heap classes] is that text, in
    which a heap that the file leaves out has its share; [settings],
    [shared_heap] and [classes] are those of the image, in the order of
    [manifest], and [kind_of need] is the need's kind. *)
val text :
  Manifest.t ->
  kind_of:(Container.need -> Device_kind.t) ->
  settings:Container.need list ->
  shared_heap:Container.shared_heap option ->
  Container.process_class list ->
  string
