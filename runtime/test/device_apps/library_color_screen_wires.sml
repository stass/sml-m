(* The color screen that the app runners play and its wires, by the library that ships: what
   a start makes of a screen that an earlier program left in any state or behind any part of
   a command, a bus that fails at each kind of exchange, a screen that lost its power, and
   another part of the bus that another process asks all the while.  A wrong picture or
   answer is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

fun done outcome = holds (case outcome of Ok () => true | Err _ => false)

fun finish (bus, take : local (local bytes -> bool)) =
  case Spi.answer (bus, take) of
    Ok right => holds right
  | Err Spi.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); finish (bus, take))
  | Err _ => General.unreachable ()

(* The dial of the bus, which another process asks from the end of the first start's waits
   on, while the screen is drawn. *)
fun turns ({dial : Spi.device}, _) =
  let
    fun ask 0 = ()
      | ask left =
          ( ignore (Spi.exchange (dial, 2, fn room => Buffer.buildInto (room, <<0x18:u8>>)))
          ; Process.sleep (Time.fromMilliseconds 0)
          ; ignore (Spi.answer (dial, fn _ => ()))
          ; ask (left - 1) )
  in
    Process.sleep (Time.fromMilliseconds 240)
  ; ask 400
  end

type devices = {bus : Spi.device, command : Pin.output}

fun sent ({bus, command} : devices, isCommand, bytes : bytes) =
  ( done (Spi.exchange (bus, 0, fn room => (Pin.set (command, not isCommand); Buffer.buildInto (room, <<bytes:bytes>>))))
  ; finish (bus, fn _ => true) )
fun ordered (devices, byte : u8) = sent (devices, true, Bytes.buildHeap <<byte:u8>>)

(* What is behind the three commands that only the runners' screen has.  So many of the next
   exchanges succeed, and the one behind them has this fate: 3 is a failure of the bus, and
   4 an outcome that some looks do not find yet. *)
fun cutPower devices = ordered (devices, 0wxF2)
fun fated (devices, count, fate : u8) =
  sent (devices, true, Bytes.buildHeap <<0xF0:u8, (U8.fromInt (128 + count)):u8, fate:u8, 0:u8>>)
fun sees ({bus, command} : devices, row, isLit, right : int -> bool) =
  let
    fun all (reply : local bytes, i) =
      i = 30
      orelse
        ( let val byte = if right i then 0wxFF else 0wx00 in
            Bytes.sub (reply, 2 * i + 1) = byte andalso Bytes.sub (reply, 2 * i + 2) = byte
          end andalso all (reply, i + 1) )
  in
    done (Spi.exchange (bus, 61, fn room =>
      (Pin.set (command, false); Buffer.buildInto (room, <<0xF1:u8, 40:u8, (U16.fromInt row):u16>>))))
  ; finish (bus, fn reply => Bytes.sub (reply, 0) = (if isLit then 0w1 else 0w0) andalso all (reply, 0))
  end

val glass = {width = 30, height = 20, left = 40, top = 80, turn = 0, inverted = false, blueFirst = false}

(* Dots that are each unlike their neighbors, 13 by 11. *)
fun isWhite (x, y) = (x * 7 + y * 5 + x * y) mod 11 < 5
val dots = Screen.picture (List.tabulate (11, fn y => String.concat (List.tabulate (13, fn x => if isWhite (x, y) then "1" else "0"))))

(* The glass is black but for the picture, where it is there: from 9, 6 on. *)
fun shows (devices, isThere) =
  List.app (fn y => sees (devices, 80 + y, true, fn x =>
      isThere andalso x >= 9 andalso x < 22 andalso y >= 6 andalso y < 17 andalso isWhite (x - 9, y - 6)))
    [0, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 19]

fun started devices = case Screen.start (Screen.createColor (glass, devices)) of Ok screen => screen | Err _ => General.unreachable ()
fun draw screen = Screen.show (screen, 9, 6, dots)
fun failed outcome = holds (case outcome of Err Screen.Bus => true | _ => false)

