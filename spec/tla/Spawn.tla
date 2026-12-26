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
(* grant that runs out only suspends a turn.  The first step of a spawn    *)
(* takes the lowest slot of its class that holds no live process and that  *)
(* no pending spawn took, or answers that there is none.  A process begins *)
(* there at once where the slot is empty.  Where its cleanup is not done   *)
(* the step ends the turn, and the next one looks at that slot again.  A   *)
(* cleanup is Units units of its slot; the first finds the monitors on the *)
(* process that was there.  Two things are simpler than in the engine: no  *)
(* slot is retired, and a process that spawns may end by itself while its  *)
(* spawn is pending, which there takes a halt.                             *)
(***************************************************************************)
EXTENDS Integers, FiniteSets

CONSTANTS
    NP,          \* process slots of the app, 1..NP
    Class,       \* the slots of the class that is spawned
    Role,        \* slot -> what a process in it does: "spawns" again and
                 \* again; "quits" is one that spawns too and may end before any
                 \* step; "keeps" one process, spawned again at each end that a
                 \* monitor tells it of; "ends" in its first step
    InitLive,    \* the slots with a process at the start
    Units,       \* the units of a cleanup
    Credit,      \* the most units of a turn
    Halts,       \* whether the host may halt the app
    Fault        \* "none", or the one fault that a broken config selects

Slots == 1..NP
Nobody == 0      \* no slot

Faults == {"none", "refuses_cleanup", "goes_on", "halted_runs", "late_monitor_waits",
           "looks_anew", "taken_twice", "kept_after_end", "kept_over_halt"}
ASSUME /\ Class \subseteq Slots /\ InitLive \subseteq Slots
       /\ Slots \ Class \subseteq InitLive
       /\ Role \in [Slots -> {"spawns", "quits", "keeps", "ends"}]
       /\ Units >= 1 /\ Credit >= 1 /\ Halts \in BOOLEAN /\ Fault \in Faults

VARIABLES
    st,          \* slot -> "empty", "live", or "ended" with its cleanup owed
    owed,        \* slot -> the units that its cleanup owes
    takes,       \* slot -> the slot that the pending spawn of its process took,
                 \* or Nobody
    addr,        \* slot -> the address that its last spawn returned: a slot,
                 \* or Nobody, and whether the process it names still lives
    mon,         \* slot -> "none", a monitor that "waits", or one that "fired"
    cur,         \* the slot whose unit ran last
    turn, left,  \* the slot whose turn it is, or Nobody, and the units it has
                 \* left
    halted, hv,  \* whether the app is halted, and the next slot that its halt
                 \* visits
    due,         \* ghost: slot -> the turns that its pending spawn may still
                 \* give up: one for each unit owed when it took its slot
    said         \* ghost: the last step and what it found
vars == <<st, owed, takes, addr, mon, cur, turn, left, halted, hv, due, said>>

NoAddr == <<Nobody, FALSE>>
Quiet  == [act |-> "none", who |-> Nobody, free |-> FALSE, over |-> FALSE]
Say(a, p) == said' = [Quiet EXCEPT !.act = a, !.who = p]

