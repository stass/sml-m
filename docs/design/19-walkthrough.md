# 19 Walkthrough · receive to report

The parser process of the sensor app keeps one piece of state, a drop counter. The driver owns the bytes it receives and announces them with a message. `Stream.take` lends the bytes received and not yet used to a non-retaining callback, which returns how many it used. The callback parses one frame in place and sends a three-field summary along a route to the reporting app.

```sml
datatype msg    = Arrived | Stop
datatype report = Summary of {flags : u8, t : i16, peak : u32}

(* val Process.watch : 'k Process.device * 'm Process.mailbox * local 'm
                       -> Process.token
   val Stream.take   : Stream.reader * local (local bytes -> int)
                       -> (int, Stream.Take.error) result *)

(* The bytes used: a frame, one byte of noise, or none of a frame that
   is incomplete and can still fit. *)
@noheap @nosuspend
fun consume (input, out, room, drops) =
  parse input with
    <<0xA7:u8, 1:u3, flags:u5, n:u16be, t:i16le,
      data:bytes(n max 512)>> of
    Done bits =>
      region r limit 128 in
        let
          val bins = Array.newIn (r, 16, 0w0 : u32)
          val _ = Histogram.fill (bins, data)
          val peak = Histogram.maximum bins
          val _ =
            case Service.send (out, Summary {flags = flags, t = t, peak = peak}) of
              Ok () => ()
            | Err _ => Counter.record drops 0w1
        in bits div 8 end
      end
  | Need k => if (k + 7) div 8 <= room - Bytes.length input then 0 else 1
  | Bad (_, _) => 1

@noheap
fun loop (self, rx, out, room, drops) =
  case Process.receive self of
    Stop => ()
  | Arrived =>
      ( region r limit 192 in
          ignore (Stream.take (rx,
            (fn input => consume (input, out, room, drops)) at r))
        end
      ; loop (self, rx, out, room, drops) )

fun main ({rx : Stream.reader}, self) =
  ( Process.watch (rx, self, Arrived)
  ; loop (self, rx, Routes.samples, Stream.room rx, Counter.create ()) )
```

The types carry the protocol. The process is handed its reader in the record its entry takes (section 13). The callback parameter of `Stream.take` is `local`, so the closure may live in a region, and the bytes it receives are `local`, so they cannot be kept. `msg` is an enum, `report` is a flat sum, and `send` and `take` return flat sums, so none of them allocates. The outer limit of 192 bytes covers the closure and the nested 128-byte region of `consume`, because a nested region is bounded by its parent's ceiling. `Stream.take` is a scoped call (section 13): the VM runs the callback itself, inside the region that the scope opens. `Need` is held to the transport's bound, which `Stream.room` gives (section 7, "Fragmented input"): a frame that is incomplete and still fits uses nothing and is lent again with the bytes that follow. One message handles one frame in one operation, because the count the callback returns is the take's commit, and the watch owes another attempt whenever a take took input and more remains (section 13).

**Resource trace.** The process waits in `receive` with no region open and no scope. A frame arrives. The driver publishes its bytes, sets its ready flag and wakes the host loop; at its next observation the engine clears the flag and owes the delivery, and a service tranche, in a service turn within the service allowance (section 11), makes `Arrived` pending. The process becomes ready and receives the message into a slot. It opens a region and places the closure in it. `Stream.take` opens the scope's own region above that, with the descriptor in it, and calls the closure. The callback parses the frame in place, opens a third region, reserves 68 bytes for the histogram and increments 16 bins. If the process is paused, the loop index and region marks stay with it and other processes run. On resume it encodes the 7-byte summary into the reporter's mailbox in one step and leaves the histogram region. The closing instruction hands the driver the count used and leaves the scope's region. Then the outer region is left. A full mailbox counts a drop, and the frame is used all the same, so the driver's room is not held for it. `loop` calls itself outside any region, so the call is a proper tail call and the frame stack does not grow. In steady state this path allocates zero collected bytes per frame. `@noheap` makes that a build-time fact, and the high-water marks confirm it at run time.

## A light on any pin

Someone connects an LED to the pin marked D7 of a board that runs its ready-made firmware. The program names a kind, and the `[devices]` table of the app's project file names the pin (section 13, "Choosing a device"):

