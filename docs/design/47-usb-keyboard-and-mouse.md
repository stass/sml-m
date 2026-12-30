# 47 A board that is a USB keyboard, a mouse or a gamepad

## Decisions every reader needs

- **A program makes its board a keyboard by naming one.** `fun main {button : Pin.input, keyboard : Usb.keyboard} = ...` with `keyboard = "USB"` in the project file, and the computer that the board is attached to has one more keyboard. `Usb.mediaKeys`, `Usb.mouse` and `Usb.gamepad` are named the same way, and a program may name several.
- **The computer sees it only while a program that names it is on the board.** The firmware reads the program first and attaches to the USB behind that, once in each start. A load restarts the board already, so the serial port leaves and comes back no more often than today. A board without such a program is the serial device that it is today, to the last byte of its descriptors.
- **A key is tapped, never held.** One operation of the kind is a press with its release, and the driver sends both. No operation says "press" alone, and what a program does afterwards, ending, hanging or being replaced, takes no part in the release. A computer that stops asking between the two finds the release when it asks again.
- **Loading does not pass through the program.** `smlm run` and `smlm stop` ask the board on the reset interface, which the USB interrupt answers whatever the program types. A program that types can still disturb the person who gives the command, as anything can that is a keyboard. Then the board comes off the cable first, and its boot button starts it without its program.
- **A program is given nothing of what the computer sends,** only whether a computer is there and takes its keys. The keyboard declares no lights, so no request with data is added to the one that the firmware takes from a computer today.
- **A text is typed as the keys of a US keyboard.** On a computer that is set to another keyboard some characters come out as others, and the board cannot see it.
- **Only a program that names a keyboard pays for one.** The class driver is the port's own, and its code, its state and its descriptors lie in the drivers' row, which the start copies for the program that needs it. Every other program has the memory that it has today ("Costs").
- **What is not taken is not kept.** A key for which no computer is there within five seconds is dropped and said in the log. No text waits in the board for the next computer; one report that was already handed to the USB can come late.

## Context and requirements

A macro pad, a page turner and a volume knob are among the commonest things that people build with a small board, and among the commonest reasons to choose CircuitPython for one. The survey of projects ranks a USB keyboard among the first things that SMLMicro lacks. The first boards are those of the RP2040 and the RP2350, whose USB is the firmware's own (sections 23 and 35).

What the section must give:

1. loading over the same cable works whatever the program does;
2. a person always has a way to end the typing and to load another program, which nothing on the board can take away, and a program that stops, faults or is replaced leaves no key down;
3. a computer sees a keyboard only from a program that names one, and a program that names none pays no memory for it;
4. a first program has one name for one thing, no answer to throw away and nothing unused (section 45);
5. an honest word about letters and keyboard layouts;
6. what the computer sends is bounded as every untrusted input is.

**What the sources say.** *HID* [Y1]: a device describes its reports in a report descriptor. A keyboard's report is the list of keys that are down, never a press or a release (appendix C), so what the computer does with a key that stays down is the computer's. A device that declares an output report, a keyboard's lights, has to take the request that sets it, and one that declares none need not (appendix G). A keyboard is asked how often it repeats a report that has not changed, and a rate of zero means only at a change (7.2.4). *The usage tables* [Y2]: a key's number names a place on a keyboard and not a letter. The key that is Y in North America is sent by the same number in Germany, where it is Z, "rather than changing the keyboard firmware" (section 10). *TinyUSB* [H19], at the commit that the port pins, has a HID class that has one report under way at a time for each interface, stores the idle rate that a computer sets and leaves the repeating to the firmware. It keeps its state in static storage. Its core also takes class drivers from the firmware (`usbd_app_driver_get_cb`), each of which it calls when the bus is reset, when the computer sets the board up, for a request to its interface and, on demand, at each start of a frame, the mark that a computer sends every millisecond while it is awake.

**How others present it, and what goes wrong there:**

