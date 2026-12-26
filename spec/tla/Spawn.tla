------------------------------- MODULE Spawn -------------------------------
(***************************************************************************)
(* The spawns of one app in turns: a spawn that waits for the cleanup of   *)
(* the slot it takes, beside that cleanup, other spawns of the class, a    *)
(* halt, and a monitor on the process that it started.                     *)
(*                                                                         *)
(* The app's slots take turns in slot order, round and round, by a cursor  *)
(* that a unit moves just past its slot.  A turn is one unit or more, at   *)
(* most Credit, and may end after any of them, which stands for every      *)
(* price and every length of a program's work.  The engine ends fewer: a   *)
(* grant that runs out only suspends a turn.  A step of a spawn looks its  *)
(* class up anew: the lowest slot of it that holds no live process is      *)
(* taken where it is empty, and ends the turn where its cleanup is not     *)
(* done.  A cleanup is Units units of its slot; the first finds the        *)
(* monitors on the process that was there.                                 *)
(***************************************************************************)
EXTENDS Integers, FiniteSets

CONSTANTS
    NP,          \* process slots of the app, 1..NP
    Class,       \* the slots of the class that is spawned
    Role,        \* slot -> what a process in it does: "spawns" again and
                 \* again; "keeps" one process, spawned again at each end that
                 \* a monitor tells it of; "ends" in its first step
    InitLive,    \* the slots with a process at the start
    Units,       \* the units of a cleanup
    Credit,      \* the most units of a turn
    Halts,       \* whether the host may halt the app
    Fault        \* "none", or the one fault that a broken config selects

Slots == 1..NP
Nobody == 0      \* no slot

Faults == {"none", "refuses_cleanup", "goes_on", "halted_runs", "late_monitor_waits"}
ASSUME /\ Class \subseteq Slots /\ InitLive \subseteq Slots
       /\ Slots \ Class \subseteq InitLive
       /\ Role \in [Slots -> {"spawns", "keeps", "ends"}]
       /\ Units >= 1 /\ Credit >= 1 /\ Halts \in BOOLEAN /\ Fault \in Faults

VARIABLES
    st,          \* slot -> "empty", "live", or "ended" with its cleanup owed
    owed,        \* slot -> the units that its cleanup owes
    pend,        \* slot -> whether a spawn of its process gave up its turn
    addr,        \* slot -> the address that its last spawn returned: a slot,
                 \* or Nobody, and whether the process it names still lives
    mon,         \* slot -> "none", a monitor that "waits", or one that "fired"
    cur,         \* the slot whose unit ran last
    turn, left,  \* the slot whose turn it is, or Nobody, and the units it has
                 \* left
    halted, hv,  \* whether the app is halted, and the next slot that its halt
                 \* visits
    seen,        \* ghost: slot -> the slot that its spawn last gave up a turn
                 \* for, and what its cleanup owed then
    said         \* ghost: the last step and what it found
vars == <<st, owed, pend, addr, mon, cur, turn, left, halted, hv, seen, said>>

NoWait == <<Nobody, 0>>
NoAddr == <<Nobody, FALSE>>
Quiet  == [act |-> "none", who |-> Nobody, free |-> FALSE, again |-> FALSE]
Say(a, p) == said' = [Quiet EXCEPT !.act = a, !.who = p]

\* The slots of the class that a spawn can take, clean or not.
Free   == {s \in Class : st[s] # "live"}
Lowest == CHOOSE s \in Free : \A x \in Free : s <= x

\* A live process of a running app has a step, but for a keeper that waits for
\* an end; an ended one has its cleanup, in a halted app too.
Ready(p) == \/ st[p] = "ended"
            \/ /\ st[p] = "live" /\ (~halted \/ Fault = "halted_runs")
               /\ mon[p] # "waits"
Distance(p) == (p - cur - 1 + NP) % NP
Next1 == CHOOSE p \in Slots : Ready(p) /\ \A x \in Slots : Ready(x) => Distance(p) <= Distance(x)

----------------------------------------------------------------------------
\* The engine: a halt's visits go first, then a turn.
Dispatch ==
    /\ turn = Nobody /\ (halted => hv > NP \/ Fault = "halted_runs")
    /\ \E p \in Slots : Ready(p)
    /\ turn' = Next1 /\ left' = Credit
    /\ said' = Quiet
    /\ UNCHANGED <<st, owed, pend, addr, mon, cur, halted, hv, seen>>

\* A unit of the slot whose turn it is.  goes: whether the turn may go on.
Unit(p, goes) ==
    /\ cur' = p
    /\ \/ goes /\ left > 1 /\ turn' = p /\ left' = left - 1
       \/ turn' = Nobody /\ left' = 0
    /\ UNCHANGED <<halted, hv>>

\* A step of a spawn, the first of it or a later one.
SpawnStep(p) ==
    /\ st[p] = "live" /\ mon[p] = "none"
    /\ Role[p] = "spawns" \/ (Role[p] = "keeps" /\ addr[p] = NoAddr)
    /\ \/ /\ IF Free = {} THEN TRUE
             ELSE Fault = "refuses_cleanup" /\ st[Lowest] = "ended"
          /\ said' = [act |-> "NoSlot", who |-> p, free |-> Free # {}, again |-> FALSE]
          /\ pend' = [pend EXCEPT ![p] = FALSE]
          /\ seen' = [seen EXCEPT ![p] = NoWait]
          /\ Unit(p, TRUE)
          /\ UNCHANGED <<st, owed, addr, mon>>
       \/ /\ Free # {} /\ st[Lowest] = "ended" /\ Fault # "refuses_cleanup"
          /\ said' = [act |-> "GiveUp", who |-> p, free |-> TRUE,
                      again |-> seen[p] = <<Lowest, owed[Lowest]>>]
          /\ pend' = [pend EXCEPT ![p] = TRUE]
          /\ seen' = [seen EXCEPT ![p] = <<Lowest, owed[Lowest]>>]
          /\ Unit(p, Fault = "goes_on")
          /\ UNCHANGED <<st, owed, addr, mon>>
       \/ /\ Free # {} /\ st[Lowest] = "empty"
          /\ Say("Commit", p)
          /\ st' = [st EXCEPT ![Lowest] = "live"]
          /\ pend' = [pend EXCEPT ![p] = FALSE]
          /\ seen' = [x \in Slots |-> IF x = p \/ seen[x][1] = Lowest THEN NoWait
                                      ELSE seen[x]]
          /\ addr' = [addr EXCEPT ![p] = <<Lowest, TRUE>>]
          /\ Unit(p, TRUE)
          /\ UNCHANGED <<owed, mon>>

\* A keeper registers a monitor on the process it started: it waits for a live
\* one, and fires at once for one that has ended.
WatchStep(p) ==
    /\ st[p] = "live" /\ Role[p] = "keeps" /\ mon[p] = "none" /\ addr[p] # NoAddr
    /\ mon' = [mon EXCEPT ![p] =
                  IF addr[p][2] \/ Fault = "late_monitor_waits" THEN "waits"
                  ELSE "fired"]
    /\ Say("Watch", p) /\ Unit(p, mon'[p] = "fired")
    /\ UNCHANGED <<st, owed, pend, addr, seen>>

\* It takes the monitor's message.
TakeStep(p) ==
    /\ st[p] = "live" /\ mon[p] = "fired"
    /\ mon' = [mon EXCEPT ![p] = "none"] /\ addr' = [addr EXCEPT ![p] = NoAddr]
    /\ Say("Take", p) /\ Unit(p, TRUE)
    /\ UNCHANGED <<st, owed, pend, seen>>

\* A process that is detached: its slot is ended and its address names nobody.
Detach(p) ==
    /\ st' = [st EXCEPT ![p] = "ended"] /\ owed' = [owed EXCEPT ![p] = Units]
    /\ pend' = [pend EXCEPT ![p] = FALSE]
    /\ seen' = [seen EXCEPT ![p] = NoWait]
    /\ addr' = [x \in Slots |-> IF x = p THEN NoAddr
                                ELSE IF addr[x][1] = p THEN <<p, FALSE>>
                                ELSE addr[x]]