fun main (devices as {bus, command} : devices, _) =
  let
    (* A new start makes the glass black, and what is shown then is there. *)
    fun comesBack () =
      let val screen = started devices in
        shows (devices, false); done (draw screen); shows (devices, true)
      end
    (* Every outcome is late, so the dial has its turns between two exchanges of the dots. *)
    val () = sent (devices, true, Bytes.buildHeap <<0xF0:u8, 4:u8>>)
    val () = comesBack ()
    val () = fated (devices, 0, 0w0)

    (* Turned, in the exchanged colors, inverse, in another format, in part, scrolled, in
       eight colors, with other voltages, and asleep. *)
    fun spoil (byte, numbers) = (ordered (devices, byte); sent (devices, false, numbers))
    val () = spoil (0wx36, Bytes.buildHeap <<0xE8:u8>>)
    val () = spoil (0wx3A, Bytes.buildHeap <<0x66:u8>>)
    val () = spoil (0wx37, Bytes.buildHeap <<0:u8, 9:u8>>)
    val () = spoil (0wxBB, Bytes.buildHeap <<0x3F:u8>>)
    val () = List.app (fn byte => ordered (devices, byte)) [0wx21, 0wx12, 0wx39, 0wx28, 0wx10]
    val () = comesBack ()

    (* A command was cut behind each of its bytes, a reset among them, before which the chip
       has its time. *)
    fun cut (byte, numbers) =
      List.app (fn count => (Process.sleep (Time.fromMilliseconds 120); spoil (byte, Bytes.copyHeap (Bytes.slice (numbers, 0, count))); comesBack ()))
        (List.tabulate (Bytes.length numbers + 1, fn i => i))
    val () = List.app cut
      [ (0wx01, Bytes.buildHeap <<>>), (0wx11, Bytes.buildHeap <<>>), (0wx3A, Bytes.buildHeap <<0x55:u8>>), (0wx36, Bytes.buildHeap <<0x20:u8>>)
      , (0wx2A, Bytes.buildHeap <<0:u8, 80:u8, 0:u8, 99:u8>>), (0wx2B, Bytes.buildHeap <<0:u8, 40:u8, 0:u8, 69:u8>>)
      , (0wx2C, Bytes.buildHeap <<0xA5:u8, 0x5A:u8, 0xFF:u8>>) ]

    (* A start is its settings in seven exchanges, a window in five, five of black dots and
       the word to light the screen; and a show is a window and here two exchanges of dots. *)
    val () = List.app (fn count => (fated (devices, count, 0w3); failed (Result.map ignore (Screen.start (Screen.createColor (glass, devices)))); comesBack ()))
      [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 16, 17]
    val () = List.app (fn count => let val screen = started devices in fated (devices, count, 0w3); failed (draw screen); comesBack () end)
      [0, 1, 2, 3, 4, 5, 6]
    val screen = started devices
    val () = fated (devices, 7, 0w3)
    val () = done (draw screen)
    val () = fated (devices, 0, 0w0)
    val () = fated (devices, 5, 0w4)
    val () = done (draw screen)
    val () = shows (devices, true)

    (* A start that ends before its last word leaves the screen dark. *)
    val () = fated (devices, 17, 0w3)
    val () = failed (Result.map ignore (Screen.start (Screen.createColor (glass, devices))))
    val () = sees (devices, 88, false, fn _ => false)

    (* A screen whose power came back is dark, and nothing on its wires says so. *)
    val () = comesBack ()
    val () = cutPower devices
    val () = done (draw screen)
    val () = sees (devices, 88, false, fn _ => false)
    val () = comesBack ()

    (* An exchange that the program left is waited for, and the line changes behind it. *)
    val () = done (Spi.exchange (bus, 0, fn room => (Pin.set (command, true); Buffer.buildInto (room, <<>>))))
    val () = done (draw screen)
  in
    shows (devices, true)
  end
