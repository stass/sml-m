(* Shared_heap: see shared_heap.mli. *)

let sum bytes_of classes = List.fold_left (fun sum stated -> sum + bytes_of stated) 0 classes

let slots classes =
  sum
    (fun (stated : Manifest.process_class) ->
      if Option.is_none stated.heap_space_bytes then stated.slots else 0)
    classes

let range ~text_ring_bytes classes : Container.shared_heap option =
  let settled =
    Option.value text_ring_bytes ~default:0
    + sum
        (fun ((stated : Manifest.process_class), beside_heap) ->
          stated.slots * (beside_heap + Option.value stated.heap_space_bytes ~default:0))
        classes
  in
  match slots (List.map fst classes) with
  | 0 -> None
  | slots ->
      let words = (Budget.default_memory_bytes - settled) / (slots * Image.word_bytes) in
      let least = Budget.least_heap_space_bytes in
      Some { share = max least (words * Image.word_bytes); least }

let most range (built : Container.process_class) =
  match (built.heap_space_bytes, (range : Container.shared_heap option)) with
  | Some bytes, _ -> bytes
  | None, Some { share; _ } -> share
  | None, None -> invalid_arg "Shared_heap: a class shares a heap that the app has not"
