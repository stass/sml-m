# Processes and time

Every function for processes, for the messages between them, for waiting and for lines of text: what each does, and each
answer that it may give. This page is for looking things up. How to build a program of several processes is shown in
[Two things at once](../guide/5-two-things-at-once.md) and in [Waiting for messages](waiting.md).

| Piece | For |
|---|---|
| [A process and its mailbox](#a-process-and-its-mailbox) | Two processes, a question and an answer |
| [Lengths of time and points in time](#lengths-of-time-and-points-in-time) | `Time` |
| [Sending](#sending) | `Process.send`, `Process.self`, and what a message can be |
| [Receiving](#receiving) | `Process.receive`, `receiveBy`, `receiveUntil`, `receiveIn` |
| [Where a message came from](#where-a-message-came-from) | `Process.receiveFrom` and its `origin` |
| [Letting time pass](#letting-time-pass) | `Process.sleep`, `sendAfter`, `sendEvery`, `cancel` |
| [Starting a process](#starting-a-process) | `Process.spawn` |
| [When a process ends](#when-a-process-ends) | `Process.monitor`, and starting it again |
| [Watching a device](#watching-a-device) | `Process.watch` |
| [One answer to one question](#one-answer-to-one-question) | `Reply` |
| [Finding a process by its name](#finding-a-process-by-its-name) | `Service` |
| [Lines of text](#lines-of-text) | `Log` |
| [The figures of a process](#the-figures-of-a-process) | What the project file sets: messages that may wait, timers, memory |
| [What the compiler refuses](#what-the-compiler-refuses) | What to write in its place |

## Try the examples

Each example is a whole program, and behind it stands what it says. To try one, make a project:

```sh
smlm new try
cd try
```

Delete both lines of `try.toml`, put the example into `try.sml`, in the place of all that is there, and type `smlm run`.
Where the page shows a project file in front of a program, put that into `try.toml`. Each line that a program says comes
behind the name of the process that says it. Here it is always `main`, which this page leaves out.

In the rows of the tables `self` is the mailbox of the process, for messages of the type `int`. To try one, put it into
this program, in the place of what stands behind `case`:

```sml
fun main ((), self : int Process.mailbox) =
  case Process.send (Process.self self, 5) of
    Ok () => Log.line "as expected"
  | _ => Log.line "something else"
```

```text
as expected
```

## A process and its mailbox

A **process** is a program of its own inside your program. It shares no values with the others. They send each other
**messages**, and a message is a copy. What is sent to a process waits in its **mailbox** until the process takes it.

A process begins with a function, which gets a pair: what the process is handed, `()` for nothing, and its mailbox. The
type of the mailbox says which messages it takes. A process that needs none is written `fun main () = ...`.

The project file has a `[[process]]` for each. This program has two:

```toml
[[process]]
entry = "main"

[[process]]
entry = "kettle"
```

```sml
(* Answers each question with the number of degrees. *)
fun kettle ((), self : int Process.pid Process.mailbox) : unit =
  let val asker = Process.receive self
  in Process.send (asker, 80); kettle ((), self) end

fun main ((), self : int Process.mailbox) =
  ( Service.send (Services.kettle, Process.self self)
  ; Log.line (Int.toString (Process.receive self) ^ " degrees") )
```

```text
80 degrees
```

The types on this page:

- `int Process.mailbox` is the mailbox of this process, for messages of the type `int`. It cannot be sent, so nobody
  else receives from it.
- `int Process.pid` is the address of a process that takes messages of the type `int`. It can be sent.
- `int Reply.replyTo` is the place for one answer of the type `int`. It can be sent too.
- `Process.token` names a timer, a watch or a monitor of this process, and `Reply.token` a question of it.
- `Process.origin`, `Process.endKind`, `Process.sendError`, `Process.spawnError` and `Reply.replyError` are the types of
  the answers in the tables below.

## Lengths of time and points in time

A `Time.duration` is a length of time, such as two seconds. A `Time.instant` is a point in time. The clock behind it
starts with the board and knows no date.

| You write | It gives | What it does |
|---|---|---|
| `Process.sleep (Time.fromSeconds 2)` | `()` | `fromSeconds` makes a length of time of an `int` |
| `Process.sleep (Time.fromMilliseconds 250)` | `()` | Of thousandths of a second |
| `Process.sleep (Time.fromMicroseconds 50)` | `()` | Of millionths of a second |
| `Time.reached (Time.deadline (Time.fromSeconds 5))` | `false` | `deadline` gives the instant that is so far from now. `reached` tells whether it has come |
| `Time.reached (Time.deadline (Time.fromSeconds 0))` | `true` | This one has |
| `Time.compare (Time.deadline (Time.fromSeconds 1), Time.deadline (Time.fromSeconds 9))` | `LESS` | Which of two instants is earlier. `LESS` is the first one, `GREATER` the second, `EQUAL` neither |

| You write | The program stops, since |
|---|---|
| `Time.fromSeconds ~1` | `a number left the range of its type (Overflow)` |
| `Time.fromMilliseconds ~1` | `a number left the range of its type (Overflow)` |
| `Time.fromMicroseconds ~1` | `a number left the range of its type (Overflow)` |

- The longest is as many seconds as an `int` holds, 68 years.
- There is no function that adds two lengths of time or makes a number of one. Do sums with the `int` first.
- "Now" is when the clock was last read, a little before the call. So a wait until an instant can end early, by as long
  as one turn of a process takes. `Process.sleep` never ends early.

## Sending

| You write | It gives | What it does |
|---|---|---|
| `Process.send (Process.self self, 5)` | `Ok ()` | Puts a copy of the 5 into the mailbox of the process with this address |
| `Process.self self = Process.self self` | `true` | `Process.self` gives the address of the process itself. Two addresses are equal if they name the same process |

A send never waits, and its answer is one of four:

| Answer | What it says |
|---|---|
| `Ok ()` | The message is in the mailbox. Whether the process ever takes it, nobody says |
| `Err Process.Full` | The mailbox has no room now. The message is lost: send it again later |
| `Err Process.Closed` | The process has ended |
| `Err Process.TooLarge` | The message is larger than the project file allows. It never fits |

Here is each of them. How many messages have room is said in [the figures of a process](#the-figures-of-a-process).

```toml
[[process]]
entry = "main"

[[process]]
entry = "short"
```

```sml
fun answer result =
  case result of
    Ok () => "Ok"
  | Err Process.Full => "Full"
  | Err Process.Closed => "Closed"
  | Err Process.TooLarge => "TooLarge"

(* Is busy for a second, takes one message and ends. *)
fun short ((), self : string Process.mailbox) =
  (Process.sleep (Time.fromSeconds 1); Process.receive self; ())

fun long n = String.concat (List.tabulate (n, fn _ => "a"))

fun main () =
  let
    fun say text = Log.line (answer (Service.send (Services.short, text)))
    fun fill () =
      case Service.send (Services.short, "warm") of
        Ok () => fill ()
      | refused => Log.line (answer refused)
  in
    say (long 100);
    say "warm";
    fill ();
    Process.sleep (Time.fromSeconds 2);
    say "warm"
  end
```

```text
TooLarge
Ok
Full
Closed
```

A message can be a number, a text, `true` or `false`, a tuple, a record, an `option`, an address or a `Reply.replyTo`.
It can also be a vector of numbers, but not of texts, and a `datatype` of your own that does not contain itself. It
cannot hold a list, an array, a function, a `ref`, a mailbox, a token or a device.

There is room for nine values of the type `int` side by side in a tuple or a record. A `real` and an `int option` count
as two. If the compiler says that it takes too many slots, make the whole message one constructor of a `datatype`, as in
`datatype message = Weather of real * real * real * real * real`.

## Receiving

Each of these takes the message that came first, whatever it is. Messages of one process come in the order in which it
sent them.

| You write | It gives | What it does |
|---|---|---|
| `(Process.send (Process.self self, 5); Process.receive self)` | `5` | Takes the first message. Waits for one if there is none, for as long as it takes |
| `(Process.send (Process.self self, 5); Process.receiveBy (self, Time.deadline (Time.fromSeconds 1)))` | `SOME 5` | Waits until the instant at the most |
| `Process.receiveBy (self, Time.deadline (Time.fromSeconds 1))` | `NONE` | None came |
| `(Process.send (Process.self self, 5); Process.receiveBy (self, Time.deadline (Time.fromSeconds 0)))` | `SOME 5` | A message that is there is taken even when the time is over |
| `(Process.send (Process.self self, 5); Process.receiveUntil (self, Time.deadline (Time.fromSeconds 1), fn n => SOME (n + 1)))` | `SOME 6` | Hands each message to the function, until that gives a `SOME`, which is the result |
| `(Process.send (Process.self self, 5); Process.receiveUntil (self, Time.deadline (Time.fromSeconds 1), fn n => NONE))` | `NONE` | The function gave no `SOME` before the time was over. The 5 is gone |
| `(Process.send (Process.self self, 5); region r limit 256 in Process.receiveIn (r, self) end)` | `5` | `receive`, with the message kept in the region `r` and gone with it |

- **Make the instant once, before a loop.** With `Time.deadline` inside the loop the time begins again at each message.
- `receiveBy` gives `NONE` when nothing came, not when the time is over. A loop that must end in time asks
  `Time.reached` too, or is written with `receiveUntil`, which looks at the time itself.
- `receiveIn` needs room in the region for the largest message of the type, whichever comes. With less the program
  stops with `RegionLimit`. A program that gets by with `receive` does not need it.

## Where a message came from

| You write | It gives | What it does |
|---|---|---|
| `(Process.send (Process.self self, 5); #message (Process.receiveFrom self))` | `5` | `receive`, and its result is `{message, origin}` |
| `Option.isSome (Process.receiveFromBy (self, Time.deadline (Time.fromSeconds 1)))` | `false` | `receiveBy`. Its result is `SOME {message, origin}` or `NONE` |
| `(Process.send (Process.self self, 5); region r limit 256 in #message (Process.receiveFromIn (r, self)) end)` | `5` | `receiveIn`, with the same result as `receiveFrom` |

The `origin` is one of five:

| Answer | What it says |
|---|---|
| `Process.Peer {app}` | The message is from a process. `app` is the number of its app, a `u16`. Which process it was is not said |
| `Process.Timer {token, missed}` | It is from a timer of this process. `missed` is how many more times the timer was due while this message waited |
| `Process.Reply {token}` | It is the [answer to a question](#one-answer-to-one-question) of this process |
| `Process.Device {token}` | It is from a [device that this process watches](#watching-a-device) |
| `Process.Monitor {ended, token}` | It tells the [end of a process](#when-a-process-ends), and in `ended` how it ended |

`token` is what the function gave that asked for the message. `=` compares two of them.

```sml
fun source (origin : Process.origin) =
  case origin of
    Process.Peer _ => "a process"
  | Process.Timer {missed, ...} => "a timer, and " ^ Int.toString missed ^ " missed"
  | Process.Reply _ => "an answer"
  | Process.Device _ => "a device"
  | Process.Monitor _ => "the end of a process"

fun main ((), self : int Process.mailbox) =
  let
    val timer = Process.sendEvery (self, Time.fromSeconds 1, 7)
    fun next () = Log.line (source (#origin (Process.receiveFrom self)))
  in
    Process.send (Process.self self, 5);
    next ();
    next ();
    Process.sleep (Time.fromMilliseconds 3500);
    next ();
    Process.cancel timer
  end
```

```text
a process
a timer, and 0 missed
a timer, and 2 missed
```

## Letting time pass

| You write | It gives | What it does |
|---|---|---|
| `Process.sleep (Time.fromSeconds 1)` | `()` | Waits a second. The other processes go on, and messages stay in the mailbox |
| `(Process.sendAfter (self, Time.fromSeconds 1, 7); Process.receive self)` | `7` | Sends the process itself a 7, once, when the time has passed |
| `(Process.sendEvery (self, Time.fromSeconds 1, 7); Process.receive self; Process.receive self)` | `7` | Again and again, each a second after the last |
| `let val timer = Process.sendAfter (self, Time.fromSeconds 1, 7) in Process.sleep (Time.fromSeconds 2); Process.cancel timer; Process.receiveBy (self, Time.deadline (Time.fromSeconds 0)) end` | `NONE` | `cancel` ends it. Nothing of it comes any more, not even a message that waits already |
| `let val timer = Process.sendAfter (self, Time.fromSeconds 1, 7) in Process.receive self; Process.cancel timer end` | `()` | To cancel what is over does nothing |

- `sleep` never ends early. It ends a little late when the board has other work.
- For an exact rhythm take `sendEvery`. Between two `sleep`s the time of the work is added.
- If the process is late, one message of `sendEvery` waits, not one for each time.
- `sendAfter` and `sendEvery` give a `Process.token`. Each timer takes one of the process's
  [registrations](#the-figures-of-a-process), that of `sendAfter` until its message is taken and that of `sendEvery`
  until `cancel`. Without a free one the program stops:

| You write | The program stops, since |
|---|---|
| `List.app (fn n => ignore (Process.sendAfter (self, Time.fromSeconds n, n))) [1, 2, 3, 4, 5]` | `it passed one of its limits (Quota)` |

It stops there too if the message is larger than the project file allows.

## Starting a process

The processes of the project file start with the program. `Process.spawn (f, x)` starts one more, at the function `f`,
which gets the pair of a copy of `x` and its mailbox. The project file says `start = 0` for it, and in `slots` how many
of them there may be at one time.

```toml
[[process]]
entry = "main"

[[process]]
entry = "spark"
start = 0
slots = 2
```

```sml
fun spark (seconds, self : unit Process.mailbox) = Process.sleep (Time.fromSeconds seconds)

fun start seconds =
  case Process.spawn (spark, seconds) of
    Ok _ => Log.line "it burns"
  | Err Process.NoSlot => Log.line "no slot is free"
  | Err Process.ArgTooLarge => Log.line "too much to hand over"

fun main () =
  ( start 1
  ; start 5
  ; start 1
  ; Process.sleep (Time.fromSeconds 2)
  ; start 1 )
```

```text
it burns
it burns
no slot is free
it burns
```

| Answer | What it says |
|---|---|
| `Ok pid` | It has started, and `pid` is its address |
| `Err Process.NoSlot` | As many as `slots` says are there already. When one ends, its slot is free again |
| `Err Process.ArgTooLarge` | `x` is larger than a message may be |

- `f` is the plain name of a function of the program, one that the project file lists.
- `x` is whatever a message can be, so the new process cannot be handed a device.
- The two go on without each other. If one ends, the other is not told, unless it asks.

## When a process ends

A process ends when its function is done, or when [something stops it](the-language.md#what-stops-a-program). The others
go on. `Process.monitor (pid, self, message)` asks to be told: when the process at that address has ended, the message
comes into the own mailbox, once. The `ended` of its origin says how it ended.

```toml
[[process]]
entry = "main"

[[process]]
entry = "share"
start = 0
slots = 1
```

```sml
fun share (n, self : unit Process.mailbox) =
  if 100 div n > 1 then Process.sleep (Time.fromSeconds 1) else ()

fun how ended =
  case ended of
    Process.Returned => "it was done"
  | Process.DivideByZero => "it divided by zero"
  | Process.AlreadyEnded => "it had ended before"
  | _ => "something else stopped it"

fun main ((), self : int Process.mailbox) =
  let
    fun told () =
      case Process.receiveFrom self of
        {message, origin = Process.Monitor {ended, ...}} =>
          Log.line (Int.toString message ^ ": " ^ how ended)
      | _ => told ()

    fun try n =
      case Process.spawn (share, n) of
        Ok pid => (Process.monitor (pid, self, n); told (); Process.monitor (pid, self, n); told ())
      | Err _ => Log.line "it did not start"
  in
    try 5;
    try 0
  end
```

```text
5: it was done
5: it had ended before
0: it divided by zero
0: it had ended before
```

`smlm run` also says which process was stopped, and why.

The `ended` is one of these:

| Answer | What it says |
|---|---|
| `Process.Returned` | The function of the process was done |
| `Process.AlreadyEnded` | It had ended before the call of `monitor`. How is not known |
| `Process.Overflow` | A number left the range of its type |
| `Process.DivideByZero` | It divided by zero |
| `Process.Bounds` | It went past the end of something |
| `Process.HeapLimit` | It ran out of memory |
| `Process.StackLimit` | It ran out of stack |
| `Process.RegionLimit` | A region was full |
| `Process.ObjectTooLarge` | It made a value that is too large |
| `Process.LoanExpired` | It used a buffer after its loan ended |
| `Process.Quota` | It passed one of its limits, such as its registrations |
| `Process.Unreachable` | It came to a place that it calls unreachable |
| `Process.BadMessage` | A message was not of its type |

A monitor takes a registration until its message is taken. `monitor` gives a `Process.token`, with which
`Process.cancel` ends it. A process that asks about itself is told nothing. What the ended process sent before can still
wait behind the message.

A process that starts with the program can be started again when it ends. The project file says so with
`on_fault = "restart"` for a process that was stopped, and with `on_exit = "restart"` for one that was done. It begins
again at its function, with an empty mailbox:

```toml
[[process]]
entry = "main"

[[process]]
entry = "share"
on_fault = "restart"
restart_limit = 3
restart_window_ms = 60000
```

```sml
fun share ((), self : (int * int Process.pid) Process.mailbox) : unit =
  let val (n, asker) = Process.receive self
  in Process.send (asker, 100 div n); share ((), self) end

fun main ((), self : int Process.mailbox) =
  let
    fun ask n =
      ( Service.send (Services.share, (n, Process.self self))
      ; case Process.receiveBy (self, Time.deadline (Time.fromSeconds 1)) of
          SOME part => Log.line (Int.toString part)
        | NONE => Log.line "no answer" )
  in
    ask 5;
    ask 0;
    ask 4
  end
```

```text
20
no answer
25
```

## Watching a device

`Process.watch (device, self, message)` has the message come once at the start, and then whenever the device is worth
another look. It gives a `Process.token`, takes a registration, and `Process.cancel` ends it. A second watch of the same
device takes the place of the first.

```toml
[devices]
button = { at = "GP14", pull = "up" }
```

```sml
fun main ({button : Pin.input}, self : int Process.mailbox) =
  ( Process.watch (button, self, 7)
  ; case Process.receiveFrom self of
      {message, origin = Process.Device _} => Log.line ("look at button " ^ Int.toString message)
    | _ => Log.line "something else" )
```

```text
look at button 7
```

[When a device has something to say](watching.md) shows when a program needs that.

## One answer to one question

`Reply` keeps a place for one answer, so that a late or a second one does not come as something else.
[A question and its answer](waiting.md#a-question-and-its-answer) shows it with two processes. Here one process
does both, to show what each function gives:

```sml
fun sent result =
  case result of
    Ok () => "the answer is there"
  | Err Reply.Closed => "nobody waits for it"
  | Err Reply.TooLarge => "it is too large"

fun got result =
  case result of
    SOME n => "got " ^ Int.toString n
  | NONE => "no answer"

fun main ((), self : int Process.mailbox) =
  let
    fun soon () = Time.deadline (Time.fromSeconds 1)

    val {replyTo, token} = Reply.expect self
    val () = Log.line (sent (Reply.send (replyTo, 21)))
    val () = Log.line (sent (Reply.send (replyTo, 22)))
    val () = Log.line (got (Reply.receiveBy (self, token, soon ())))

    val {replyTo, token} = Reply.expect self
    val () = Log.line (got (Reply.receiveBy (self, token, soon ())))
    val () = Log.line (sent (Reply.send (replyTo, 23)))

    val {replyTo, token} = Reply.expect self
    val () = Reply.cancel token
  in
    Log.line (sent (Reply.send (replyTo, 24)))
  end
```

```text
the answer is there
nobody waits for it
got 21
no answer
nobody waits for it
nobody waits for it
```

- `Reply.expect self` opens the place. It gives `{replyTo, token}`: `replyTo` goes to the other process with the
  question, and `token` stays here. It takes a registration until the answer is taken or the place is closed, and stops
  the program with `Quota` where none is free.
- `Reply.send (replyTo, message)` answers, with a message of the type that the asking process
  receives. It gives one of the three of `sent` above. It never gives `Full`, since the
  answer has its room.
- `Reply.receiveBy (self, token, instant)` is `Process.receiveBy`, but its `NONE` closes the place too.
- `Reply.receiveFromBy (self, token, instant)` is the same with the origin, `SOME {message, origin}` or `NONE`.
- `Reply.cancel token` closes the place and gives `()`. An answer that waits already is dropped.

Both ways to receive take the first message of the mailbox, which need not be the answer. If the process gets other
messages too, deal with that one and wait again, with the same `token` and the same instant.

## Finding a process by its name

`Services` has a name for each process of the project file that there is one of, such as `Services.kettle`. It is the
word behind `entry`, or behind [`name`](#the-figures-of-a-process) where there is one. The name
stays when the process is started again. A program without a `[[process]]` has `Services.main`.

| You write | It gives | What it does |
|---|---|---|
| `Service.send (Services.main, 5)` | `Ok ()` | `Process.send` to the process with this name, with the same four answers |
| `valOf (Service.whereis Services.main) = Process.self self` | `true` | `whereis` gives `SOME` of the address of the process |

`Service.whereis` gives `NONE` when the process has ended, until it is started again. To send, take the name and not the
address. The address is that of the one process, and gives `Closed` once that has ended.

A process that `Process.spawn` starts has no such name. `spawn` gives its address.

A name reaches the processes of your own program. It cannot reach those of another program on the same board.

## Lines of text

`Log` has one function. `Log.line text` says one line, for whoever works on the program, and `smlm run` shows it. It
takes a text and nothing else, and it gives `()`.

```sml
fun main () =
  ( Log.line "warm"
  ; Log.line (Int.toString 21 ^ " degrees") )
```

```text
warm
21 degrees
```

It never waits and never fails. A line shows 100 bytes at the most, and one that finds no room is left out and counted.
[Saying a line of text](log.md) has the rest.

## The figures of a process

What a process has room for stands in the project file, in its `[[process]]`. You need to write none of it. These lines
hold by themselves:

| The line that holds when you write none | What it sets |
|---|---|
| `entry = "main"` | The function with which it begins |
| `name = "main"` | Its name in `Services` and in front of its lines. When you write none, it is the last word of `entry`. Two processes that begin with the same function need two names |
| `start = 1` | How many of it start with the program. 0 is for one that `Process.spawn` starts |
| `slots = 1` | How many of it there may be at one time. With `start = 0` you must write it, and otherwise it is what `start` says |
| `mailbox_bytes = 512` | The room for messages that wait. The compiler makes it larger where one message needs more, and leaves it out where the program never uses the mailbox |
| `registrations = 4` | How many timers, monitors and open questions the process may have at one time. It is 0 in a program that uses none of these, and one more for each device that the process watches |
| `scratch_bytes = 1024` | The memory for its regions |
| `memory = "normal"` | Which memory it lies in. `"fast"` is for boards that have a fast part, and is as `"normal"` on the others |
| `on_fault = "stop"` | What happens when something stops it: `"stop"`, `"restart"`, or `"restart-app"` to start all processes again |
| `on_exit = "stop"` | What happens when it is done: `"stop"` or `"restart"` |

The rest has no fixed value:

- `stack_bytes` is the memory for functions that wait for others to be done. Without it, it is what the program needs.
  Where the compiler cannot tell, since a function calls itself and has something left to do afterwards, it is 4096 or
  more.
- `heap_space_bytes` is the memory for the values of the process. Without it, each process gets an equal share of what
  the other figures leave of 90112 bytes, and at least 8192. A board with little memory gives less of it.
- `restart_limit` and `restart_window_ms` say how often the process may be started again, 1 to 16 times, and within how
  many thousandths of a second of its own running time. Write both where it is started again. Before each start there is
  a wait, a thousandth of a second at first and twice as long each further time, and until then a send to it gives
  `Closed`. If it ends once more than that, the whole program stops.
- The numbers of a `[[process]]` that end in `_bytes` must be multiples of 4.
- `smlmc build --listing try.txt try.toml try.sml try.img` writes the file `try.txt`, which begins with all these lines
  as they hold for your program.

A message may have 64 bytes. For larger ones write this, with at most 256:

```toml
[app]
max_message_bytes = 128
```

```sml
fun long n = String.concat (List.tabulate (n, fn _ => "a"))

fun main ((), self : string Process.mailbox) =
  let
    fun try n =
      case Process.send (Process.self self, long n) of
        Ok () => Log.line (Int.toString n ^ " has room")
      | Err _ => Log.line (Int.toString n ^ " has none")
  in
    try 60;
    try 124;
    try 125
  end
```

```text
60 has room
124 has room
125 has none
```

A text takes 4 bytes more than it has, so the longest is one of 60 bytes when you write nothing.

How many messages can wait depends on their size: one with an `int` takes 16 bytes of the mailbox. This mailbox has room
for four:

```toml
[[process]]
mailbox_bytes = 64
```

```sml
fun fill (self : int Process.mailbox, n) =
  case Process.send (Process.self self, n) of
    Ok () => fill (self, n + 1)
  | Err _ => n

fun main ((), self) = Log.line (Int.toString (fill (self, 0)))
```

```text
4
```

A mailbox of 512 bytes has room for 32. Each of its `registrations` takes 4 bytes of it, used or not, so with four of
them it is 31.

## What the compiler refuses

| You wrote | The compiler says | Write |
|---|---|---|
| `Process.sleep 5` | `` `Time.fromMicroseconds`, `Time.fromMilliseconds` or `Time.fromSeconds` makes a Time.duration of an int `` | `Process.sleep (Time.fromSeconds 5)` |
| `Process.sleep (Time.fromSeconds 0.5)` | `` an int is a whole number, written without a point `` | `Process.sleep (Time.fromMilliseconds 500)` |
| `Process.receiveBy (self, Time.fromSeconds 1)` | `` `Time.deadline` makes a Time.instant of a Time.duration `` | `Process.receiveBy (self, Time.deadline (Time.fromSeconds 1))` |
| `Time.now ()` | `` `Time.now` is not offered, since SML's reads the calendar and `Time` counts on the engine's clock `` | `Time.deadline (Time.fromSeconds 0)` |
| `Process.send (self, 5)` | `` the first value is an int mailbox, where a 'a pid belongs `` | `Process.send (Process.self self, 5)` |
| `Process.sendAfter (Process.self self, Time.fromSeconds 1, 5)` | `` the first value is an int pid, where a 'a mailbox belongs `` | `Process.sendAfter (self, Time.fromSeconds 1, 5)` |
| `Process.send (Process.self self, "warm")` | `` the second value is a string, where an int belongs `` | `Process.send (Process.self self, 5)` |
| `Reply.send (Process.self self, 5)` | `` the first value is an int pid, where a 'a replyTo belongs `` | `Reply.send (#replyTo (Reply.expect self), 5)` |
| `Process.cancel (#token (Reply.expect self))` | `` expected token, found Reply.token `` | `Reply.cancel (#token (Reply.expect self))` |
| `fun main ((), self : int list Process.mailbox) = ignore (Process.receive self)` | `` a value of type int list cannot be a message: it holds a value of the recursive datatype list `` | `fun main ((), self : int vector Process.mailbox) = ignore (Process.receive self)` |
| `fun main ((), self : string vector Process.mailbox) = ignore (Process.receive self)` | `` it holds a vector whose element is an object `` | `fun main ((), self : string Process.mailbox) = ignore (Process.receive self)` |
| `fun main ((), self : (real * real * real * real * real) Process.mailbox) = ignore (Process.receive self)` | `` it takes 10 slots and a message at most 9; a datatype that wraps it takes one `` | `fun main ((), self : real vector Process.mailbox) = ignore (Process.receive self)` |
| `fun main ((), self : int ref Process.mailbox) = ignore (Process.receive self)` | `` a value of type int ref cannot be a message: it holds a ref; send what the ref holds `` | `fun main ((), self : int Process.mailbox) = ignore (Process.receive self)` |
| `fun main () = ignore (Service.send (Services.main, 5))` | `` its entry main takes no mailbox `` | `fun main ((), self : int Process.mailbox) = ignore (Service.send (Services.main, 5))` |
| `Service.send (Services.lamp, 5)` | `` `Services` has no `lamp`; it has `main` `` | `Service.send (Services.main, 5)` |
| `Process.spawn (fn n => n, 5)` | `` whose first part is the plain name of the function that the new process starts at `` | `Service.send (Services.main, 5)` |
| `Log.line 5` | `` `Int.toString` makes a string of an int `` | `Log.line (Int.toString 5)` |

A function that the project file does not list cannot be started. The compiler says what to add:

```sml
fun spark (seconds, self : unit Process.mailbox) = Process.sleep (Time.fromSeconds seconds)

fun main () = ignore (Process.spawn (spark, 5))
```

```text
smlmc build: try.sml:3:38: spark is not a process that this program can start.  Add it to try.toml:
  [[process]]
  entry = "main"

  [[process]]
  entry = "spark"
  start = 0
  slots = 8
```

`slots` is a guess. Write how many you need.

## Know more

- Programs of several processes, piece by piece: [Waiting for messages](waiting.md).
- When a device is worth another look: [When a device has something to say](watching.md).
- What stops a program: [The language, piece by piece](the-language.md#what-stops-a-program).
