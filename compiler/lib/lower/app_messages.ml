(* App_messages: see app_messages.mli.  One type is checked once, whatever
   number of operations send it, and its answer is the answer for each. *)

module Type_map = Map.Make (Closed_type)
module Type_set = Set.Make (Closed_type)

(* The code inside a structure names the type that an opaque signature hides, and the
   entry's mailbox outside the abstract one: to a set of these they are one type. *)
module Unsealed_set = Set.Make (struct
  type t = Closed_type.t

  let compare = Closed_type.compare_unsealed
end)

type t = {
  settled : Mono.t;
  operated : Unsealed_set.t;  (* the types that an operation names *)
  checked : Sendable.t Type_map.t;
      (* those, the mailboxes' that they are, and the arguments of spawned processes *)
  descriptors : Descriptors.t;
}

type refusal = { error : Sendable.error; path : Mono.step list; met : Mono.met }

let check settled ~limit =
  let add (answers, refusals) (message : Mono.message) =
    let answer =
      match Type_map.find_opt message.sent answers with
      | Some answer -> answer
      | None ->
          Sendable.check settled message.sent_at message.operation
            (Closed_type.ty message.sent)
            ~limit
    in
    let refusals =
      match answer with
      | Ok _ -> refusals
      | Error error ->
          { error = { error with span = message.operation };
            path = Mono.path_to_message message;
            met = message.met }
          :: refusals
    in
    (Type_map.add message.sent answer answers, refusals)
  in
  let messages = Mono.messages settled in
  match List.fold_left add (Type_map.empty, []) messages with
  | answers, [] ->
      let operated =
        List.filter_map
          (fun ({ met; sent; _ } : Mono.message) ->
            match met with
            | Operation | Registration | Watch _ -> Some sent
            | Mailbox _ | Argument _ -> None)
          messages
        |> Unsealed_set.of_list
      in
      let described =
        List.filter_map
          (fun ({ met; sent; _ } : Mono.message) ->
            match met with
            | Operation | Registration | Watch _ | Argument _ -> Some sent
            | Mailbox _ -> if Unsealed_set.mem sent operated then Some sent else None)
          messages
        |> Type_set.of_list
      in
      let checked =
        Type_map.filter_map
          (fun ty answer -> if Type_set.mem ty described then Result.to_option answer else None)
          answers
      in
      let sendable = List.map snd (Type_map.bindings checked) in
      Ok { settled; operated; checked; descriptors = Descriptors.number ~limit sendable }
  | _, (_ :: _ as refusals) -> Error (List.rev refusals)

type numbered = { number : int; figures : Sendable.figures }

let numbered t (message : Sendable.t) =
  { number = Descriptors.number_of t.descriptors message; figures = message.figures }

type mailbox =
  | No_mailbox
  | Never_used
  | Used of { message : numbered; registers : bool; watched : string list }

let mailbox t ~entry =
  let is_entry's (message : Mono.message) =
    match message.met with
    | Mailbox mailbox -> mailbox.entry = entry
    | Operation | Registration | Watch _ | Argument _ -> false
  in
  let messages = Mono.messages t.settled in
  match List.find_opt is_entry's messages with
  | None -> No_mailbox
  | Some { sent; _ } when not (Unsealed_set.mem sent t.operated) -> Never_used
  | Some { sent; sent_at = _; operation; _ } -> (
      match Type_map.find_opt sent t.checked with
      | None -> Internal_error.at operation "an operation's message without its answer"
      | Some message ->
          let met =
            List.filter_map
              (fun ({ sent = other; met; _ } : Mono.message) ->
                if Closed_type.compare_unsealed other sent = 0 then Some met else None)
              messages
          in
          let kind : Mono.met -> string option = function
            | Watch { kind } -> kind
            | Operation | Registration | Mailbox _ | Argument _ -> None
          in
          let watched = List.sort_uniq String.compare (List.filter_map kind met) in
          Used { message = numbered t message; registers = List.mem Mono.Registration met; watched })

let argument t ~entry =
  List.find_map
    (fun ({ met; sent; operation; _ } : Mono.message) ->
      match met with
      | Argument argument when argument.entry = entry -> (
          match Type_map.find_opt sent t.checked with
          | Some message -> Some (numbered t message)
          | None -> Internal_error.at operation "an argument without its answer")
      | Argument _ | Operation | Registration | Watch _ | Mailbox _ -> None)
    (Mono.messages t.settled)

let describe { error; path; met = _ } = Mono.with_path (Sendable.describe error) path
let descriptors t = t.descriptors

let descriptor_at t place span ty =
  match Type_map.find_opt (Mono.closed_at t.settled place span ty) t.checked with
  | Some message -> numbered t message
  | None -> Internal_error.at span "a message type the settling did not meet"
