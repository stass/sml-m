(* The LED is lit once a GPS module says that it knows where it is, and dark once it
   says that it does not.  Without a word from the module the LED stays as it was.

   The module sends lines of text, some every second.  The one that this program is
   after begins with $, two letters for the satellites that the module hears, and RMC.
   Behind the time it has an A once the module knows its place and a V while it does not:

     $GPRMC,081836,A,3751.65,S,14507.36,E,000.0,360.0,130998,011.3,E*62

   The two digits at the end are a sum over all that stands between $ and *, so a
   line that came damaged is known and says nothing.  *)

datatype message = Input

(* The bytes of the first line of input, its end included, or 0 without an end. *)
fun lineLength (input : local bytes, i) =
  if i = Bytes.length input then 0
  else if Bytes.sub (input, i) = 0w10 then i + 1
  else lineLength (input, i + 1)

fun sum (text : local bytes, i, total) =
  if i = Bytes.length text then total
  else sum (text, i + 1, U8.xorb (total, Bytes.sub (text, i)))

(* One of 0 to 15 as the letter that the module writes for it. *)
fun digit (n : u8) = if n < 0w10 then n + 0w48 else n + 0w55

(* Whether a line, without the two bytes of its end, has the sum that it names. *)
fun whole (line : local bytes) =
  let val text = Bytes.length line - 3 in
    text > 0 andalso
    ( case Bytes.slice (line, text, 3) of
        <<0x2A:u8, high:u8, low:u8>> =>
          let val total = sum (Bytes.slice (line, 1, text - 1), 0, 0w0) in
            high = digit (total div 0w16) andalso low = digit (total mod 0w16)
          end
      | _ => false )
  end

(* What stands behind the first comma of text. *)
fun behindComma (text : local bytes, i) =
  if i = Bytes.length text then NONE
  else if Bytes.sub (text, i) = 0w44 then SOME (i + 1)
  else behindComma (text, i + 1)

(* What a line says of the place: known, not known, or nothing. *)
fun known (line : local bytes) =
  case line of
    <<0x24:u8, _:u16, 0x524D:u16be, 0x43:u8, 0x2C:u8, rest:bytes>> =>
      if not (whole line) then NONE
      else
        ( case behindComma (rest, 0) of
            SOME first =>
              if first < Bytes.length rest then SOME (Bytes.sub (rest, first) = 0w65)
              else NONE
          | NONE => NONE )
  | _ => NONE

(* Uses up the first line of input and answers its bytes.  Of a line whose end is
   still to come it uses none, unless no line can be that long. *)
fun useLine (led, room, input : local bytes) =
  case lineLength (input, 0) of
    0 => if Bytes.length input = room then room else 0
  | length =>
      ( case known (Bytes.slice (input, 0, Int.max (length - 2, 0))) of
          SOME lit => Pin.set (led, lit)
        | NONE => ()
      ; length )

(* Reads until nothing whole is left.  A gap in what came in cuts a line in two, and
   neither part has its sum. *)
fun readLines (gps, led, room) =
  case Stream.take (gps, fn input => useLine (led, room, input)) of
    Ok 0 => ()
  | Ok _ => readLines (gps, led, room)
  | Err (Stream.Take.Lost _) => readLines (gps, led, room)
  | Err _ => ()

fun run (self, gps, led, room) : unit =
  ( ignore (Process.receive self)
  ; readLines (gps, led, room)
  ; run (self, gps, led, room) )

fun main ({gps : Stream.reader, led : Pin.output}, self) =
  ( ignore (Process.watch (gps, self, Input))
  ; run (self, gps, led, Stream.room gps) )