```sml
fun blink led =
  (Pin.set (led, true);
   Process.sleep (Time.fromMilliseconds 250);
   Pin.set (led, false);
   Process.sleep (Time.fromMilliseconds 250);
   blink led)

fun main ({led : Pin.output}, _) = blink led
```

```toml
[devices]
led = "D7"
```

```
$ smlm new blink
Made blink/blink.sml, the program, and blink/blink.toml, which names the LED's pin.
To put it on your board: cd blink && smlm run
$ cd blink
$ smlm run
Built blink, 972 bytes.
Found: KB2040 running SMLMicro 0.1.
Running. led is D7. It starts by itself whenever the board has power.
Ctrl-C ends this command and leaves the program running.
^C
The program runs on. To stop it: smlm stop
$ smlm run                           # with Log.line "on" as the first step of blink
Running. led is D7.
main: on
main: on
^C
$ smlm run                           # with led = "D77"
blink.toml:2: led = "D77": this board has no output pin D77. It has: D0 D1 D2 D3 D4 D5 D6 D7 D8 D9 D10 SDA SCL SCK MOSI MISO A0 A1 A2 A3 TX RX 2 3 4 5 6 7 8 9 10 CLK MO MI
The board runs no program until this is put right.
$ smlm run                           # with a division by zero in line 6
Running. led is D7.
blink.sml:6: the process main stopped: it divided by zero (DivideByZero).
The program stopped. The board is ready: fix the program and run it again.
$ smlm run                           # with List.nth (shades, 9) in line 5, of four
Running. led is D7.
blink.sml:5: the process main stopped: it went past the end of something (Bounds), in nth, basis/list.sml:181, reached from blink.
The program stopped. The board is ready: fix the program and run it again.
$ smlm run                           # with a list that grows at every tick
Running. led is D7.
blink.sml:6: the process main stopped: it ran out of memory (HeapLimit).
It had 86 KB for its data, the usual size for 1 process. To try more, if the board has room, add to blink.toml:
    [[process]]
    heap_space_bytes = 176960
The program stopped. The board is ready: fix the program and run it again.
$ smlm stop
Stopped. The board has no program and starts none at power on.
```

On a board that has less room than the program's data would take, the same program runs with what the board gives, and `smlm` says so (section 12, "What a board gives a shared heap"). Here on a BBC micro:bit V2 with its radio, with an example of a figure; the board has no more to give, so the fault's line names no size to try:

```
$ smlm run
Running. led is P0.
Your program usually gets 86 KB for its data, and this board has 68 KB for it. If it ever needs more, it stops: then make it keep less at once.
$ smlm run                           # with a list that grows at every tick
Running. led is P0.
Your program usually gets 86 KB for its data, and this board has 68 KB for it. If it ever needs more, it stops: then make it keep less at once.
blink.sml:6: the process main stopped: it ran out of memory (HeapLimit).
It needed more than the 68 KB that this board could give its data. Make it keep less at once, for example a shorter list.
The program stopped. The board is ready: fix the program and run it again.
```

A program that does not fit even so, here one with a stack stated for it, is refused:

```
$ smlm run
This program does not fit on this board, even with only 8 KB for its data. A smaller stack_bytes on line 5 of blink.toml may help.
The board runs no program until this is put right.
```

Of a program that uses the radio it also says under which name a phone finds the board, about a second after the program has started; here of a lamp whose color a phone sets, on the nRF52840 Dongle, whose own LED is three waves:

```
Running. blue is LD2B, green is LD2G, red is LD2R. It starts by itself whenever the board has power.
Ctrl-C ends this command and leaves the program running.
A phone finds the board as "Color lamp".
```

or, in the last line's place, after some seconds of waiting:

```
A phone is connected to the board, whose name is "Color lamp".
The board's radio did not start, so no phone finds the board. The board gives no reason. Unplug it, plug it in and run this again.
The board's radio started, but the board does not advertise, so no phone finds it. Unplug it, plug it in and run this again.
The board has not said what became of its radio.
```

and, last, of a program that has come to its end:

```
A phone still finds the board as "Color lamp", and what it writes reaches no program.
The radio has not yet taken the last change of what the board advertises.
```

What `smlm run` says when it cannot do that:

```
No board found. Plug one in with a cable that carries data. If it does not run SMLMicro yet, hold BOOTSEL while you plug it in.
This board does not run SMLMicro yet. Hold BOOTSEL, plug it in, and drag the file for your board, such as smlmicro-0.1-kb2040.uf2, onto the drive that appears.
The board is in its loader and holds no SMLMicro. Drag the file for your board, such as smlmicro-0.1-kb2040.uf2, onto its drive, RPI-RP2. A file for a board of another chip than the RP2040 does nothing there.
The board did not go into its loader. Hold BOOTSEL, plug it in, and run this again.
The write did not finish. What the board holds is not known until it reports: run this again.
blink.toml:2: led = "D7": lamp has D7 already, on line 3. Give each its own.
blink.toml:9: heap_space_bytes = 300000: the program needs more memory than this board has, and this is its largest size.
The board was unplugged. The program starts again when the board has power.
There is no project file, a file NAME.toml, in this directory. Run smlm run where the project is.
There are 2 project files in this directory: blink.toml lamp.toml. Keep one project in a directory.
blink.toml needs its program, blink.sml, beside it, and there is none.
The board has no program. Run it again.
The program on the board is damaged. Run it again.
The board runs SMLMicro 0.1 and this smlm builds for 0.2. Drag the file for your board, such as smlmicro-0.2-kb2040.uf2, onto the board, or use smlm 0.1.
The board went back to its loader instead of starting. If no button was held, SMLMicro itself failed: please report it.
picotool is missing. Get it with: brew install picotool
```

With several boards on the desk, `smlm run` and `smlm stop` ask which one is meant (section 28, "Which board"):

```
$ smlm run
3 boards found:
  1. /dev/cu.usbmodem1101: KB2040 running SMLMicro 0.1
  2. /dev/cu.usbmodem0010: nRF54L15-PDK running SMLMicro 0.1
  3. USB place 20-2.3: RP2040 in its loader
Which one? Type its number, or only Return to change none: 1
Found: KB2040 running SMLMicro 0.1.
$ smlm stop --board nrf
Found: nRF54L15-PDK running SMLMicro 0.1.
Stopped. The board has no program and starts none at power on.
$ smlm run < /dev/null
3 boards found:
  /dev/cu.usbmodem1101: KB2040 running SMLMicro 0.1
  /dev/cu.usbmodem0010: nRF54L15-PDK running SMLMicro 0.1
  USB place 20-2.3: RP2040 in its loader
Name the one you mean: --board and a part of its name, its port or its USB place. Nothing was written.
$ smlm run --board pico
No board fits "pico". These are attached:
  /dev/cu.usbmodem1101: KB2040 running SMLMicro 0.1
  /dev/cu.usbmodem0010: nRF54L15-PDK running SMLMicro 0.1
  USB place 20-2.3: RP2040 in its loader
Nothing was written.
```

A board that is loaded over its serial port, as the nRF54L15's is, needs no `picotool`; about its port `smlm run` says:

```
No board found.
The serial port /dev/cu.usbmodem1 is there, and nothing on it says SMLMicro.
Unplug the board, plug it in and run this again. If a serial terminal is open, close it first. A new board needs SMLMicro installed before its first program.
```

or, of the port, that it `is in use by another program, such as a serial terminal. Close that program and run this again.`, and later

```
The board does not answer. Unplug it, plug it in and run this again. If that does not help, install SMLMicro on it again. Nothing was written.
The connection to the board was lost. Check the cable, plug the board in and run this again. What the board holds is not known until it reports: run this again.
```

`smlm run` builds the app, writes it into the board's app slot through the board's USB connector and restarts the board, which then starts the program at every power on; moving the LED to D9 is one edited line and the same command. The firmware judges the pin's name at each start and reports the refusal in numbers, and `smlm` words it from the project file and the names the board gave. A fault is reported the same way, as a code offset that `smlm` turns into a file and a line from the image it built. The project file is those two lines: every size of the app is written by the build, and a size that runs out is reported with the key that states it (section 12, "Manifest"). The lines are examples; the slot, the firmware and what each command does are section 28's.

## Processes that a program starts

Three programs for section 12's spawned classes, each with its project file: a worker for each request, a process for each thing that comes and goes, and a worker that its spawner starts again.

### A drop of light for each press

A strip of thirty color LEDs and a button on a KB2040. Each press sends a drop of light down the strip, and a second press sends a second drop while the first is still on its way. Every drop is a process of its own that knows one thing, where it is. The strip belongs to `main`, which keeps the picture, so a drop asks `main` to paint.