\* The slots of the class that a spawn can take, clean or not, beside the slots
\* that are taken.
Free(taken) == {s \in Class : st[s] # "live"} \ taken
Taken    == IF Fault \in {"looks_anew", "taken_twice"} THEN {}
            ELSE {takes[x] : x \in Slots}
FirstLook == LET free == Free(Taken) IN
             IF free = {} THEN Nobody ELSE CHOOSE s \in free : \A x \in free : s <= x

\* The slot that a step of p's spawn looks at, or Nobody: the one it took, or
\* the one that its first step takes.
Its(p) == IF takes[p] = Nobody \/ Fault = "looks_anew" THEN FirstLook ELSE takes[p]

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
    /\ UNCHANGED <<st, owed, takes, addr, mon, cur, halted, hv, due>>

\* A unit of the slot whose turn it is.  goes: whether the turn may go on.
Unit(p, goes) ==
    /\ cur' = p
    /\ \/ goes /\ left > 1 /\ turn' = p /\ left' = left - 1
       \/ turn' = Nobody /\ left' = 0
    /\ UNCHANGED <<halted, hv>>

\* A step of a spawn, the first of it or a later one.
SpawnStep(p) ==
    /\ st[p] = "live" /\ mon[p] = "none"
    /\ Role[p] \in {"spawns", "quits"} \/ (Role[p] = "keeps" /\ addr[p] = NoAddr)
    /\ LET s == Its(p) IN
       IF s = Nobody \/ (Fault = "refuses_cleanup" /\ st[s] = "ended") THEN
          /\ said' = [Quiet EXCEPT !.act = "NoSlot", !.who = p,
                      !.free = Free({takes[x] : x \in {y \in Slots : st[y] = "live"}}) # {}]
          /\ takes' = [takes EXCEPT ![p] = Nobody]
          /\ due' = [due EXCEPT ![p] = 0]
          /\ Unit(p, TRUE)
          /\ UNCHANGED <<st, owed, addr, mon>>
       ELSE IF st[s] = "ended" THEN
          LET may == IF takes[p] = Nobody THEN owed[s] ELSE due[p] IN
          /\ said' = [Quiet EXCEPT !.act = "GiveUp", !.who = p, !.over = may = 0]
          /\ takes' = [takes EXCEPT ![p] = s]
          /\ due' = [due EXCEPT ![p] = IF may = 0 THEN 0 ELSE may - 1]
          /\ Unit(p, Fault = "goes_on")
          /\ UNCHANGED <<st, owed, addr, mon>>
       ELSE
          /\ Say("Commit", p)
          /\ st' = [st EXCEPT ![s] = "live"]
          /\ takes' = [takes EXCEPT ![p] = Nobody]
          /\ due' = [due EXCEPT ![p] = 0]
          /\ addr' = [addr EXCEPT ![p] = <<s, TRUE>>]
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
    /\ UNCHANGED <<st, owed, takes, addr, due>>

\* It takes the monitor's message.
TakeStep(p) ==
    /\ st[p] = "live" /\ mon[p] = "fired"
    /\ mon' = [mon EXCEPT ![p] = "none"] /\ addr' = [addr EXCEPT ![p] = NoAddr]
    /\ Say("Take", p) /\ Unit(p, TRUE)
    /\ UNCHANGED <<st, owed, takes, due>>

\* A process that is detached: its slot is ended, its address names nobody, and
\* the slot that its pending spawn took is given back if gives.
Detach(p, gives) ==
    /\ st' = [st EXCEPT ![p] = "ended"] /\ owed' = [owed EXCEPT ![p] = Units]
    /\ takes' = [takes EXCEPT ![p] = IF gives THEN Nobody ELSE @]
    /\ due' = [due EXCEPT ![p] = 0]
    /\ addr' = [x \in Slots |-> IF x = p THEN NoAddr
                                ELSE IF addr[x][1] = p THEN <<p, FALSE>>
                                ELSE addr[x]]