| System | What a person writes | What goes wrong |
|---|---|---|
| CircuitPython [Y3] [Y4] | `Keyboard(usb_hid.devices)`, then `press`, `release`, `send`, and `KeyboardLayoutUS(keyboard).write("...")` | On most boards a keyboard, a mouse and media keys are there from the start, until `boot.py` says otherwise. `press` leaves the key down until a `release`. A character that the layout lacks raises an error in the midst of a text. Other layouts are other people's files. A keyboard for a computer's start-up screen has to be the first or only USB device, so the serial port and the drive have to be off |
| Arduino [Y5] [Y6] | `Keyboard.begin()`, `Keyboard.print("...")`, `Keyboard.press(...)` | The reference warns that a program that types all the time makes the board hard to program, and advises a switch. `Keyboard.end()` does nothing, so what was pressed stays pressed |
| MicroPython [Y7] | `usb.device.get().init(KeyboardInterface(), builtin_driver=True)`, then `send_keys([...])` | The USB is configured anew while the program runs, so the serial port drops and the tool that started the program prints an error. Without `builtin_driver=True` the port is gone until a reset |

Taken from them: one HID interface that all share, as CircuitPython and Arduino have it, and a report dropped rather than sent late, as CircuitPython does while the computer sleeps, which it also wakes. Different here: the choice stands in the project file and in `main`, the attachment is one, and there is no press without its release.

## Overview

### The programs

```toml
libraries = ["button", "usb"]

[devices]
button = { at = "D5", pull = "up" }
keyboard = "USB"
```

```sml
(* Types a text on the computer at each press of the button. *)
fun run (button, keyboard) =
  ( Button.wait button
  ; Usb.typeText (keyboard, "Hello from my board!\n")
  ; run (button, keyboard) )

fun main {button : Pin.input, keyboard : Usb.keyboard} = run (button, keyboard)
```

A page turner is the same program with `Usb.tap (keyboard, Usb.pageDown)` in place of the text. A volume knob:

```toml
libraries = ["usb"]

[devices]
knob = "A0"
volume = "USB"
```

```sml
(* Turns the computer's volume up and down as the knob is turned. *)
fun follow (knob, volume, place) =
  let val turned = Analog.read knob - place in
    if turned > 3000 then
      (Usb.louder volume; follow (knob, volume, place + 3000))
    else if turned < ~3000 then
      (Usb.quieter volume; follow (knob, volume, place - 3000))
    else
      (Process.sleep (Time.fromMilliseconds 10); follow (knob, volume, place))
  end

fun main {knob : Analog.input, volume : Usb.mediaKeys} =
  follow (knob, volume, Analog.read knob)
```

A computer takes "louder" and "quieter" from such a key and no number, so the knob moves the volume from where it is and does not say what it is. How much one step is, is the computer's.

### The names

**The library is `usb`, and what `main` takes is named by what the computer sees:** `Usb.keyboard`, `Usb.mediaKeys`, `Usb.mouse`, `Usb.gamepad`. The library `keyboard` reads the keys of a T-Deck, and its type is `Keyboard.tdeck`. The two are kept apart by the first word: `Keyboard` is a part that the program reads, `Usb` is what the board is to a computer. No function of the one has the name of a function of the other: that library has `key` and `read`, this one `typeText` and `tap`. The page of each says in its first lines which it is and points at the other.

**The entry of the board's table is `USB`** on every board that has one, once for each kind, as a pad is listed once for each use (section 13). The type of the field says which is meant, so two lines may both say `"USB"`, for two kinds. A board that cannot be one has no entry, and the refusal is every device's.

| The part | Functions | When it returns |
|---|---|---|
| `Usb.keyboard` | `Usb.typeText (keyboard, text)`; `Usb.tap (keyboard, key)` | The driver has taken the last key, whose press and release follow by themselves |
| Its keys, values of the library | `Usb.key #"c"`; `Usb.enter`, `escape`, `backspace`, `tab`, `pageUp`, `pageDown`, the arrows, `f1` to `f12`; and `Usb.control`, `shift`, `alt`, `command`, each of which takes a key and gives that key with the other held around it, so `Usb.control (Usb.key #"c")` copies | Pure |
| `Usb.mediaKeys` | `Usb.louder`, `quieter`, `mute`, `playPause`, `nextTrack`, `previousTrack` | As a tap |
| `Usb.mouse` | `Usb.move (mouse, right, down)`, `Usb.scroll (mouse, up)`, `Usb.click mouse`, `Usb.rightClick mouse` | As a tap; a long way is several reports |
| `Usb.gamepad` | `Usb.set (gamepad, state)`, a record of two sticks and 16 buttons | At once: the computer gets the newest state |

**`Button.wait button`** is new in the library `button`: it returns at the next press, by the rule of `Button.step`, and a button that is held when it is called has to be let go first. It is the plain layer of that library, as `Keyboard.key` is of its own. A program that does something else meanwhile keeps `Button.step`.

