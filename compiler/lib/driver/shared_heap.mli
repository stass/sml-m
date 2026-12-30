(** The heap of a class whose project file states none: an equal share of the
    app's default memory for each of its slots, as [spec/budget]'s [shared_heap]
    has it, or on a board with less room what the load gives, down to the least
    heap. *)

(** The slots that share: every slot of every class that states no heap. *)
val slots : Manifest.process_class list -> int

(** [range ~text_ring_bytes classes] is the share of each, or the least heap where that is more,
    with the least heap; [None] where no slot shares.
    Each class comes with the bytes that one slot of it takes beside its heap: its
    stack, its scratch and its ring.  [text_ring_bytes] is the ring of the app's text
    queue, where it has one, which is settled before a heap is shared too. *)
val range : text_ring_bytes:int option -> (Manifest.process_class * int64) list -> Container.shared_heap option

(** [most range built] is the heap that a class states, or the share of [range],
    the app's, for one that shares. *)
val most : Container.shared_heap option -> Container.process_class -> int64
