------------------------------- MODULE Store --------------------------------
(***************************************************************************)
(* The values that a board keeps without power. One snapshot holds them    *)
(* all. A save writes it into a slot of a unit that the same start erased, *)
(* and a start reads the newest whole one. Power may go at any instant, in *)
(* an operation too, and any number of times; an operation or a start's    *)
(* read may be refused; other programs run between; a command may clear    *)
(* everything and be cut in that; and the range may begin with any bytes.  *)
(*                                                                         *)
(* A cell of the range is the set of what a read of it may give: one thing *)
(* as a rule, several behind an erase that did not complete.               *)
(***************************************************************************)
EXTENDS Integers, Sequences, FiniteSets, TLC

CONSTANTS
    Units, Slots,   \* the range: its erase units, and the slots of each
    Programs,       \* the programs that a start may run
    Values,         \* the values that a program sets
    Room,           \* the room of one snapshot
    MaxTurn,        \* the greatest turn
    Foreign,        \* TRUE: the range begins with any bytes
    Clears,         \* TRUE: the command that clears everything is given
    Fault           \* "none", or the one fault that a broken config selects

Faults == {"none",
    \* of the reader
    "first_found", "place_ignored", "place_before_turn", "unread_is_empty",
    "key_unread", "length_exact", "last_of_key", "unread_handed",
    \* of the writer
    "turn_reused", "turn_wraps", "found_slot_written", "erase_by_reading",
    "head_erased", "switch_again", "own_entries_alone", "key_claimed",
    "dropped_returns", "gap_filled", "start_saves",
    \* of the memory
    "memory_spreads", "memory_unsettled", "memory_forges"}

ASSUME /\ Units \in Nat \ {0, 1} /\ Slots \in Nat \ {0}
       /\ Room \in Nat /\ MaxTurn \in Nat \ {0}
       /\ Foreign \in BOOLEAN /\ Clears \in BOOLEAN /\ Fault \in Faults

(***************************************************************************)
(* Entries and programs. A form is an entry's kind with its length. A      *)
(* program has a line for each of its values: a key, and the forms that    *)
(* the line admits. "lamp" and "twin" are two projects of one name: each   *)
(* states "color", as bytes and as a number. "edit" is the lamp with a     *)
(* shorter line.                                                           *)
(***************************************************************************)
Lines(p) ==
    CASE p = "game" -> <<[key |-> "best", admits |-> {"short", "long"}]>>
      [] p = "lamp" -> <<[key |-> "color", admits |-> {"short", "long"}]>>
      [] p = "edit" -> <<[key |-> "color", admits |-> {"short"}]>>
      [] p = "twin" -> <<[key |-> "color", admits |-> {"number"}],
                         [key |-> "trim", admits |-> {"short"}]>>

Length(form) == IF form = "long" THEN 2 ELSE 1

Entry(key, form, value) == [key |-> key, form |-> form, value |-> value]

(* A value that nothing was kept of: it is its first value. *)
Unkept == Entry("none", "none", 0)

Elements(s) == {s[i] : i \in DOMAIN s}
Keys(s) == {e.key : e \in Elements(s)}

RECURSIVE Size(_)
Size(s) == IF s = <<>> THEN 0 ELSE Length(Head(s).form) + Size(Tail(s))

(* The build holds a program's values, at their longest, to one snapshot. *)
Longest(line) ==
    Entry(line.key, CHOOSE form \in line.admits :
                        \A other \in line.admits : Length(other) <= Length(form), 0)
ASSUME \A p \in Programs :
    Size([i \in DOMAIN Lines(p) |-> Longest(Lines(p)[i])]) <= Room

(***************************************************************************)
(* The range. Its cells lie one behind the other, unit after unit. A cell  *)
(* of turn 0 holds no whole snapshot. It may read erased all the same: no  *)
(* read tells Torn from Clean, which alone may be written.                 *)
(***************************************************************************)
Cells == 1..(Units * Slots)
Cell(u, s) == (u - 1) * Slots + s
UnitOf(c) == (c - 1) \div Slots + 1
SlotOf(c) == ((c - 1) % Slots) + 1
CellsOf(u) == {c \in Cells : UnitOf(c) = u}
UnitAfter(u) == (u % Units) + 1

Snapshot(turn, entries) == [turn |-> turn, entries |-> entries]
Torn == Snapshot(0, <<>>)
Clean == Snapshot(0, <<Unkept>>)
Whole(x) == x.turn > 0

VARIABLES
    range,          \* each cell: the set of what a read of it may give
    run,            \* the program that runs, or "none" without power
    values,         \* its values: for each line an entry, or Unkept
    sequence,       \* all that the board keeps, as this start has it in RAM
    owed,           \* a value was set since the last save began
    saving,         \* FALSE once an operation failed in this start
    at,             \* where the writer stands: unit, next slot, turn
    op,             \* the operation that is out
    \* What the properties compare with. No rule of the board reads these.
    paid,           \* the writes begun since this start's last erase
    ended,          \* the entries of the last save that ended
    unended,        \* those of each save that was cut or failed behind it
    seen,           \* what the last start read, or a save that ended since
    doubt,          \* what was cut or failed since that
    changed,        \* the program has set a value since the last save began
    asked,          \* `changed' as the last operation began
    unread,         \* the read of this start was refused
    cleared         \* FALSE once a clearing was cut, until one completes

board == <<run, values, sequence, owed, saving, at, op>>
history == <<ended, unended, seen, doubt, cleared>>
watch == <<paid, changed, asked, unread>>
vars == <<range, board, history, watch>>

NoOp == [do |-> "none", place |-> 0, holds |-> Torn]
Erase(u) == [do |-> "erase", place |-> u, holds |-> Torn]
Write(c, x) == [do |-> "write", place |-> c, holds |-> x]

(***************************************************************************)
(* The reader. What was read is a function from the cells.                 *)
(***************************************************************************)
Newer(read, c, d) ==
    CASE Fault = "first_found" -> c < d
      [] Fault = "place_ignored" -> read[c].turn > read[d].turn
      [] Fault = "place_before_turn" /\ UnitOf(c) = UnitOf(d) -> c > d
      [] OTHER -> \/ read[c].turn > read[d].turn
                  \/ read[c].turn = read[d].turn /\ c > d

(* The cells that no other is newer than: one, unless none is whole. *)
Newest(read) ==
    {c \in Cells : Whole(read[c]) /\
        \A d \in Cells \ {c} : Whole(read[d]) => ~Newer(read, d, c)}

(* What the range may read as, from one start to the next. *)
RECURSIVE ReadingsFrom(_)
ReadingsFrom(c) == IF c \notin Cells THEN {<<>>}
                   ELSE {<<x>> \o rest : x \in range[c], rest \in ReadingsFrom(c + 1)}
Readings == ReadingsFrom(1)

Answers(read) == IF Newest(read) = {} THEN {<<>>}
                 ELSE {read[c].entries : c \in Newest(read)}

(* A value is handed the entry of its key, the first where foreign bytes   *)
(* have two, if the line admits its form.                                  *)
Handed(line, entries) ==
    LET found == {i \in DOMAIN entries :
                    IF Fault = "key_unread" THEN entries[i].form \in line.admits
                    ELSE entries[i].key = line.key}
        first == CHOOSE i \in found : \A j \in found :
                    IF Fault = "last_of_key" THEN i >= j ELSE i <= j
        admitted == IF Fault = "length_exact" THEN {Longest(line).form} ELSE line.admits
    IN IF found # {} /\ entries[first].form \in admitted THEN entries[first] ELSE Unkept

(***************************************************************************)
(* The sequence that a save writes: the program's kept values, then the    *)
(* others in their order, cut before the first that has no room.           *)
(***************************************************************************)
IsKept(e) == e # Unkept
Kept == SelectSeq(values, IsKept)

Replaced == IF Fault = "key_claimed"
            THEN {Lines(run)[i].key : i \in DOMAIN values} ELSE Keys(Kept)
Others(entries) == LET Stays(e) == e.key \notin Replaced
                   IN SelectSeq(entries, Stays)

RECURSIVE Fitting(_, _)
Fitting(s, room) ==
    IF s = <<>> THEN <<>>
    ELSE IF Length(Head(s).form) > room
    THEN IF Fault = "gap_filled" THEN Fitting(Tail(s), room) ELSE <<>>
    ELSE <<Head(s)>> \o Fitting(Tail(s), room - Length(Head(s).form))

Composed == IF Fault = "own_entries_alone" THEN Kept
            ELSE Fitting(Kept \o Others(sequence), Room)

(***************************************************************************)
(* The beginning. Foreign bytes are whole snapshots of any turns, in any   *)
(* places; one of theirs has a key twice. Each reads the same at every     *)
(* start. Bytes that do not, left by another system's cut erase, are       *)
(* outside the model: behind them the first saves may not last.            *)
(***************************************************************************)
ForeignEntries == {<<Entry("color", "short", 1)>>,
                   <<Entry("color", "number", 1), Entry("color", "short", 2)>>}
ForeignCells == {Torn} \cup {Snapshot(t, s) : t \in 1..MaxTurn, s \in ForeignEntries}

Init ==
    /\ range \in [Cells -> {{x} : x \in IF Foreign THEN ForeignCells ELSE {Torn}}]
    /\ run = "none" /\ values = <<>> /\ sequence = <<>> /\ owed = FALSE
    /\ saving = FALSE /\ at = [unit |-> Units, next |-> Slots + 1, turn |-> 0]
    /\ op = NoOp /\ paid = 0
    /\ \E read \in Readings : ended \in Answers(read)
    /\ unended = {} /\ seen = ended /\ doubt = {} /\ cleared = TRUE
    /\ changed = FALSE /\ asked = TRUE /\ unread = FALSE

(***************************************************************************)
(* The writer. It stands behind the newest snapshot's unit as behind one   *)
(* that is full, so a start's first save goes the way of every save that   *)
(* finds its unit full.                                                    *)
(***************************************************************************)
Full(u, turn) == [unit |-> u, next |-> Slots + 1, turn |-> turn]

(* The writer's turn at a start: the newest's. Each unit that it erases has *)
(* the one after. The fault takes the next at the start and keeps it.      *)
Turn(newest) == IF Fault = "turn_reused" THEN newest + 1 ELSE newest

Standing(read, c) ==
    IF Fault = "found_slot_written" /\ SlotOf(c) < Slots /\ ~Whole(read[c + 1])
    THEN [unit |-> UnitOf(c), next |-> SlotOf(c) + 1, turn |-> read[c].turn]
    ELSE Full(UnitOf(c), Turn(read[c].turn))

(* A start: it reads the whole range and hands its program the values. *)
Starts(p, read) ==
    /\ run' = p /\ owed' = (Fault = "start_saves") /\ saving' = TRUE
    /\ IF Newest(read) = {}
       THEN sequence' = <<>> /\ at' = Full(Units, Turn(0))
       ELSE \E c \in Newest(read) :
                sequence' = read[c].entries /\ at' = Standing(read, c)
    /\ values' = [i \in DOMAIN Lines(p) |-> Handed(Lines(p)[i], sequence')]

Start ==
    /\ run = "none"
    /\ \E p \in Programs, read \in Readings : Starts(p, read)
    /\ seen' = sequence' /\ doubt' = {}
    /\ paid' = Slots /\ changed' = FALSE /\ unread' = FALSE
    /\ UNCHANGED <<range, op, ended, unended, asked, cleared>>

(* The read of a unit is refused: the program has its first values, and    *)
(* nothing is written in this start.                                       *)
StartUnread ==
    /\ run = "none"
    /\ \E p \in Programs :
        IF Fault = "unread_is_empty"
        THEN \E u \in 1..Units, read \in Readings :
                Starts(p, [c \in Cells |-> IF UnitOf(c) = u THEN Torn ELSE read[c]])
        ELSE /\ run' = p /\ owed' = FALSE /\ saving' = FALSE
             /\ sequence' = <<>> /\ at' = Full(Units, 0)
             /\ IF Fault = "unread_handed"
                THEN \E read \in Readings, c \in Cells :
                        values' = [i \in DOMAIN Lines(p) |-> Handed(Lines(p)[i], read[c].entries)]
                ELSE values' = [i \in DOMAIN Lines(p) |-> Unkept]
    /\ paid' = Slots /\ changed' = FALSE /\ unread' = TRUE
    /\ UNCHANGED <<range, op, asked, history>>

(* A program sets a value, while an operation is out too. To set a kept    *)
(* value to what it is costs nothing. Once saving is over a value is RAM's *)
(* alone, and no longer followed.                                          *)
Set ==
    /\ run # "none" /\ saving
    /\ \E i \in DOMAIN values, v \in Values :
        \E form \in Lines(run)[i].admits :
            /\ values[i] # Entry(Lines(run)[i].key, form, v)
            /\ values' = [values EXCEPT ![i] = Entry(Lines(run)[i].key, form, v)]
    /\ owed' = TRUE /\ changed' = TRUE
    /\ UNCHANGED <<range, run, sequence, saving, at, op, paid, asked, unread, history>>

MayBegin == run # "none" /\ saving /\ owed /\ op = NoOp

(* The unit is full. Without a next turn saving is over. *)
NextTurn == CASE Fault = "turn_reused" -> at.turn
              [] Fault = "turn_wraps" /\ at.turn = MaxTurn -> 1
              [] OTHER -> at.turn + 1

BeginErase ==
    /\ MayBegin /\ at.next > Slots /\ NextTurn <= MaxTurn
    /\ op' = Erase(IF Fault = "head_erased" THEN at.unit ELSE UnitAfter(at.unit))
    /\ asked' = changed
    /\ UNCHANGED <<range, run, values, sequence, owed, saving, at, paid, changed, unread, history>>

(* It writes the values as they now stand; a later change owes the next. *)
BeginWrite ==
    /\ MayBegin /\ at.next <= Slots
    /\ op' = Write(Cell(at.unit, at.next), Snapshot(at.turn, Composed))
    /\ owed' = FALSE
    /\ asked' = changed /\ changed' = FALSE /\ paid' = paid + 1
    /\ UNCHANGED <<range, run, values, sequence, saving, at, unread, history>>

Opened == at' = [unit |-> op.place, next |-> 1, turn |-> NextTurn]

EraseEnds ==
    /\ op.do = "erase"
    /\ range' = [c \in Cells |-> IF UnitOf(c) = op.place THEN {Clean} ELSE range[c]]
    /\ Opened /\ op' = NoOp /\ paid' = 0
    /\ UNCHANGED <<run, values, sequence, owed, saving, changed, asked, unread, history>>

WriteEnds ==
    /\ op.do = "write"
    /\ range' = [range EXCEPT ![op.place] = {op.holds}]
    /\ at' = [at EXCEPT !.next = @ + 1] /\ op' = NoOp
    /\ sequence' = IF Fault = "dropped_returns"
                   THEN op.holds.entries \o
                        SelectSeq(sequence, LAMBDA e : e.key \notin Keys(op.holds.entries))
                   ELSE op.holds.entries
    /\ seen' = op.holds.entries /\ doubt' = {}
    /\ IF cleared THEN ended' = op.holds.entries /\ unended' = {}
       ELSE UNCHANGED <<ended, unended>>
    /\ UNCHANGED <<run, values, owed, saving, cleared, watch>>

(***************************************************************************)
(* The memory. An operation that did not complete, cut or refused, leaves  *)
(* of its target one of these. Each cell of an erase may from then on read *)
(* either way at each start; a write leaves its slot settled. Nothing else *)
(* changes, and no snapshot comes to stand that did not stand in the cell  *)
(* and was not being written.                                              *)
(***************************************************************************)
Unerased(c) == {x \in range[c] : Whole(x)} \cup {Torn}

Forged == Snapshot(MaxTurn, <<Entry("color", "short", 0)>>)

Partly(r) ==
    \/ /\ op.do = "erase"
       /\ r = [c \in Cells |-> IF UnitOf(c) = op.place THEN Unerased(c) ELSE range[c]]
    \/ /\ op.do = "write"
       /\ \E left \in IF Fault = "memory_unsettled" THEN {{op.holds, Torn}}
                      ELSE {{op.holds}, {Torn}} :
            r = [range EXCEPT ![op.place] = left]
    \/ /\ Fault = "memory_spreads" /\ op # NoOp
       /\ \E c \in Cells : r = [range EXCEPT ![c] = {Torn}]
    \/ /\ Fault = "memory_forges" /\ op # NoOp
       /\ \E c \in IF op.do = "erase" THEN CellsOf(op.place) ELSE {op.place} :
            r = [range EXCEPT ![c] = {Forged}]

(* What the save that did not end may have left to be read. One that left  *)
(* nothing is forgotten, since no start can read it.                       *)
Readable(saves) == {s \in saves : \E c \in Cells : \E x \in range'[c] :
                        Whole(x) /\ x.entries = s}
LeftBehind ==
    IF op.do = "write" /\ cleared
    THEN /\ unended' = Readable(unended \cup {op.holds.entries})
         /\ doubt' = Readable(doubt \cup {op.holds.entries})
         /\ UNCHANGED <<ended, seen, cleared>>
    ELSE UNCHANGED history

(* An operation is refused, or a write does not read back as written. Of   *)
(* an erase the board may find its unit without a snapshot all the same.   *)
Fails ==
    /\ op # NoOp /\ Partly(range') /\ LeftBehind /\ op' = NoOp
    /\ IF Fault = "erase_by_reading" /\ op.do = "erase"
       THEN Opened /\ UNCHANGED saving
       ELSE /\ saving' = (Fault = "switch_again" /\ op.do = "erase")
            /\ UNCHANGED at
    /\ paid' = IF op.do = "erase" THEN 0 ELSE paid
    /\ UNCHANGED <<run, values, sequence, owed, changed, asked, unread>>

(* Without power RAM is gone. *)
Down ==
    /\ run' = "none" /\ values' = <<>> /\ sequence' = <<>> /\ owed' = FALSE
    /\ saving' = FALSE /\ at' = Full(Units, 0) /\ op' = NoOp
    /\ paid' = 0 /\ changed' = FALSE /\ unread' = FALSE /\ UNCHANGED asked

PowerLost ==
    /\ run # "none" /\ Down
    /\ IF op = NoOp THEN UNCHANGED <<range, history>> ELSE Partly(range') /\ LeftBehind

(***************************************************************************)
(* The command that clears everything, while no program runs. It erases    *)
(* unit after unit; cut short, it leaves some erased, one in doubt and the *)
(* rest as they were.                                                      *)
(***************************************************************************)
Clear ==
    /\ Clears /\ run = "none"
    /\ range' = [c \in Cells |-> {Clean}]
    /\ ended' = <<>> /\ unended' = {} /\ seen' = <<>> /\ doubt' = {} /\ cleared' = TRUE
    /\ UNCHANGED <<board, watch>>

ClearCut ==
    /\ Clears /\ run = "none"
    /\ \E done \in SUBSET (1..Units), u \in 1..Units :
        range' = [c \in Cells |-> IF UnitOf(c) = u THEN Unerased(c)
                                  ELSE IF UnitOf(c) \in done THEN {Clean} ELSE range[c]]
    /\ ended' = <<>> /\ unended' = {} /\ seen' = <<>> /\ doubt' = {} /\ cleared' = FALSE
    /\ UNCHANGED <<board, watch>>

Next ==
    \/ Start \/ StartUnread \/ Set \/ BeginErase \/ BeginWrite
    \/ EraseEnds \/ WriteEnds \/ Fails \/ PowerLost \/ Clear \/ ClearCut

Spec == Init /\ [][Next]_vars

(***************************************************************************)
(* Properties. Behind a clearing that was cut a save may not last, so      *)
(* those that say `cleared' claim nothing until a clearing completes.      *)
(***************************************************************************)
TypeOK ==
    /\ \A c \in Cells : range[c] # {} /\ \A x \in range[c] : x.turn \in 0..MaxTurn
    /\ run \in Programs \cup {"none"} /\ owed \in BOOLEAN /\ saving \in BOOLEAN
    /\ at.unit \in 1..Units /\ at.next \in 1..(Slots + 1) /\ at.turn \in 0..(MaxTurn + 1)
    /\ op.do \in {"none", "erase", "write"} /\ paid \in 0..(2 * Slots)
    /\ cleared \in BOOLEAN

(* What a start would read, were it to come now. *)
WouldRead == UNION {Answers(read) : read \in Readings}

(* After a power cut at any instant a start reads the save that ended      *)
(* last, or one that was cut or failed behind it.                          *)
OldOrNew == run = "none" /\ cleared => WouldRead \subseteq {ended} \cup unended

(* What a start has read stands as a save that ended does: no start goes   *)
(* back behind it.                                                         *)
LaterSaveStands == run = "none" /\ cleared => WouldRead \subseteq {seen} \cup doubt

(* Whatever the bytes, one whole snapshot is the newest. *)
OneAnswer ==
    \A read \in Readings :
        (\E c \in Cells : Whole(read[c])) => Cardinality(Newest(read)) = 1

(* A save holds the program's kept values, and behind them what was kept   *)
(* before, in its order, without the keys that were set and up to the      *)
(* first that has no room.                                                 *)
OthersStay ==
    op.do = "write" /\ ~changed =>
        LET saved == op.holds.entries
            rest == SelectSeq(seen, LAMBDA e : e.key \notin Keys(Kept))
            n == Len(saved) - Len(Kept)
        IN /\ n \in 0..Len(rest)
           /\ saved = Kept \o SubSeq(rest, 1, n)
           /\ n < Len(rest) => Size(saved) + Length(rest[n + 1].form) > Room

(* A start between two saves makes no difference: the board goes on from   *)
(* what a start would read.                                                *)
StartChangesNothing == run # "none" /\ saving => sequence = seen

(* A program that has set nothing since has what was kept: for each of its *)
(* values the first entry of the key, unless the line does not admit it.   *)
KeptIsHanded ==
    run # "none" /\ saving /\ ~changed /\ op = NoOp =>
        \A i \in DOMAIN values :
            LET line == Lines(run)[i]
                same == SelectSeq(seen, LAMBDA e : e.key = line.key)
            IN values[i] = IF same # <<>> /\ Head(same).form \in line.admits
                           THEN Head(same) ELSE Unkept

(* A program is handed an entry of its value's key, in a form that the     *)
(* line admits.                                                            *)
NoForeign ==
    \A i \in DOMAIN values :
        values[i] # Unkept => /\ values[i].key = Lines(run)[i].key
                              /\ values[i].form \in Lines(run)[i].admits

(* A start that could not read the range hands out first values, and       *)
(* writes nothing.                                                         *)
UnreadIsFirst ==
    unread => op = NoOp /\ \A i \in DOMAIN values : values[i] = Unkept

(* No operation begins unless the program has set a value since the last   *)
(* save began: a start costs the memory nothing.                           *)
OnlySetsWrite == asked

(* A write goes to a slot behind an erase that completed, as the first. *)
WrittenOnce == op.do = "write" => range[op.place] = {Clean}

(* No erase falls on the unit of the newest snapshot. *)
HeadStays ==
    op.do = "erase" /\ cleared =>
        \A read \in Readings, c \in Cells : c \in Newest(read) => UnitOf(c) # op.place

(* A start's first erase is its own; every other follows as many writes as *)
(* a unit has slots.                                                       *)
EraseEarned == op.do = "erase" => paid >= Slots

(* No save has a turn below one that lies in the range. *)
NeverWraps ==
    op.do = "write" /\ cleared =>
        \A c \in Cells : \A x \in range[c] : x.turn <= op.holds.turn

=============================================================================
