(** Depth_first: the order of a walk by depth of a graph as deep as a program is
    long: its blocks, its functions.  It keeps its way back in a
    list, so a long program takes memory and never the stack. *)

(** [reverse_postorder ~enters ~successors roots] is every node that the [roots]
    reach, a node before those it goes on to except where the way leads back.
    [enters node] marks [node] and tells whether it had no mark. *)
val reverse_postorder :
  enters:('node -> bool) -> successors:('node -> 'node list) -> 'node list -> 'node list

(** [from_first ~count ~successors] is [reverse_postorder] of the nodes from 0 to
    [count - 1] that node 0 reaches; none where [count] is 0. *)
val from_first : count:int -> successors:(int -> int list) -> int list
