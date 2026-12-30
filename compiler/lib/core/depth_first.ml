(* Depth_first: see depth_first.mli.  [way] holds each node entered and not left,
   the innermost first, with those of its successors that are still to come. *)

let reverse_postorder ~enters ~successors roots =
  let rec go way order =
    match way with
    | [] -> order
    | (node, []) :: outer -> go outer (node :: order)
    | (node, next :: later) :: outer ->
        let way = (node, later) :: outer in
        if enters next then go ((next, successors next) :: way) order else go way order
  in
  List.fold_left
    (fun order root -> if enters root then go [ (root, successors root) ] order else order)
    [] roots

let from_first ~count ~successors =
  let seen = Array.make count false in
  let enters node =
    let first = not seen.(node) in
    seen.(node) <- true;
    first
  in
  if count = 0 then [] else reverse_postorder ~enters ~successors [ 0 ]
