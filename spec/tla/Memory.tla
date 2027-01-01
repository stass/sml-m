------------------------------ MODULE Memory --------------------------------
(***************************************************************************)
(* The flash under what a board keeps: erase units of some slots each, an  *)
(* operation on it, and what one that did not complete may leave.          *)
(* `Store.tla' and `Rows.tla' keep their promises over it, each with its   *)
(* own content of a slot.                                                  *)
(*                                                                         *)
(* A cell of the range is the set of what a read of it may give: one thing *)
(* as a rule, several behind an operation that left it unsettled.          *)
(***************************************************************************)
EXTENDS Integers, Sequences, FiniteSets

CONSTANTS
    Units, Slots,   \* the range: its erase units, and the slots of each
    Torn, Clean,    \* a cell that holds nothing whole, and an erased one
    Forged,         \* what a memory that forges leaves
    \* The rules that the memory keeps behind an operation that did not complete
    Confined,       \* it changed nothing outside its target
    Settled,        \* a slot whose write was cut reads the same at every start
    Unforged        \* it left nothing whole that was not there or being written

ASSUME /\ Units \in Nat \ {0} /\ Slots \in Nat \ {0}
       /\ Confined \in BOOLEAN /\ Settled \in BOOLEAN /\ Unforged \in BOOLEAN

VARIABLES
    range,          \* each cell: the set of what a read of it may give
    op              \* the operation that is out

(***************************************************************************)
(* The cells lie one behind the other, unit after unit. A torn cell may    *)
(* read erased all the same: no read tells Torn from Clean, which alone    *)
(* may be written.                                                         *)
(***************************************************************************)
Cells == 1..(Units * Slots)
Cell(u, s) == (u - 1) * Slots + s
UnitOf(c) == (c - 1) \div Slots + 1
SlotOf(c) == ((c - 1) % Slots) + 1
CellsOf(u) == {c \in Cells : UnitOf(c) = u}

Whole(x) == x \notin {Torn, Clean}

(* The contents of the cells from c on that take one of each cell's set. *)
RECURSIVE OneOfEach(_, _)
OneOfEach(sets, c) ==
    IF c \notin Cells THEN {<<>>}
    ELSE {<<x>> \o rest : x \in sets[c], rest \in OneOfEach(sets, c + 1)}

(* What the range may read as, from one start to the next. *)
Readings == OneOfEach(range, 1)

NoOp == [do |-> "none", place |-> 0, holds |-> Torn]
Erase(u) == [do |-> "erase", place |-> u, holds |-> Torn]
Write(c, x) == [do |-> "write", place |-> c, holds |-> x]

(* What the operation leaves when it completes. *)
Completed ==
    IF op.do = "erase"
    THEN [c \in Cells |-> IF UnitOf(c) = op.place THEN {Clean} ELSE range[c]]
    ELSE [range EXCEPT ![op.place] = {op.holds}]

(***************************************************************************)
(* An operation that did not complete, cut or refused, leaves of its       *)
(* target one of these. Each cell of an erase may from then on read either *)
(* way at each start; a write leaves its slot settled, on a memory that    *)
(* keeps that rule. Nothing else changes, and nothing whole comes to stand *)
(* that did not stand in the cell and was not being written.               *)
(***************************************************************************)
Unerased(c) == {x \in range[c] : Whole(x)} \cup {Torn}

Partly(r) ==
    \/ /\ op.do = "erase"
       /\ r = [c \in Cells |-> IF UnitOf(c) = op.place THEN Unerased(c) ELSE range[c]]
    \/ /\ op.do = "write"
       /\ \E left \in IF Settled THEN {{op.holds}, {Torn}} ELSE {{op.holds, Torn}} :
            r = [range EXCEPT ![op.place] = left]
    \/ /\ ~Confined /\ op # NoOp
       /\ \E c \in Cells : r = [range EXCEPT ![c] = {Torn}]
    \/ /\ ~Unforged /\ op # NoOp
       /\ \E c \in IF op.do = "erase" THEN CellsOf(op.place) ELSE {op.place} :
            r = [range EXCEPT ![c] = {Forged}]

=============================================================================