### A kind, and why no existing one carries it

The kinds are one declaration, the structure `UsbReport`, with a kind for each of the four. The library gives each its second name, as `Dht11.sensor` is `Pulse.line` (section 45).

- *A byte stream* carries bytes with no frame, and its end sends what waits or drops it. A keyboard's end has to release, a report has to arrive whole, and a program that could write reports could write one with a key down and stop.
- *A host service* belongs to POSIX hosts. *An instruction* would put one board's interface into every engine.
- *A library over the console* has no way to the computer's keyboard: the computer decides by descriptors what a device is.

What is needed is work of an interrupt handler at the pace of the computer's questions, on a register block of the chip, which is section 37's test for a kind.

**One operation is one whole gesture.** Each kind's operations are calls whose arguments fit the registers of a call: `tap` of a keyboard takes the keys to hold around it and one key, the media keys have an operation for each of the six and none that takes a number, the mouse a movement or a click, the gamepad its state. So what a kind grants is what its name says: the usage tables' keys for power, sleep and starting programs are declared by no descriptor and reached by no operation, and a number that is none of the keys that a keyboard's descriptor declares taps nothing. No memory is lent and nothing is awaited in the call. An operation is accepted, or it answers one of two cases:

- `Busy`: the gesture before it has not yet been taken by the computer, or the device is still ending for the last holder;
- `Away`: no computer has the board set up, or the computer sleeps. Nothing was kept.

The watch signals when either has passed. A gamepad's state is the exception to `Busy` while one holder has it: a new state takes the place of that holder's last one where it was not yet asked for, as a pin's level does. The state in which an end or a sleep of the computer leaves it is replaced by none.

### Pressing and releasing

The driver sends the press, waits until the computer has fetched it, sends the release, waits again, and is then free. Both steps after the acceptance run in the USB interrupt and need no fuel, so nothing that happens to the program comes between them: it may run out of fuel, collect, fault or end. The mouse's click is the same. A movement of the mouse leaves nothing down, so it is one report with none behind it.

**A release is owed until the computer has it.** Once a press was handed to the USB, the kind owes a report with nothing down. The debt outlives the program and a computer that slept, and no other gesture of the kind is accepted before it is paid. It ends in one other way: the computer sets the board up anew, which begins with nothing down. A computer that resets the bus and keeps what it knew of the board may still hold a key, so the first report of every kind is then the empty one, and until it is fetched the kind answers `Busy`. The computer cannot make the board forget the debt: a request to halt the endpoint, or to clear a halt, is refused for this endpoint ("Security").

**The end policy is `release`, the only one.** At a holder's end the driver lets a gesture that is under way run out and then has nothing down; a gamepad's sticks go to the middle and its buttons up. The next holder meets `Busy`, or `Away`, until that is with the computer. So a program may type a text and return from `main`, and the last letter arrives with its release. A firmware that faults or hangs is reset by the watchdog, and a reset takes the board off the bus: what a computer does with keys of a keyboard that is gone is the computer's, and each that is supported is tried ("Verification").

**A sleep is an end for a gamepad.** Its holder is answered `Away` while the computer sleeps, so it could not let go of a button that was down when the sleep began, and a program that sends its state only when it changes would leave the button down after the wake. So the sleep has the driver owe the state with nothing down, as an end does, behind the one that is on its way. After the wake the holder sets its state anew.

**What is owed is the unit's and not the place's.** The gestures of the four kinds are a few bytes that the USB interrupt has to find without an argument, so they are the state of the unit, as the turn of a bus is (section 13, "A place's storage"), and a device has no storage in the arena. They lie in the drivers' row with the code that works on them. The row is outside the arena from the start to the next reset, whatever becomes of the engine, so the USB interrupt still reaches no arena, which is what lets the port leave it on behind the end of an engine (section 23), and a computer that sleeps holds back nobody's memory.

**A key that stays down is left out on purpose.** Held keys are what a stuck key comes from. A game wants them, and for a game there is the gamepad, which is a state already. Dragging with the mouse waits with them (tracker `usb_held_keys`).

### One attachment for each start

**The order of a start.** The firmware judges the slot, loads the program and starts its app, in which the engine configures each device that the app holds, before any process runs (section 13). A configured keyboard marks its kind with the USB driver. Then the firmware attaches to the bus, once, with the descriptors of what was marked, and the first process runs behind it. Where no program names a kind, where the slot is empty and where the load is refused, nothing is marked, and the device is today's.

