(** Spawns: which process class a [Process.spawn (NAME, x)] starts a process of,
    and what the entry of such a class is.

    A class is meant by the function that its processes start at, and not by the
    spelling of a name: NAME has to find, where the spawn stands, the function
    that the class's [entry] finds where the program ends.  A signature can give
    one function a different type under each of its names, so the types of a
    spawned process are those that the function's own declaration gives it. *)

(** [entry closed found] is [found], the entry of a class with [start = 0] in the
    program [closed] as its name shows it, or why the function's declaration makes
    it none: it leaves the type of the argument free. *)
val entry :
  Infer.closed ->
  (Process_entry.t, Process_entry.refusal) result ->
  (Process_entry.t, Process_entry.refusal) result

(** [refusals manifest closed]: why spawns of the program [closed], built with
    [manifest], start no process of one class with [start = 0], or name its
    messages by another type than the class has, each with its place, in the
    order of the program. *)
val refusals : Manifest.t -> Infer.closed -> string list
