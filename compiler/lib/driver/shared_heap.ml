(* Shared_heap: see shared_heap.mli. *)

open Wide

let slots classes =
  List.fold_left
    (fun sum (stated : Manifest.process_class) ->
      if Option.is_none stated.heap_space_bytes then sum + stated.slots else sum)
    0 classes

let range ~text_ring_bytes classes : Container.shared_heap option =
  let settled =
    List.fold_left
      (fun sum ((stated : Manifest.process_class), beside_heap) ->
        let slot = beside_heap +| Option.value stated.heap_space_bytes ~default:0L in
        sum +| (Int64.of_int stated.slots *| slot))
      (Int64.of_int (Option.value text_ring_bytes ~default:0))
      classes
  in
  match slots (List.map fst classes) with
  | 0 -> None
  | slots ->
      let word = Int64.of_int Image.word_bytes in
      let left = Int64.of_int Budget.default_memory_bytes -| settled in
      let words = left /| (Int64.of_int slots *| word) in
      let least = Int64.of_int Budget.least_heap_space_bytes in
      Some { share = Int64.max least (words *| word); least }

let most range (built : Container.process_class) =
  match (built.heap_space_bytes, (range : Container.shared_heap option)) with
  | Some bytes, _ -> bytes
  | None, Some { share; _ } -> share
  | None, None -> invalid_arg "Shared_heap: a class shares a heap that the app has not"