The attachment comes later than today by the time of the load. Nothing is lost by that: until then a firmware has nothing to say, and one that hangs or fails there is taken to the chip's loader by the watchdog's rule and by the start's own, which need no USB of the firmware's (section 23).

**The set stands until the next restart.** A program that ends or is stopped by its fault leaves a keyboard that does nothing. `smlm run` and `smlm stop` restart the board, so the next program's set is the next attachment's. The device is never configured anew under a running program: that is what drops MicroPython's serial port, and nothing here needs it.

**What does not move.** The console's two interfaces and the reset interface keep their numbers and their endpoints, and the HID interface follows them. `smlm` finds the board by its numbers and its place, and `picotool` the reset interface by its class (section 28), so neither knows of the keyboard. There is one HID interface with one endpoint for all four kinds; its report descriptor holds the parts of the kinds that were marked, each with its report number. A program that names the media keys alone is no keyboard to the computer.

### Loading while a program types

| What the program does | Why `smlm run` and `smlm stop` still work |
|---|---|
| Types without a pause | A report goes when the computer asks for one, on an endpoint of its own. The request for the loader is a control request, answered in the USB interrupt, and no operation of a program reaches control requests, the console's interfaces or the attachment |
| Loops, faults, ends or is out of fuel | As today: the interrupt answers (section 28) |
| Types into the window in which the person gives the command | The request works once it is sent, but the board can write into the command, or answer `smlm`'s question which board is meant, and another board could then lose its program. So for a program that types when nobody asked it to, the way by hand comes first, before any command |

**The way by hand** is on the page of the guide, in the part that a first reader meets: unplug the board, which ends the typing; hold its boot button while plugging it in; give `smlm stop`. A board that has another supply, as a battery, has to lose that too, or be reset with the button held. The board is then in its chip's loader, where no firmware and no program runs and which is no keyboard, and `smlm stop` takes a board in its loader (section 28). It starts again without the program. This needs a hand on the board, which whoever suffers from the typing has.

**No pause is put before the first key.** A wait of some seconds at each start would help only a person who has the command ready, would hold up every working program, and the way by hand needs none. The first program of the guide types at a button's press, which is what Arduino's reference advises too, and the page says why.

### When no computer takes the keys

The driver accepts a gesture only while a computer has the board set up and is awake, one for each kind, and drops the presses that it has not yet handed to the USB when the computer falls asleep or goes. The plain functions therefore wait, as section 45's do, but **they stop asking after five seconds for a key**, and return when the sleep that is then running ends. Then the call ends, the rest of its text is not typed, and it says one line, `main: no computer takes the keys: is the board on its USB, and is it awake?`. This is a stated exception to section 45's wait without end. A screen that comes back should show the text; a keyboard that comes back in an hour should not type a text of an hour ago into whatever window is open.

Five seconds cover a start: the first process runs before the computer has set the board up. They do not cover a computer that is itself starting, which takes no key then.

**They are done as well as can be, and tell nothing.** A program that must know whether a key was taken calls the kind's own operation, `UsbReport.tap`, which answers it; the page does not teach it.

*One report can be late.* What was handed to the USB before the computer fell asleep, one report for all kinds together, is fetched when it wakes: a press, and then its release, or a release alone, in which case the key was down for as long as the computer slept. The driver does not take it back, since stopping an armed endpoint is what an erratum of the chip forbids on early silicon (section 23, "Errata"). A sleeping computer is not woken by a key.

### What is promised of letters

A key's number is a place on the keyboard. `Usb.typeText` presses the places at which a US keyboard has the characters, so **the text comes out as written where the computer is set to a US keyboard for this board, with Caps Lock off.** The page says it in a box before the second program, with what a person sees elsewhere: on a German setting `z` and `y` change places and most signs are others; letters and digits are safe between the US and the British settings, and some signs are not. Nothing tells a board how a computer is set, so no message can warn.

- *The characters* are the 95 of ASCII that print, newline as Enter and tab as Tab. Any other is left out, and the call says once which was the first. It is left out and does not end the program: half of a text with an error behind it is no better.
- *Caps Lock.* While it is on at the computer, the letters come out in the other case, where that computer applies it to all its keyboards. The board does not know, since it takes no lights (tracker `usb_caps_lock_unseen`).
- *Too fast.* A character takes two of the computer's questions, 16 ms at the 8 ms that the descriptor asks for. A program that needs it slower taps with its own sleeps.
- *Other layouts* are tables in the library and change neither the kind nor the driver. The first is the US one alone; another comes when somebody has a computer to try it on.

