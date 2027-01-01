-------------------------------- MODULE Rows --------------------------------
(***************************************************************************)
(* The log of rows that a board keeps by itself. A program adds rows, which *)
(* wait in RAM for a page; a page is written once, into a unit that the    *)
(* same start erased, and each unit's first page is a head, which says     *)
(* whose rows the unit holds. Power may go at any instant, in an operation *)
(* too, and any number of times; an operation or a start's read may be     *)
(* refused; a command may clear every row and be cut in that; and the      *)
(* range may begin with any bytes. A fetch may come at any time, so each   *)
(* property speaks of every reading that the range may give.               *)
(*                                                                         *)
(* The memory is that of `Memory.tla', whose slots are the pages here.     *)
(***************************************************************************)
EXTENDS Integers, Sequences, FiniteSets, TLC

CONSTANTS
    Units, Slots,   \* the range: its erase units, and the pages of each
    Tables,         \* the tables that a start's program may have
    PageRows,       \* the rows of a full page
    MaxRows,        \* the rows that are added in all
    Foreign,        \* TRUE: the range begins with any bytes
    Clears,         \* TRUE: the command that clears the rows is given
    Fault           \* "none", or the one fault that a broken config selects

Faults == {"none",
    \* of the reader
    "head_carried", "width_unread", "joined_by_number_alone", "unread_is_empty",
    \* of the writer
    "found_unit_continued", "page_rewritten", "full_unit_erased", "rows_carried",
    "refused_erase_taken", "number_of_the_unit_before", "number_of_each_unit",
    "number_alternates",
    \* of the clear
    "cleared_from_the_first", "clear_goes_on",
    \* of the memory, and of what another system left in it
    "memory_spreads", "memory_unsettled", "memory_forges", "memory_revives",
    "foreign_unsettled"}

ASSUME /\ Slots > 1 /\ PageRows \in Nat \ {0} /\ MaxRows \in Nat \ {0}
       /\ Foreign \in BOOLEAN /\ Clears \in BOOLEAN /\ Fault \in Faults

(* The columns of a table: two of them have as many. *)
Columns(table) == IF table = "motion" THEN 3 ELSE 2
ASSUME Tables \subseteq {"climate", "garden", "motion"}

(***************************************************************************)
(* Pages. A row is its place in the order of all adding; the rows that the *)
(* range begins with lie before the first, in the order of their cells. A  *)
(* start is its first row, and 0 for whoever wrote the foreign bytes. The  *)
(* reader sees of a head its number and table, and of a page of rows the   *)
(* rows and how many numbers each has; `start' and a page's table are for  *)
(* the properties alone.                                                   *)
(***************************************************************************)
Page(kind, number, table, start, rows) ==
    [kind |-> kind, number |-> number, table |-> table, start |-> start, rows |-> rows]
HeadPage(number, table, start) == Page("head", number, table, start, <<>>)
RowsPage(table, start, rows) == Page("rows", 0, table, start, rows)
Torn == Page("torn", 0, "none", 0, <<>>)
Clean == Page("clean", 0, "none", 0, <<>>)
OtherPage == Page("other", 0, "none", 0, <<>>)
Forged == RowsPage(CHOOSE t \in Tables : TRUE, 0, <<MaxRows + 1>>)

Confined == Fault # "memory_spreads"
Settled == Fault # "memory_unsettled"
Unforged == Fault # "memory_forges"
Unrevived == Fault # "memory_revives"

VARIABLES
    range,          \* each cell: the set of what a read of it may give
    half,           \* each cell: what a write that did not complete was to leave
    run,            \* the table of the program that runs, or "none"
    open,           \* the rows that wait in RAM
    writing,        \* FALSE once an operation failed in this start
    at,             \* where the writer stands: unit, next page, number
    op,             \* the operation that is out
    \* What the properties compare with. No rule of the board reads these.
    start,          \* this start's first row, or 0
    added,          \* the rows that were added in all
    written,        \* the rows whose page's write ended, and the first ones
    doubtful,       \* the units that a cut clear left in doubt, or foreign bytes
                    \* empty before others, and that nothing has erased since
    mixed           \* a clear was cut behind such a unit, and none ended since

board == <<run, open, writing, at, op, start>>
history == <<added, written, doubtful, mixed>>
memory == <<range, half>>
vars == <<memory, board, history>>

INSTANCE Memory

(***************************************************************************)
(* The reader. What was read is a function from the cells. Each unit is    *)
(* judged by itself: its rows are read under its own head.                 *)
(***************************************************************************)
IsHead(x) == x.kind = "head"
Head1(read, u) == read[Cell(u, 1)]

(* The unit whose head the rows of a unit are read under, or 0. *)
HeadUnit(read, u) ==
    IF Fault = "head_carried"
    THEN LET heads == {v \in 1..u : IsHead(Head1(read, v))}
         IN IF heads = {} THEN 0 ELSE CHOOSE v \in heads : \A w \in heads : w <= v
    ELSE IF IsHead(Head1(read, u)) THEN u ELSE 0

ColumnsOf(read, c) == Head1(read, HeadUnit(read, UnitOf(c))).table

IsFetched(read, c) ==
    /\ SlotOf(c) > 1 /\ read[c].kind = "rows"
    /\ HeadUnit(read, UnitOf(c)) # 0
    /\ Fault = "width_unread" \/ Columns(read[c].table) = Columns(ColumnsOf(read, c))

Fetched(read) == {c \in Cells : IsFetched(read, c)}

(* A unit goes on with the start of the unit before it. One that states    *)
(* its own place begins a start, whatever foreign bytes state before it.   *)
Joined(read, u) ==
    /\ u > 1 /\ IsHead(Head1(read, u)) /\ IsHead(Head1(read, u - 1))
    /\ Head1(read, u).number = Head1(read, u - 1).number
    /\ Fault = "joined_by_number_alone" \/ Head1(read, u).number # u

RowsIn(x) == {x.rows[i] : i \in DOMAIN x.rows}

(***************************************************************************)
(* The beginning. Foreign bytes are any whole pages: a page out of its     *)
(* place is as one of another layout, since the reader passes over both. A *)
(* unit may hold none before one that does, and is as one that a clear was *)
(* cut in. Each page reads the same at every start and fetch; the fault    *)
(* has bytes that do not, left by another system's cut erase.              *)
(***************************************************************************)
ForeignPages(c) ==
    {Torn, OtherPage} \cup
    IF SlotOf(c) = 1
    THEN {HeadPage(n, t, 0) : n \in 1..Units, t \in Tables}
    ELSE {RowsPage(t, 0, <<c - Units * Slots>>) : t \in Tables}

HasPage(read, u) == \E c \in CellsOf(u) : Whole(read[c])

Init ==
    /\ half = NoneHalf
    /\ \E first \in OneOfEach([c \in Cells |-> IF Foreign THEN ForeignPages(c)
                                               ELSE {Torn}], 1) :
        /\ range = [c \in Cells |-> IF Fault = "foreign_unsettled"
                                    THEN {first[c], Torn} ELSE {first[c]}]
        /\ written = IF Fault = "foreign_unsettled" THEN {}
                     ELSE UNION {RowsIn(first[c]) : c \in Fetched(first)}
        /\ doubtful = {u \in 1..Units : ~HasPage(first, u) /\
                            \E v \in (u + 1)..Units : HasPage(first, v)}
    /\ run = "none" /\ open = <<>> /\ writing = FALSE
    /\ at = [unit |-> 0, next |-> Slots + 1, number |-> 0]
    /\ op = NoOp /\ start = 0 /\ added = 0 /\ mixed = FALSE

(***************************************************************************)
(* The writer. It stands behind the last unit that holds a whole page, as  *)
(* behind one that is full, and has no number before its first erase.      *)
(***************************************************************************)
Last(read) ==
    LET units == {u \in 1..Units : HasPage(read, u)}
    IN IF units = {} THEN 0 ELSE CHOOSE u \in units : \A v \in units : v <= u

(* The number of the last unit's head, or 0. *)
LastNumber(read) ==
    IF Last(read) = 0 THEN 0 ELSE Head1(read, Last(read)).number

Standing(read) ==
    LET behind == [unit |-> Last(read), next |-> Slots + 1, number |-> 0]
        pages == {c \in CellsOf(Last(read)) : Whole(read[c])}
    IN CASE Fault = "full_unit_erased" /\ Last(read) > 0 ->
                [behind EXCEPT !.unit = @ - 1]
         [] Fault = "found_unit_continued" /\ Last(read) > 0 ->
                [behind EXCEPT
                    !.next = SlotOf(CHOOSE c \in pages : \A d \in pages : d <= c) + 1,
                    !.number = LastNumber(read)]
         [] Fault = "number_of_the_unit_before" ->
                [behind EXCEPT !.number = LastNumber(read)]
         [] Fault = "number_alternates" ->
                [behind EXCEPT !.number = IF LastNumber(read) = 1 THEN 2 ELSE 1]
         [] OTHER -> behind

(* A start: its pass reads the whole range. *)
Starts(table, read) ==
    /\ run' = table /\ writing' = TRUE /\ at' = Standing(read)
    /\ UNCHANGED <<memory, open, op, start, history>>

Start == run = "none" /\ \E t \in Tables, read \in Readings : Starts(t, read)

(* The read of a unit is refused: nothing is written in this start. *)
StartUnread ==
    /\ run = "none"
    /\ \E t \in Tables :
        IF Fault = "unread_is_empty"
        THEN \E u \in 1..Units, read \in Readings :
                Starts(t, [c \in Cells |-> IF UnitOf(c) = u THEN Torn ELSE read[c]])
        ELSE run' = t /\ UNCHANGED <<memory, open, writing, at, op, start, history>>

WritesRows == op.do = "write" /\ SlotOf(op.place) > 1

(* `Rows.add'. Rows join the open page until its own write begins. Once    *)
(* writing is over no row is kept, and none is followed.                   *)
Add ==
    /\ run # "none" /\ writing /\ ~WritesRows
    /\ Len(open) < PageRows /\ added < MaxRows
    /\ added' = added + 1 /\ open' = Append(open, added + 1)
    /\ start' = IF start = 0 THEN added + 1 ELSE start
    /\ UNCHANGED <<memory, run, writing, at, op, written, doubtful, mixed>>

(* The open page is due at any step at which it holds a row. *)
Due == run # "none" /\ writing /\ open # <<>> /\ op = NoOp

(* The unit is full. Behind the last unit the board is. *)
BeginErase ==
    /\ Due /\ at.next > Slots /\ at.unit < Units
    /\ op' = Erase(at.unit + 1)
    /\ UNCHANGED <<memory, run, open, writing, at, start, history>>

BeginWrite ==
    /\ Due /\ at.next <= Slots
    /\ op' = Write(Cell(at.unit, at.next),
                   IF at.next = 1 THEN HeadPage(at.number, run, start)
                   ELSE RowsPage(run, start, open))
    /\ UNCHANGED <<memory, run, open, writing, at, start, history>>

(* A start's number is the place of its first unit. *)
Opened ==
    at' = [unit |-> op.place, next |-> 1,
           number |-> IF at.number = 0 \/ Fault = "number_of_each_unit"
                      THEN op.place ELSE at.number]

EraseEnds ==
    /\ op.do = "erase" /\ Completes /\ Opened /\ op' = NoOp
    /\ doubtful' = doubtful \ {op.place}
    /\ UNCHANGED <<run, open, writing, start, added, written, mixed>>

HasRoom == WritesRows /\ Len(open) < PageRows

WriteEnds ==
    /\ op.do = "write" /\ Completes /\ op' = NoOp
    /\ at' = IF Fault = "page_rewritten" /\ HasRoom THEN at ELSE [at EXCEPT !.next = @ + 1]
    /\ open' = IF ~WritesRows \/ (Fault \in {"page_rewritten", "rows_carried"} /\ HasRoom)
               THEN open ELSE <<>>
    /\ written' = written \cup RowsIn(op.holds)
    /\ UNCHANGED <<run, writing, start, added, doubtful, mixed>>

(* An operation is refused, or a write does not read back as written: this *)
(* start writes nothing more.                                              *)
Fails ==
    /\ op # NoOp /\ BreaksOff /\ op' = NoOp
    /\ IF Fault = "refused_erase_taken" /\ op.do = "erase"
       THEN Opened /\ UNCHANGED <<open, writing>>
       ELSE open' = <<>> /\ writing' = FALSE /\ UNCHANGED at
    /\ UNCHANGED <<run, start, history>>

(* Without power RAM is gone, and the rows that waited in it. *)
PowerLost ==
    /\ run # "none"
    /\ IF op = NoOp THEN UNCHANGED memory ELSE BreaksOff
    /\ run' = "none" /\ open' = <<>> /\ writing' = FALSE
    /\ at' = [unit |-> 0, next |-> Slots + 1, number |-> 0]
    /\ op' = NoOp /\ start' = 0
    /\ UNCHANGED history

(***************************************************************************)
(* The command that clears the rows, while no program runs. It erases unit *)
(* after unit from the range's end, and goes on to the next only behind an *)
(* erase that completed. So one that was cut or refused leaves the units   *)
(* behind it erased, one in doubt, and the ones before it as they were.    *)
(***************************************************************************)
Clear ==
    /\ Clears /\ run = "none"
    /\ range' = [c \in Cells |-> {Clean}] /\ half' = NoneHalf
    /\ written' = {} /\ doubtful' = {} /\ mixed' = FALSE
    /\ UNCHANGED <<board, added>>

(* The units that are erased when the clear is cut in unit u. *)
ErasedBefore(u) ==
    CASE Fault = "cleared_from_the_first" -> {1..(u - 1)}
      [] Fault = "clear_goes_on" -> {done \cup ((u + 1)..Units) : done \in SUBSET (1..(u - 1))}
      [] OTHER -> {(u + 1)..Units}

ClearCutIn(u, done) ==
    LET untouched == {c \in Cells : UnitOf(c) \notin done \cup {u}}
        before == doubtful \ done
        held == \E c \in CellsOf(u) : \E x \in range[c] : Whole(x)
    IN /\ range' = [c \in Cells |-> IF UnitOf(c) = u THEN Unerased(c)
                                    ELSE IF c \in untouched THEN range[c] ELSE {Clean}]
       /\ half' = Forgotten(done \cup {u})
       /\ written' = written \cap
            UNION {UNION {RowsIn(x) : x \in range[c]} : c \in untouched}
       /\ doubtful' = IF held THEN before \cup {u} ELSE before
       /\ mixed' = (mixed \/ (held /\ \E v \in before : v < u))
       /\ UNCHANGED <<board, added>>

ClearCut ==
    /\ Clears /\ run = "none"
    /\ \E u \in 1..Units : \E done \in ErasedBefore(u) : ClearCutIn(u, done)

Next ==
    \/ Start \/ StartUnread \/ Add \/ BeginErase \/ BeginWrite
    \/ EraseEnds \/ WriteEnds \/ Fails \/ PowerLost \/ Clear \/ ClearCut

Spec == Init /\ [][Next]_vars

(***************************************************************************)
(* Properties.                                                             *)
(***************************************************************************)
TypeOK ==
    /\ \A c \in Cells : range[c] # {} /\ Clean \in range[c] => range[c] = {Clean}
    /\ run \in Tables \cup {"none"} /\ writing \in BOOLEAN
    /\ Len(open) <= PageRows /\ added \in 0..MaxRows /\ start \in 0..added
    /\ at.unit \in 0..Units /\ at.next \in 1..(Slots + 1) /\ at.number \in 0..Units
    /\ op.do \in {"none", "erase", "write"}
    /\ doubtful \subseteq 1..Units /\ mixed \in BOOLEAN

(* A page whose write ended is fetched until a clear reaches its unit, and *)
(* so are the whole pages that the range began with.                       *)
PagesStay ==
    \A read \in Readings :
        written \subseteq UNION {RowsIn(read[c]) : c \in Fetched(read)}

(* Rows are fetched in the order of their adding, behind those that the    *)
(* range began with.                                                       *)
Ordered ==
    \A read \in Readings : \A c, d \in Fetched(read) :
        c < d => \A i \in RowsIn(read[c]), j \in RowsIn(read[d]) : i <= j

(* So it is until a clear is cut in one unit while another before it is in *)
(* doubt: a start that finds neither's pages writes into the first, and    *)
(* the older rows of the second may read whole behind it.                  *)
InOrder == ~mixed => Ordered

(* On a memory that leaves a cut write unsettled one unit in doubt is      *)
(* enough for that.                                                        *)
InOrderUntilCut == doubtful = {} /\ ~mixed => Ordered

(* Each start is fetched apart and in one piece, whatever lies before it.  *)
StartsApart ==
    \A read \in Readings :
        /\ \A c \in Fetched(read) : read[c].start = Head1(read, UnitOf(c)).start
        /\ \A u \in 2..Units :
            LET one == Head1(read, u - 1)
                two == Head1(read, u)
            IN IsHead(one) /\ IsHead(two) /\ two.start # 0 =>
                (Joined(read, u) <=> one.start = two.start)

(* A write goes to a page behind an erase that completed, as the first. *)
WrittenOnce == op.do = "write" => range[op.place] = {Clean}

(* A row has as many numbers as its own unit's head has columns, and a row *)
(* that was added has the columns of its table.                            *)
OwnHead ==
    \A read \in Readings : \A c \in Fetched(read) :
        LET head == Head1(read, UnitOf(c))
        IN /\ IsHead(head) /\ Columns(head.table) = Columns(read[c].table)
           /\ read[c].start # 0 => head.table = read[c].table

(* Every row that is fetched was added or there at first, and comes once. *)
OnlyAdded ==
    \A read \in Readings : \A c \in Fetched(read) :
        /\ \A i \in RowsIn(read[c]) : i <= added
        /\ \A d \in Fetched(read) \ {c} : RowsIn(read[c]) \cap RowsIn(read[d]) = {}

(* No two starts in the range have one number. *)
NumbersApart ==
    LET heads == {x \in UNION {range[c] : c \in Cells} : IsHead(x) /\ x.start # 0}
    IN \A x, y \in heads : x.number = y.number => x.start = y.start

=============================================================================