EndStep(p) ==
    /\ st[p] = "live" /\ Role[p] \in {"ends", "quits"}
    /\ Detach(p, Fault # "kept_after_end") /\ Say("End", p) /\ Unit(p, TRUE) /\ UNCHANGED mon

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
    /\ UNCHANGED <<takes, addr, due>>

Step(p) == \/ SpawnStep(p) \/ WatchStep(p) \/ TakeStep(p) \/ EndStep(p)
           \/ CleanStep(p)

\* The host halts the app between two turns, in one change; the visits of its
\* slots follow, in slot order, and end each live process.
Halt ==
    /\ Halts /\ ~halted /\ turn = Nobody
    /\ halted' = TRUE /\ hv' = 1 /\ said' = Quiet
    /\ UNCHANGED <<st, owed, takes, addr, mon, cur, turn, left, due>>
Visit ==
    /\ halted /\ hv <= NP /\ turn = Nobody
    /\ hv' = hv + 1
    /\ IF st[hv] = "live" THEN Detach(hv, Fault # "kept_over_halt") /\ Say("End", hv)
       ELSE said' = Quiet /\ UNCHANGED <<st, owed, takes, due, addr>>
    /\ UNCHANGED <<mon, cur, turn, left, halted>>

Init ==
    /\ st = [p \in Slots |-> IF p \in InitLive THEN "live" ELSE "empty"]
    /\ owed = [p \in Slots |-> 0] /\ takes = [p \in Slots |-> Nobody]
    /\ addr = [p \in Slots |-> NoAddr] /\ mon = [p \in Slots |-> "none"]
    /\ cur = NP /\ turn = Nobody /\ left = 0
    /\ halted = FALSE /\ hv = NP + 1
    /\ due = [p \in Slots |-> 0] /\ said = Quiet

Engine == Dispatch \/ Visit \/ (turn # Nobody /\ Step(turn))
Next == Engine \/ Halt

\* The engine goes on while it has something to do.
Spec == Init /\ [][Next]_vars /\ WF_vars(Engine)

----------------------------------------------------------------------------
TypeOK ==
    /\ st \in [Slots -> {"empty", "live", "ended"}] /\ owed \in [Slots -> 0..Units]
    /\ takes \in [Slots -> Class \cup {Nobody}] /\ due \in [Slots -> 0..Units]
    /\ addr \in [Slots -> (Class \cup {Nobody}) \X BOOLEAN]
    /\ mon \in [Slots -> {"none", "waits", "fired"}]
    /\ cur \in Slots /\ turn \in Slots \cup {Nobody} /\ left \in 0..Credit
    /\ halted \in BOOLEAN /\ hv \in 1..(NP + 1)

\* A spawn answers that there is no slot only where every slot of the class
\* holds a live process or is taken by the pending spawn of one.
NoSlotIsTrue == ~(said.act = "NoSlot" /\ said.free)

\* A slot that a pending spawn took holds no live process, and no other spawn
\* took it.
TakenByOne ==
    \A p \in Slots : takes[p] # Nobody =>
        /\ st[takes[p]] # "live"
        /\ \A x \in Slots \ {p} : takes[x] # takes[p]

\* A spawn gives up its turn at most once for each unit that the cleanup of the
\* slot it took owed then, whatever other processes do.
OnceForEachUnit == ~said.over

\* A process of a halted app takes no step, so a spawn that is pending when its
\* app is halted starts nothing.
HaltedStepsNot ==
    ~(halted /\ said.act \in {"Commit", "NoSlot", "GiveUp", "Watch", "Take"})

\* A program that keeps one process, and spawns it again once a monitor has told
\* it of the end, is never without a slot.
KeeperFindsASlot == ~(said.act = "NoSlot" /\ Role[said.who] = "keeps")

\* Every pending spawn is answered, or its process ends.
SpawnAnswered == \A p \in Slots : (takes[p] # Nobody) ~> (takes[p] = Nobody)

\* A watcher that waits for an end learns of it, or ends itself: a process that
\* it watches ends in its first step.
EndLearned == \A p \in Slots : (mon[p] = "waits") ~> (mon[p] # "waits")

\* A halted app comes to rest with every slot empty and none taken, so it can
\* start again as it did first.
HaltedRests == halted ~> (\A p \in Slots : st[p] = "empty" /\ takes[p] = Nobody)

----------------------------------------------------------------------------
\* The scenarios of the configurations.
\* Two processes that the app started spawn into a class of two slots behind
\* them, and one of them may end.
TwoRole == <<"spawns", "quits", "ends", "ends">>
\* A keeper and a class of one slot.
KeeperRole == <<"keeps", "ends">>
\* Two keepers and a class of two slots.
KeepersRole == <<"keeps", "keeps", "ends", "ends">>
\* A class of four slots that spawns itself, with spawners in its second and
\* its fourth: slots 1 and 3, whose processes end at once, stand on both sides
\* of the first spawner.
SelfRole == <<"ends", "quits", "ends", "spawns">>
=============================================================================
