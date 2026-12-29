(* Move pairs: two moves side by side as one step.

   The step makes its moves in their order, so any two are a pair: the second
   may read or write the slot that the first wrote.

   Entry point: [together].  Caller: Emit. *)

let is_move (instruction : Instruction.t) = instruction.opcode = Opcode_mov

let pair first second =
  match
    Instruction.make Opcode_mov2 (function
      | (Slot_a | Slot_b) as operand -> Instruction.value first operand
      | Second_to -> Instruction.value second Slot_a
      | Second_from -> Instruction.value second Slot_b
      | Immediate | Constant | Addend | Delta | Function | Shape | Descriptor | Need
      | Word_index | Index_slot | Operation | Width | Displacement ->
          Internal_error.unlocated "a pair of moves was asked for an operand it does not have")
  with
  | Ok instruction -> instruction
  | Error _ -> Internal_error.unlocated "a pair of moves does not encode"

let rec together = function
  | (given, first) :: (_, second) :: rest when is_move first && is_move second ->
      (given, pair first second) :: together rest
  | item :: rest -> item :: together rest
  | [] -> []