### What a person sees

On the computer: one more keyboard, by the name SMLMicro, for as long as such a program is on the board. macOS may open its window that asks for the key beside Shift, as people report of other makers' keyboards; it can be closed, and the page says so. Whether and when it opens for these descriptors is unverified. The serial port is there as before.

`smlm run` says it before it loads: `typist.toml:5: with this program the board is a USB keyboard: it can type on the computer that it is plugged into.` It takes that from the needs of the image that it is about to load, once they are verified, and so says it of an image that comes without a project file too, then with the program's field in place of the line. It is one line for each of the kinds and no question.

## Invariants

| Invariant | Why it holds | What would break it | How it is checked |
|---|---|---|---|
| A computer that has a press gets the release, or sets the board up anew, or never asks again | One operation carries both, and the release is owed until it is fetched | An operation that presses alone; a release that the program sends; a failure or a halt that ends the debt | "The gesture" |
| At a holder's end nothing of it stays down | The reset lets the gesture run to its release, and centers a gamepad behind any state on its way; the next holder is accepted behind that | A reset that drops the pending release; a next holder's state in the place of the empty one | "Ends" |
| A computer sees a kind only where the app that was started holds it | The marks are made by configuration alone, and the attachment comes behind it | An attachment before the load; a mark made of what an image asks and not of what was admitted | "The attachment" |
| Without such a program the device is today's | No mark, no interface; the descriptors for that case are today's bytes | One set of descriptors for all | A comparison of bytes |
| A request for the loader is answered whatever a program does | It passes the control endpoint in the interrupt handler, and no operation of a kind masks that interrupt for longer than it takes to arm one report | A driver that waits; a kind that reaches the control endpoint | "Loading" |
| A program is given no byte of a report or a request of the computer's; it can tell when a computer is there and how fast it asks | No kind has an operation that reads, no output report is declared, and the requests to set one are refused | A light that a program can read; a filter that rests on the descriptor | The kinds' declarations; "The requests" |
| At most one report is late | A gesture is accepted only while a computer has the board set up and awake, and a press not yet handed to the USB is dropped when that ends | A queue in the driver or in the library |
| The USB interrupt reaches no arena | The gestures lie in the drivers' row, which the arena ends before | A gesture in a device's place; a board's table that names the row's flags or state where the row was not copied | "Away"; the engine refuses a table that points into its arena |
| A program that names none of the kinds pays no byte for them | The driver, its state, its flags and its descriptors are in the row, and what stays outside is no larger than today's | A call from the port into the driver by name; a larger table in TinyUSB's controller driver; a deeper stack in the USB handler | "Counting tests" |

## Interfaces

