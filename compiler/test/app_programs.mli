(** App_programs: apps of several processes that send each other messages,
    compiled and compared with the evaluator (app_differential.ml). *)

type t = {
  name : string;
  manifest : Manifest.t;
  text : string;
  settled : int list;
      (** the slots of the processes whose acts no schedule changes *)
  shows : string list;
      (** what some run's acts must say (App_run.describe_event), so that the
          program reaches what it is written for *)
}

(** [echoes ~limit ~declarations ~ty ~values name]: two clients each send each
    of [values], of the type [ty], to a third process and send on what comes
    back, so each value is written from what was built and from what was
    received. *)
val echoes :
  ?shows:string list ->
  limit:int ->
  declarations:string ->
  ty:string ->
  values:string list ->
  string ->
  t

(** A player that answers each number with the next, and an asker that ends the
    game: the least that needs both halves of messaging. *)
val ping_pong : t

(** [speakers name text] is a program of two processes without mailboxes, each of
    which runs the function of its name, [first] or [second]. *)
val speakers : string -> string -> t

(** Two processes that say what they draw by chance, under counts that throw draws
    away among others, the second to its end at a count below one. *)
val drawing : t

(** Two processes that say a line in turn, some longer than a line shows and one
    empty, more in all than the queue of their app has room for. *)
val alternating : t

(** Programs that say a text which is there for a while only: one in a region, and one
    in the bytes that a driver lends. *)
val says_from_a_region : t

val says_lent_bytes : t

(** The programs written for one act or outcome each. *)
val written : t list

(** The programs that read the clock: a deadline against an answer in every order,
    an option of each layout taken by a deadline, and the arithmetic of time. *)
val timed : t list

(** The programs that register timers: ticks served late, cancellations before and
    after a firing, slots used again, a tick beside a message or a deadline, no
    registration free, and a message of each layout by a timer. *)
val timers : t list

(** The programs that ask where a message came from: which timer, how many ticks
    one stands for, a tick beside a process's message of the same value, and a
    message of each layout by each form. *)
val origins : t list

(** The programs whose processes end and are started again: after a fault, after a
    return, beside clients that keep an address or use a service, with a mailbox, a
    timer or a reply target that the end finds in use, and until the allowance is
    spent or for ever. *)
val restarts : t list

(** The programs that start processes and learn how they end: every slot in use, a
    slot that is still in its cleanup and who has it then, an argument above the
    limit and one of each layout, a process that starts its own class, monitors that
    are canceled, late, two on one process and one too many, and a restart of the app
    around them, also while a spawn waits. *)
val spawns : t list

(** A question that two processes answer, and one that its process answers
    itself. *)
val answers_of_two : t

(** Programs that open reply targets and answer them. *)
val replies : t list

(** The messages of each kind of type. *)
val kinds : t list

(** Programs whose driver lends memory for a callback, [copied_line] among them,
    which copies one stream to another. *)
val lent : t list

val copied_line : t

(** [of_note note]: the whole programs that a note for programmers shows, [note]
    its Markdown text.  The [sml] blocks under one heading are one program, in
    order.  [Failure] where the headings with programs are not the ones known
    here, each with its process classes and the acts it shows. *)
val of_note : string -> t list

(** [of_walkthrough note] is the programs of the walkthrough, whose text is [note],
    that start processes and come to rest. *)
val of_walkthrough : string -> t list
