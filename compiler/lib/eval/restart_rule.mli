(** Restart_rule: what follows the end of a process of a class that restarts,
    decided over the history of its slot.

    Time alive is what the processes of the slot have run, one after another,
    each from its first instruction to its end; the time between an end and the
    next first instruction is not in it.  At most [limit] restarts are asked for
    in any stretch of the window in time alive.  The wait before a restart is a
    millisecond, doubled for each restart already in the window. *)

type policy = Stay_ended | Restart

type stated = {
  on_fault : policy;
  on_return : policy;
  limit : int;  (** at least one *)
  window_ms : int;  (** at least one *)
}

(** The rule of one slot, with its history. *)
type t

(** The rule of a slot that no process has ended in, on a clock of [hz] ticks a
    second. *)
val make : hz:int -> stated -> t

type how = By_fault | By_return

type decision =
  | Stays_ended
  | Restarts_after of Logical_time.ticks
      (** a wait of at least one tick, from the last unit of the cleanup on *)
  | Allowance_spent  (** the restart asked for is one too many: the app halts *)

(** [ended rule how ~ran] decides what follows an end of a process that was alive
    for [ran] ticks. *)
val ended : t -> how -> ran:Logical_time.ticks -> decision * t