- *Section 13* stands as it is. The kinds have no parameter, no identity, no storage and one end policy, and each entry one place. Kinds are not settings.
- *Section 23* changes in "Console and USB": three interfaces become four where a program names a kind, and the attachment moves behind the load in the ready-made firmware. A test firmware attaches at its start as before. The rule on control requests there stays, and the driver's own list stands behind it. The arena's floor gets a second figure, for a program that names one of these kinds ("Costs"). *Section 35* follows, since the two chips share the driver.
- *Section 28* changes in the order of the start, and gets the line of `smlm run`.
- *Section 37* gets the library `usb`, `Button.wait`, and the five seconds as an exception to its rule that no wait has a count of the library's own; *section 45* the same exception beside "It waits without end". Section 28's words on an RP2350 in its loader, which `smlm` takes as it takes an RP2040, are brought up to date with it.
- The gesture, from an acceptance to its release, is one pure state machine in portable C, beside the bus unit and the serial driver, so another chip's port adds how a report is armed and how its end is told. The port calls its steps so that none interrupts another, asks behind each for the report to arm next, and has taken back what is armed before it says that the bus was reset or the board set up. Which kind's report is armed next goes in turn, so none keeps another waiting for more than one report of each.
- *Section 23's drivers' row* comes to carry data. Today it has code alone, since a unit's state is part of an entry and the engine refuses an entry that points into its arena, where a part lies that was not copied. So the entries of a kind whose part holds data stand last in the board's table, and the start gives the engine the table without them where it did not copy the part. An image that names the kind always finds them, since the image is what the copy is decided by. The parts' data and constants are derived from the same links as their code.
- *Section 35* gets the same row. Nothing of the chip stands against it: its firmwares copy every driver because the row was not built for them, their arena being larger. The linker file has no section for it, and the panel's functions, which stand in for weak ones that every program calls, have to be reached by a pointer first (tracker `device_memory_follows_the_program`, `row_on_the_rp2350`).
- **The HID class driver is the port's own, and TinyUSB's `hid_device.c` is not built.** TinyUSB's class does more than is wanted here: it takes output reports, the boot protocol and any idle rate. It also sends through TinyUSB's controller driver, whose table would grow for every program. What is left once those are refused is small. The port hands the core a class driver of its own already, for the console and the reset interface; where a kind is marked it hands it two. The core finds the second by the table that it is handed, so nothing that every program has calls into the row by name.
- **The driver works its endpoint itself, and TinyUSB's controller driver has no place for it.** The endpoint needs a number of its own: a keyboard sends to the computer, and of the numbers 0 to 2 each has that direction taken, by the control endpoint, the console's notices and its data. A fourth number in the controller driver's table would be 64 bytes for every program. The driver needs of it one short report at a time, so it keeps its two registers and its buffer in the controller's own memory, which has some 3 KB unused, and never passes the endpoint to TinyUSB's functions for transfers. It asks for no interrupt at the end of a report; it looks at each start of a frame whether the report was fetched, and has the frames signaled only while a report is owed or under way. Both chips' register descriptions say that the controller clears a buffer's mark once it is done and raises the buffer's status only where that interrupt is asked for [H18, `hardware/regs/usb_device_dpram.h`, `hardware/regs/usb.h`]; no board has shown it yet. The answer is a millisecond late at most, and a computer asks every eight.
- **What stays outside the row** is that TinyUSB's core writes down which driver has which endpoint when the computer sets the board up, with no bound of its own, so its two small tables have to have the fourth number; and that the port gives the configuration that was attached and no longer always the same. "Costs" has the bytes and what pays them.

## Failure handling

| What happens | What follows |
|---|---|
| No computer, a charger, or a computer that sleeps | `Away`; the plain functions give up after five seconds and say it |
| The computer sets the board up anew, as after a reset of the bus | What was under way is dropped, and each kind first sends a report with nothing down. The next gesture is accepted behind that |
| A report fails on the wire | The controller sends it again when the computer asks again, and the driver sees it as not yet fetched |
| The computer stops asking while it has the board set up | `Busy`; the plain functions give up as for `Away`, and at most one gesture is late |
| The firmware faults or hangs | The watchdog resets the chip, which leaves the bus |
| The board has no such entry, or two apps ask for one kind | Refused at the load, as for any device |

## Security

**A program that types can do what the person at the computer can,** the giving of commands to `smlm` among it. No rule of the board changes that, and whoever loads such a program gives it that. `smlm run` says so of every image that it loads. Nothing says it later: a board starts the program in its slot at each power on, on whatever computer it is plugged into, and a file put on the board by another tool passes no word of `smlm`'s. An image is held to what it was admitted for: a need of the kind is judged at the load as every need is, a product's policy that does not let an app name the entry refuses it, and nothing else makes the board a keyboard. A board that somebody else hands over is a USB device of a stranger, about which SMLMicro can promise nothing.

**From the computer** come control requests, and they pass two gates. The port's filter in front of TinyUSB stands as it is today, whatever is attached: no data comes from the computer but the console's line coding, and no request names an endpoint but the console's and the control one (section 23). So the keyboard's endpoint is refused to every request at every time, and TinyUSB, whose controller driver has no place for it, is never asked to halt it. What names the HID interface goes to the driver, which holds a list of what it answers, and what is not on it is refused in either direction: the report descriptor and the HID descriptor; the last report of a kind that is attached, by its number; the idle rate, and setting it to zero. *Setting a report* and *the boot protocol* are refused. *Another idle rate than zero* is refused too, since the board would not keep it. HID asks a keyboard for it, and what it is for, a computer that learns again and again what is down, has nothing to say here, where nothing stays down. The driver looks at the whole request, its recipient among it, since TinyUSB also brings it a class request that is addressed to the device; no answer is longer than what it is taken from. **The list depends on what is attached** with no rule for it: without a kind the driver is not there, and the core refuses an interface that has none. A report that a computer asks for by the control endpoint is the one that it fetched last, a mouse's without its movement, which would be made twice; so it learns nothing that it was not told.