```sml
(* Each press of the button sends a drop of light down a strip of 30 color LEDs.
   Every drop is a process of its own, so several run down together. *)

datatype message = Changed | Rested | Tick | Paint of {index : int, color : u32}

(* One drop: light an LED, wait, put it out, and on to the next, to the end. *)
fun fall (strip, color, index) =
  if index = 30 then ()
  else
    (Process.send (strip, Paint {index = index, color = color});
     Process.sleep (Time.fromMilliseconds 40);
     Process.send (strip, Paint {index = index, color = Color.rgb (0, 0, 0)});
     fall (strip, color, index + 1))

fun drop ({strip, color}, _) = fall (strip, color, 0)

(* Red, green, blue, and red again. *)
fun shade n =
  case n mod 3 of
    0 => Color.rgb (60, 0, 0)
  | 1 => Color.rgb (0, 60, 0)
  | _ => Color.rgb (0, 0, 60)

(* Hands the whole picture to the strip. *)
fun draw (leds, picture, index) =
  if index = 30 then ignore (ColorLed.show leds)
  else
    case ColorLed.set (leds, index, Array.sub (picture, index)) of
      Ok () => draw (leds, picture, index + 1)
    | Err _ => ()    (* the last picture is still on the wire: this one is skipped *)

(* Keeps the picture that the drops paint, shows it at each tick, and starts a
   drop at each press.  A button bounces, so a change only starts a timer, and
   the pin is read when it rests. *)
fun run (button, leds, picture, inbox, down, presses) =
  case Process.receive inbox of
    Paint {index, color} =>
      (Array.update (picture, index, color);
       run (button, leds, picture, inbox, down, presses))
  | Tick =>
      (draw (leds, picture, 0);
       run (button, leds, picture, inbox, down, presses))
  | Changed =>
      (Process.sendAfter (inbox, Time.fromMilliseconds 20, Rested);
       run (button, leds, picture, inbox, down, presses))
  | Rested =>
      let
        val down_now = not (Pin.read button)
      in
        if down_now andalso not down then
          (* Eight drops fit at a time.  A press beyond that starts none. *)
          (Process.spawn (drop, {strip = Process.self inbox, color = shade presses});
           run (button, leds, picture, inbox, down_now, presses + 1))
        else run (button, leds, picture, inbox, down_now, presses)
      end

fun main ({button : Pin.input, leds : ColorLed.strip}, inbox) =
  (Process.watch (button, inbox, Changed);
   Process.sendEvery (inbox, Time.fromMilliseconds 20, Tick);
   run (button, leds, Array.array (30, Color.rgb (0, 0, 0)), inbox, false, 0))
```


```toml
[devices]
button = { at = "BOOT", pull = "up" }
leds = { at = "D7", pixels = 30 }

[[process]]
entry = "main"

[[process]]
entry = "drop"
start = 0   # none when the board starts: the program starts them
slots = 8   # at most eight at a time
```

`drop` is the function above, and the project file lists it with `start = 0`, so `main` may start processes at it; without the second table the build refuses the `spawn` and says what to add. What a `spawn` of `drop` hands over is read off the function: a record of an address and a color. The argument tells a drop whom to ask and in which color. `spawn`'s answer is dropped here, as the answers of `send` are: a ninth press while eight drops run gets `Err Process.NoSlot` and starts nothing, and a `Paint` that finds `main`'s mailbox full is one LED that stays as it was. `main` alone touches the strip, and it draws at a tick, so a strip that is busy costs a frame and no paint (section 13). A drop that has reached the end returns, and its place can be taken by the next press at once. The picture is as good as its messages: a `Paint` that was refused is not sent again, so under a load that fills the mailbox an LED can stay lit, and two drops on one LED put each other out. The nine processes share the memory that an app has when its file states none (section 12, "The shared heap").

### A process for each thing that is here

Things join, send values and leave, each under a number. While a thing is here it has a process of its own, which adds up what the thing sends. `main` keeps the list of who is here, and a monitor on each process takes a thing off the list when its process has ended, whether it was told to stop or its total ran over. A process named `things` plays the things, as a radio or a serial line would bring them.

