(* The contract is in the interface. *)

type policy = Stay_ended | Restart
type stated = { on_fault : policy; on_return : policy; limit : int; window_ms : int }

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
  | Allowance_spent

let make ~hz stated =
  if stated.limit < 1 || stated.window_ms < 1 then
    invalid_arg "Restart_rule.make: no restart or no window";
  let milliseconds count = Logical_time.ticks ~hz (Exact.of_int (count * 1000)) in
  { stated; window = milliseconds stated.window_ms; first_wait = milliseconds 1; alive = 0;
    asked = [] }

let rec doubled times wait = if times = 0 then wait else doubled (times - 1) (2 * wait)

let ended rule how ~ran =
  let rule = { rule with alive = rule.alive + ran } in
  let policy =
    match how with By_fault -> rule.stated.on_fault | By_return -> rule.stated.on_return
  in
  match policy with
  | Stay_ended -> (Stays_ended, rule)
  | Restart ->
      let in_window = List.filter (fun time -> rule.alive - time < rule.window) rule.asked in
      let count = List.length in_window in
      if count >= rule.stated.limit then (Allowance_spent, rule)
      else
        ( Restarts_after (doubled count rule.first_wait),
          { rule with asked = rule.alive :: in_window } )
