(** Restart_rule: what follows the end of a process of a class that restarts,
    decided over the history of its slot.

    Time alive is what the processes of the slot have run, one after another,
    each from its first instruction to its end; the time between an end and the
    next first instruction is not in it.  At most [limit] restarts are asked for
    in any stretch of the window in time alive.  The wait before a restart is a
    millisecond, doubled for each restart already in the window.  A restart of the
    whole app is one of the slot that asks for it, and of no other slot. *)

type policy = Stay_ended | Restart | Restart_app

type stated = {
  on_fault : policy;
  on_return : policy;
  limit : int;  (** at least one *)
  window_ms : int64;  (** at least one *)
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
  | App_restarts_after of Logical_time.ticks
      (** the app halts and starts again, after a wait of at least one tick from the
          cleanup on that leaves every slot of it empty *)
  | Allowance_spent
      (** the restart asked for is one too many: the app halts for good *)

(** [ended rule how ~ran] decides what follows an end of a process that was alive
    for [ran] ticks. *)
val ended : t -> how -> ran:Logical_time.ticks -> decision * t

(** The rule after the halt of its app has ended a process that was alive for [ran]
    ticks: such an end asks for nothing. *)
val halted : t -> ran:Logical_time.ticks -> t