EndStep(p) ==
    /\ st[p] = "live" /\ Role[p] = "ends"
    /\ Detach(p) /\ Say("End", p) /\ Unit(p, TRUE) /\ UNCHANGED mon

\* A unit of a cleanup.  The first fires the monitors that wait on the process
\* that ended; the last leaves the slot empty.
CleanStep(p) ==
    /\ st[p] = "ended"
    /\ owed' = [owed EXCEPT ![p] = @ - 1]
    /\ st' = [st EXCEPT ![p] = IF owed[p] = 1 THEN "empty" ELSE "ended"]
    /\ mon' = [x \in Slots |->
                  IF x = p THEN "none"
                  ELSE IF /\ owed[p] = Units /\ st[x] = "live"
                          /\ mon[x] = "waits" /\ addr[x] = <<p, FALSE>> THEN "fired"
                  ELSE mon[x]]
    /\ Say("Clean", p) /\ Unit(p, owed[p] > 1)
    /\ UNCHANGED <<pend, addr, seen>>

Step(p) == \/ SpawnStep(p) \/ WatchStep(p) \/ TakeStep(p) \/ EndStep(p)
           \/ CleanStep(p)

\* The host halts the app between two turns, in one change; the visits of its
\* slots follow, in slot order, and end each live process.
Halt ==
    /\ Halts /\ ~halted /\ turn = Nobody
    /\ halted' = TRUE /\ hv' = 1 /\ said' = Quiet
    /\ UNCHANGED <<st, owed, pend, addr, mon, cur, turn, left, seen>>
