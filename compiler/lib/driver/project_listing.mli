(** What a build settled of a project file, as the listing opens with it: its line
    of libraries with where each library of the build lies, the message limit, the text queue of a program that says something, and
    each class as the tables that would state them, a line for each figure with whether the file states it or it is the default, and for a
    stack that the build derived the calls that reach its depth, or for one that
    it could not derive the call that has no bound.  A file
    completed from the lines builds the same image, as long as it is within
    [Toml_table.max_bytes], which some eight classes with these comments are.  A key that the class has no
    use for, the ring of a mailbox that nothing names or the allowance of a class
    that never restarts, is a comment that says so.  Behind the classes stands the
    table [bluetooth] of a file that states it, with the identifier of each
    service, each characteristic and the data, and whether the build derived it. *)

(** [chain depth] is the functions whose frames stand at that depth, as the
    listing names them, those in the middle of a long chain only counted. *)
val chain : Call_depth.depth -> string

(** [text manifest ~libraries ~text_ring_bytes ~shared_heap classes] is that part;
    [text_ring_bytes], [shared_heap] and [classes] are those of the image, the classes in the order of [manifest],
    each with the depth of its calls. *)
val text :
  Manifest.t ->
  libraries:Libraries.t ->
  text_ring_bytes:int option ->
  shared_heap:Container.shared_heap option ->
  (Container.process_class * Call_depth.depth) list ->
  string