A request that names one of the console's endpoints before the computer has set the board up is a gap of the console's own, with or without a keyboard, and is closed there (tracker `rp_stall_of_an_unopened_endpoint`).

**A text in a program is no secret.** It lies readable in the board's flash. The page says not to put a password there.

## Verification

- **The gesture:** the state machine is exhaustive on a host over acceptance, a report's hand-over, its fetching, bus reset, set up anew, sleep, wake and holder's end, for every set of kinds: every step from every state that the machine and a computer that the test plays can reach together, so every order at any depth. Behind each press that was fetched the empty report is owed until it is fetched or the board is set up anew; one report at most is late; no kind goes twice while another has a report due; and from every state a computer that goes on asking has every key up once it has asked as often as there are kinds. Seeded: a release handed over before its press was fetched, a release left to the next operation, a debt that a sleep ends, a gesture that waits through a sleep, a next holder's gamepad state before the empty one, a set up behind which nothing is owed, a kind that keeps its turn.
- **Ends:** a program that returns, faults, is stopped and restarts, in each state of the gesture, with two holders in turn.
- **The attachment:** for each set of kinds the descriptors parse by a reader of their own that shares no code with what made them, and declare the fields of its kinds and no other; the reports of the gestures mean to that reader what was asked for; for the empty set the configuration is today's bytes; a refused load and an empty slot give the empty set.
- **The requests:** the driver's list with each request at each length, recipient, direction and report number that differs from the admitted one, with each set of kinds, on a host against a TinyUSB that is scripted; the filter's own table with the keyboard's endpoint in it, refused. A fuzz target runs the filter and the list one behind the other. Seeded: a list that does not look at the recipient.
- **Away:** the plain functions against a scripted driver: a computer that comes after three seconds, one that never does, one that goes away in the midst of a text. Each character of ASCII against the usage tables' own list.
- **Counting tests:** changes of state for a character, two; the arena of a program that names none of the kinds, in the link of each ready-made firmware with the kinds and without them, where the two must be equal or the first larger; the bytes of "Costs" for one that names them; the bound of the stack, the same with the driver and without. Seeded: the controller driver's table with the fourth endpoint.
- **On boards,** an RP2040 and an RP2350, with a test program that listens on the computer: the text and the media keys arrive; a program that types without a pause is replaced by `smlm run` a hundred times; the way by hand; a fault and a pulled cable in the midst of a key, and what the computer then holds down; a computer put to sleep while a program types. Each kind brings its own cases with its own row of the plan, with a keyboard's release under way in the other half of the same interface. On macOS and Linux, and by hand on Windows, where `smlm` does not run but the keyboard must.

## Costs

Bytes from a scratch build of TinyUSB's core and controller driver, the port's console and a trial of the class driver, with the port's own flags, for the RP2040 and for the RP2350's two modes. They say which design is the smaller and are no figure of a firmware; U1.3 measures the links and keeps the record.

**What every program pays,** in SRAM:

| What | RP2040 | RP2350, M33 | RP2350, Hazard3 |
|---|---|---|---|
| The fourth endpoint number in the core's `ep2drv` and `ep_status`, two bytes each | 4 | 4 | 4 |
| Which configuration is attached, a pointer | 4 | 4 | 4 |
| The code that answers with it | 4 | 2 | 0 |
| The core's `itf2drv`, 16 places for interfaces today, of which three are used and four are needed | -12 | -12 | -12 |
| **Together** | **0** | **-2** | **-4** |

The last row but one is a saving that today's firmware could have without a keyboard. Without it the kinds would cost every program 12, 10 and 8 bytes, and no way was found to do without those. The controller driver's table stays at 192 bytes. With TinyUSB's class and a fourth place in that table the same build has 104 bytes of data and up to 90 of tables and code more for every program, and the gestures come on top.

**What a program that names one of the kinds pays:**

| What | RP2040 | RP2350, M33 | RP2350, Hazard3 |
|---|---|---|---|
| The driver of the four kinds, in the trial | 914 | 968 | 1,076 |
| What it hands to TinyUSB, constants | 64 | 64 | 64 |
| Its state, with the four ready flags | 116 | 116 | 116 |
| Descriptors, and what puts them together, estimated | About 600 | About 600 | About 600 |
| The rest of the row | Up to 6,800 | As much as its own drivers take | The same |

