(* Place: a construct of the source and the calls it was entered by.
   Ssa_build makes each one, every pass after it carries it with the
   instruction or block it locates, and emission leaves it beside the
   instruction's PC.  Callers: the SSA passes, Slots, Emit, Listing. *)

type t = {
  span : Span.t;
  written_in : Core_name.func;
  entered_at : t option;
  reached_by : t option;
  chain_key : string;
  reached_key : string;
}

let chain_key place = place.chain_key
let reached_key place = place.reached_key

(* The digest of [span] and of the key of what it was entered by.  A chain is
   shared by every construct of a copy, so a key made of the next one's costs
   one step where the chain's own text would cost its length.  It is made with
   the place and not when first asked for: places are compared as data. *)
let link_key (span : Span.t) outer_key =
  let buffer = Buffer.create 128 in
  let number n =
    Buffer.add_string buffer (Int.to_string n);
    Buffer.add_char buffer ','
  in
  let path = Source_text.carried span.file in
  number (String.length path);
  Buffer.add_string buffer path;
  List.iter number [ span.start.line; span.start.column; span.stop.line; span.stop.column ];
  Option.iter (Buffer.add_string buffer) outer_key;
  Digest.BLAKE256.string (Buffer.contents buffer)

let v ?reached_by span ~written_in ~entered_at =
  let reached_by = Option.value reached_by ~default:entered_at in
  let chain_key = link_key span (Option.map chain_key entered_at) in
  {
    span;
    written_in;
    entered_at;
    reached_by;
    chain_key;
    reached_key =
      (if Option.is_none entered_at && Option.is_none reached_by then chain_key
       else link_key span (Option.map reached_key reached_by));
  }

let span place = place.span

let rec chain place = place :: Option.fold ~none:[] ~some:chain place.entered_at

let rec reached place =
  place :: Option.fold ~none:[] ~some:reached place.reached_by

let describe place =
  Span.describe place.span ^ " in " ^ Core_name.func_name place.written_in