Visit ==
    /\ halted /\ hv <= NP /\ turn = Nobody
    /\ hv' = hv + 1
    /\ IF st[hv] = "live" THEN Detach(hv) /\ Say("End", hv)
       ELSE said' = Quiet /\ UNCHANGED <<st, owed, pend, seen, addr>>
    /\ UNCHANGED <<mon, cur, turn, left, halted>>

Init ==
    /\ st = [p \in Slots |-> IF p \in InitLive THEN "live" ELSE "empty"]
    /\ owed = [p \in Slots |-> 0] /\ pend = [p \in Slots |-> FALSE]
    /\ addr = [p \in Slots |-> NoAddr] /\ mon = [p \in Slots |-> "none"]
    /\ cur = NP /\ turn = Nobody /\ left = 0
    /\ halted = FALSE /\ hv = NP + 1
    /\ seen = [p \in Slots |-> NoWait] /\ said = Quiet

Engine == Dispatch \/ Visit \/ (turn # Nobody /\ Step(turn))
Next == Engine \/ Halt

\* The engine goes on while it has something to do.
Spec == Init /\ [][Next]_vars /\ WF_vars(Engine)

----------------------------------------------------------------------------
TypeOK ==
    /\ st \in [Slots -> {"empty", "live", "ended"}] /\ owed \in [Slots -> 0..Units]
    /\ pend \in [Slots -> BOOLEAN]
    /\ addr \in [Slots -> (Class \cup {Nobody}) \X BOOLEAN]
    /\ mon \in [Slots -> {"none", "waits", "fired"}]
    /\ cur \in Slots /\ turn \in Slots \cup {Nobody} /\ left \in 0..Credit
    /\ halted \in BOOLEAN /\ hv \in 1..(NP + 1)

\* A spawn answers that there is no slot only where every slot of the class
\* holds a live process.
NoSlotIsTrue == ~(said.act = "NoSlot" /\ said.free)

\* A spawn gives up its turn at most once for each unit that the cleanup of the
\* slot it waits for owes.  Two waits for one slot are told apart from the last
\* wait alone, since that slot has a turn between two looks of one spawner.
OnceForEachUnit == ~said.again

\* A process of a halted app takes no step, so a spawn that is pending when its
\* app is halted starts nothing.
HaltedStepsNot ==
    ~(halted /\ said.act \in {"Commit", "NoSlot", "GiveUp", "Watch", "Take"})

\* A program that keeps one process, and spawns it again once a monitor has told
\* it of the end, is never without a slot.
KeeperFindsASlot == ~(said.act = "NoSlot" /\ Role[said.who] = "keeps")

\* Every pending spawn is answered, or its process ends.
SpawnAnswered == \A p \in Slots : pend[p] ~> ~pend[p]

\* A watcher that waits for an end learns of it, or ends itself: a process that
\* it watches ends in its first step.
EndLearned == \A p \in Slots : (mon[p] = "waits") ~> (mon[p] # "waits")

\* A halted app comes to rest with every slot empty.
HaltedRests == halted ~> (\A p \in Slots : st[p] = "empty")

----------------------------------------------------------------------------
\* The scenarios of the configurations.
\* Two processes that the app started spawn into a class of two slots behind
\* them.
TwoRole == <<"spawns", "spawns", "ends", "ends">>
\* A keeper and a class of one slot.
KeeperRole == <<"keeps", "ends">>
\* A class of four slots that spawns itself, with spawners in its second and
\* its fourth: slots 1 and 3, whose processes end at once, stand on both sides
\* of the first spawner.
SelfRole == <<"ends", "spawns", "ends", "spawns">>
=============================================================================