The last line is the row's rule: a program pays for the parts between the one that it names and the arena's end. The USB's part lies farthest from the end, so that no other program pays for it, and so a program that names a keyboard has the code of every other driver too. That is what a program with a serial line pays today. A second row at the arena's other end would spare it, and here no code is shared between the two (tracker `device_memory_follows_the_program`, `row_at_both_ends`).

**The floor.** On the RP2040 the firmware promises 163 KiB to every program, and a program that names every kind of today has 400 bytes more than that, in the links of the KB2040. The promise stands for every program that names no USB kind. One that does has about 1.7 KB less than the least of today, some 161 KiB, and U1.3 states its floor from the links. The RP2350's floor of 424 KiB has 6 KiB of room, and the row adds to it.

Descriptors that are only copied from, and the kinds' entries, lie in flash. While a report is owed or under way the USB interrupt comes at each frame, a thousand times a second, for a computer that has stopped asking for as long as it stays awake; U1.4 measures its cycles.

The program that types a text is an image of about 1,000 bytes, the page turner and the volume knob of about 600, by the same scratch build.

A character is two changes of state and one call of the driver. Typing leaves the engine free: the library sleeps while a key is under way.

## Alternatives considered

- *A keyboard on every board, always,* as CircuitPython has it. It would spare the order of the start. Rejected: every board would be a keyboard to every computer, with macOS's window for people who want to blink an LED, and "only a program that names it can type" would rest on the program and not on what the computer was told.
- *The device configured anew when a program starts to type,* as MicroPython does. Rejected: the serial port drops under a running program, `smlm run` loses its board, and a load attaches the board anew by itself.
- *`press` and `release` as two operations,* as CircuitPython and Arduino have. Rejected for the keyboard: it is where stuck keys come from. The word `press` is not used for a tap, since people know it from those systems as the half without a release.
- *An interface for each kind.* Each would have its endpoint and need no turns. Rejected for its memory, and for a number of its own that each would need in the core's tables, which every program pays.
- *A keyboard for a computer's start-up screen,* by HID's boot protocol. Not promised: CircuitPython's documentation says that such a device usually has to be the first or the only one [Y4], and here the console comes first (tracker `usb_keyboard_before_the_system`).
- *TinyUSB's own HID class,* handed to the core as a driver of the firmware's. Its static state could follow its code into the row, but it needs its endpoint in the controller driver's table, 64 bytes for every program, and most of what it does is refused here.
- *A number that the tables have already.* None is free in the direction to the computer. The console's notices, which TinyUSB never sends, hold one, and systems expect it of a serial device; to leave it out would change the console, which has to stay as it is.
- *Gestures in the devices' places,* as other drivers keep their state. Rejected: a computer that sleeps would hold a place of an engine that has ended, and the USB interrupt could no longer stay on behind one.
- *The lights, to read Caps Lock.* Left out: it is the one thing that would take data from the computer, for one property of typed letters.
- *A text refused by the build where it has a character that cannot be typed.* A text is a value that a program can compute, so the build does not see it.
- *The names `Typing`, `Hid.keyboard` and `Computer.keyboard`.* `Hid` is a word of the specification that says nothing to a beginner; `Typing` leaves the mouse and the volume without a home; `Computer.keyboard` reads well in a call and suggests that the program reads the computer's keyboard.
- *A pause before the first key; waking a sleeping computer.* See "Loading while a program types" and "When no computer takes the keys".

## Risks and open questions

- **The board's USB numbers** are pico-sdk's development numbers, whatever the program makes of the board. A product that is a keyboard needs its own (tracker `usb_numbers_of_smlmicro`). Whether Windows keeps what it learned of a device by those numbers when the next program changes the set is unverified; U1.4 tries it.
- **Unverified until a board is tried:** that each computer takes a keyboard without lights, one that refuses the boot protocol, a halt of its endpoint, a question for its state, and any idle rate but zero; that a report's end is seen at the next frame on both chips; what each does with a key that was down when the board left the bus; when macOS opens its window; how each takes the media keys that act once, whose reports the usage tables have say a change and not a state; the stack that the USB handler needs with the class in it, which the build's bound measures.
- **Other boards.** The nRF52840 Dongle's USB is Zephyr's, the ESP32-S3's second controller is unused, and the nRF54L15 has none. The library and the kinds are the same there; each needs a port's row of its own. A keyboard over Bluetooth is another kind's question (section 31).