```sml
(* Things come and go.  While one is here, a process of its own adds up
   what it sends. *)

datatype event = Joined of int | Value of int * int | Left of int | Gone of int
datatype order = Add of int | Stop

fun count (total, inbox) =
  case Process.receive inbox of
    Add n => count (total + n, inbox)
  | Stop => ()

fun session ((), inbox) = count (0, inbox)

fun find (thing : int, []) = NONE
  | find (thing, (number, pid) :: rest) =
      if number = thing then SOME pid else find (thing, rest)

fun without (thing : int, here) =
  List.filter (fn (number, _) => number <> thing) here

fun tell (thing, here, order) =
  case find (thing, here) of
    SOME pid => ignore (Process.send (pid, order))
  | NONE => ()

(* Four fit, and a thing is on the list once. *)
fun room (thing, here) =
  case find (thing, here) of
    SOME _ => false
  | NONE => List.length here < 4

fun hub (here, inbox) =
  case Process.receive inbox of
    Joined thing =>
      if room (thing, here) then
        (case Process.spawn (session, ()) of
           Ok pid =>
             (Process.monitor (pid, inbox, Gone thing);
              hub ((thing, pid) :: here, inbox))
         | Err _ => hub (here, inbox))
      else hub (here, inbox)
  | Value (thing, n) => (tell (thing, here, Add n); hub (here, inbox))
  | Left thing => (tell (thing, here, Stop); hub (here, inbox))
  | Gone thing => hub (without (thing, here), inbox)

fun main ((), inbox) = hub ([], inbox)

fun things ((), _) =
  (Service.send (Services.main, Joined 1);
   Service.send (Services.main, Value (1, 5));
   Service.send (Services.main, Joined 2);
   Service.send (Services.main, Value (2, 7));
   Service.send (Services.main, Left 1);
   ignore (Service.send (Services.main, Value (2, 1))))
```


```toml
[[process]]
entry = "main"

[[process]]
entry = "things"

[[process]]
entry = "session"
start = 0
slots = 4
```

`Gone thing` is a message of `main`'s own type that `main` wrote when it began to watch: it says which thing, and it arrives once, when that thing's process has ended, however it ended. The list is what bounds the program. A thing stays on it until `main` has taken its `Gone`, and that long its monitor holds one of `main`'s registrations; so `main` takes a thing only while fewer than four are listed, and never one that is listed already. Its file states no `registrations`, which gives it four. A watcher that spawned first and counted afterwards would stop with `Quota` at a fifth monitor, made while the message of an earlier one still waited. With fewer than four listed, fewer than four sessions are live, so the `spawn` gets a slot; its `Err` arm is there because a slot can be used up after a very long time (section 12). `tell` lets a refused send pass: a value sent to a process that has just ended is answered `Closed` and lost, and a `Stop` that found a full mailbox would leave its thing listed until it left again. When the script ends, thing 2 is on the list with a total of 8, and its process waits.

### A job that is started again

A process that starts with the app can be started again by the project file's `on_fault = "restart"`. A spawned one is started again by the process that spawned it, which has kept what it gave it. Here `careless` counts down from the number it is given and divides by each, so it faults when it reaches zero. `main` starts it, waits for its end, and starts it again after a fault, three times in all.

```sml
datatype message = Ended

(* Counts down from `left` and divides by each.  Nobody can divide by 0. *)
fun share left =
  (Process.sleep (Time.fromMilliseconds 1000);
   ignore (60 div left);
   share (left - 1))

fun careless (from, _) = share from

(* Starts the job and waits for its end.  After a fault, once more, as long
   as `tries` allows. *)
fun keep (from, tries, inbox) =
  case Process.spawn (careless, from) of
    Err _ => ()
  | Ok job =>
      (Process.monitor (job, inbox, Ended);
       case Process.receiveFrom inbox of
         {message = Ended, origin = Process.Monitor {ended = Process.Returned, ...}} => ()
       | _ => if tries > 1 then keep (from, tries - 1, inbox) else ())

fun main ((), inbox) = keep (3, 3, inbox)
```

```toml
[[process]]
entry = "main"

[[process]]
entry = "careless"
start = 0
slots = 1
```

`receiveFrom` gives the message with its origin, and a monitor's origin says how the process ended: `Process.Returned`, the fault that ended it, here `Process.DivideByZero`, or `Process.AlreadyEnded` where the process had ended before the monitor was made. The second arm takes every other end, so `main` also starts the job again where it cannot tell how it ended. One slot is enough: the slot of the job that faulted can be taken when `main` hears of its end, and the `spawn` waits the moment that its cleanup still needs. Each fault of `careless` is reported as the fault of any process is (section 17), and since a process of the app last ended by a fault, a host reports the run as failed although `main` returned (section 21).
