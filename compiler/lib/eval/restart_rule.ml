(* The contract is in the interface. *)

open Wide

type policy = Stay_ended | Restart | Restart_app
type stated = { on_fault : policy; on_return : policy; limit : int; window_ms : int64 }

(* [alive] is the slot's time alive so far, and [asked] what it was at each
   restart that was asked for, the latest first. *)
type t = {
  stated : stated;
  window : Logical_time.ticks;
  first_wait : Logical_time.ticks;
  alive : Logical_time.ticks;
  asked : Logical_time.ticks list;
}

type how = By_fault | By_return

type decision =
  | Stays_ended
  | Restarts_after of Logical_time.ticks
  | App_restarts_after of Logical_time.ticks
  | Allowance_spent

let make ~hz stated =
  if stated.limit < 1 || stated.window_ms < 1L then
    invalid_arg "Restart_rule.make: no restart or no window";
  let milliseconds count = Logical_time.ticks ~hz (Exact.of_unsigned_int64 (count *| 1000L)) in
  { stated; window = milliseconds stated.window_ms; first_wait = milliseconds 1L; alive = 0L;
    asked = [] }

let rec doubled times wait = if times = 0 then wait else doubled (times - 1) (2L *| wait)

let halted rule ~ran = { rule with alive = rule.alive +| ran }

(* The wait of a restart that the slot asks for, which is charged, or none where
   it is one too many. *)
let charged rule =
  let in_window = List.filter (fun time -> rule.alive -| time < rule.window) rule.asked in
  let count = List.length in_window in
  if count >= rule.stated.limit then None
  else Some (doubled count rule.first_wait, { rule with asked = rule.alive :: in_window })

let ended rule how ~ran =
  let rule = { rule with alive = rule.alive +| ran } in
  let restarts after =
    match charged rule with
    | Some (wait, rule) -> (after wait, rule)
    | None -> (Allowance_spent, rule)
  in
  match (how, rule.stated) with
  | By_fault, { on_fault = policy; _ } | By_return, { on_return = policy; _ } -> (
      match policy with
      | Stay_ended -> (Stays_ended, rule)
      | Restart -> restarts (fun wait -> Restarts_after wait)
      | Restart_app -> restarts (fun wait -> App_restarts_after wait))
