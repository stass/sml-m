(* Lcd: letters on a display of 16 characters in two lines, or of 20 in four, that is sold
   with two wires: its chip is an HD44780 or one that does as that does, and a PCF8574
   between it and the I2C bus sets its wires. *)
structure Lcd :> sig
  (* The display on its bus, as main takes it. *)
  type display = I2c.device

  (* NoAnswer: the part did not acknowledge: the wiring, or the address.
     Bus: the bus failed, or did not end an exchange in its time.
     Unexpected: something answers, and its wires are not as they were set: another part has
     this address. *)
  datatype error = datatype Registers.error

  (* Makes the whole display the text, from the left top corner.  A newline begins the next
     line, and what the display has no room for is not shown.  It has the printing characters
     of ASCII but for \, and the signs for degree and micro; any other one is a full box.  The
     sign ~, by which a number is below 0, is a minus.
     It takes a tenth of a second, by sleeping.  Where no display answers, one line of the log
     says what to look at, and the call tries again each second until the text is there.
     On a board whose bus takes fewer than 32 bytes at a time, as a T-Deck, it is a fault. *)
  val print : display * string -> unit

  (* The same for a program that handles a failure itself: one try.  A display that loses its
     power meanwhile and has it back is not found out, and is right again at the next call. *)
  val show : display * string -> (unit, error) result

  (* What to look at, as a line for a person. *)
  val explain : error -> string
end = struct
  type display = I2c.device
  datatype error = datatype Registers.error

  (* The wires of the expander, a bit for each: four of data, and these.  The display reads
     data where enable falls. *)
  val letter = 0wx01 : u8       (* high for a letter, low for a command *)
  val enable = 0wx04 : u8
  val light = 0wx08 : u8

  (* The wires at rest.  They go out before the first byte of another kind, since the display
     wants to know the kind before enable rises. *)
  fun rest kind : u8 = U8.orb (kind, light)

  (* Four bits, in the upper half of a byte. *)
  fun half (kind, bits) =
    let val wires = U8.orb (rest kind, bits)
    in Bytes.buildHeap <<(U8.orb (wires, enable)):u8, wires:u8>> end

  (* A byte, its upper half first. *)
  fun whole (kind, byte) =
    Bytes.concatHeap [half (kind, U8.andb (byte, 0wxF0)), half (kind, U8.shiftLeft (byte, 0w4))]

  fun command byte = whole (0w0, byte)
  val resting = Bytes.buildHeap <<(rest 0w0):u8>>

  (* A display that just got its power takes a command as one half, and one that is in use as
     two, of which an earlier program may have sent the first.  Behind this half each of them
     is at the end of a command, or has one half of the next. *)
  val eightWires = half (0w0, 0wx30)
  val first = Bytes.concatHeap [resting, eightWires]

  (* Whichever it is, it takes halves behind these, and has two lines.  Letters go to the
     right, and the first place is at the left. *)
  val second =
    Bytes.concatHeap
      [eightWires, eightWires, half (0w0, 0wx20), command 0wx28, command 0wx06, command 0wx02]

  (* It shows what it has. *)
  val last = Bytes.concatHeap [resting, command 0wx0C, resting]

  (* Where each line begins in the display's memory.  One of two lines has the other two
     where nobody sees them, and the ends of these. *)
  val columns = 20
  val lines = [0wx00, 0wx40, 0wx14, 0wx54] : u8 list

  (* The codes of the character set that most of these displays have.  It has a yen for \ and an arrow for ~. *)
  val box = 0wxFF : u8
  fun codeOf (byte : u8, next : u8) =
    case (byte, next) of
      (0wxC2, 0wxB0) => 0wxDF
    | (0wxC2, 0wxB5) => 0wxE4
    | (0wx7E, _) => 0wx2D
    | (0wx5C, _) => box
    | _ => if byte >= 0wx20 andalso byte < 0wx7E then byte else box

  (* The codes of a line that begins at a place, filled up with spaces, and where the next
     line begins. *)
  fun lineAt (bytes, start) =
    let
      val length = Bytes.length bytes
      fun byteAt i = if i < length then Bytes.sub (bytes, i) else 0w0
      fun codes (i, room) =
        if i >= length orelse byteAt i = 0wx0A then (List.tabulate (room, fn _ => 0wx20), i + 1)
        else if U8.andb (byteAt i, 0wxC0) = 0wx80 orelse room = 0 then codes (i + 1, room)
        else
          let val (rest, next) = codes (i + 1, room - 1)
          in (codeOf (byteAt i, byteAt (i + 1)) :: rest, next) end
    in
      codes (start, columns)
    end

  (* An exchange has room for so many bytes on a board whose bus takes as many as 32. *)
  val roomBytes = 32
  fun send (display, bytes) =
    if Bytes.length bytes = 0 then Ok ()
    else
      let
        val count = Int.min (roomBytes, Bytes.length bytes)
        val* () =
          Registers.exchange (display, 0, fn room =>
            Buffer.buildInto (room, <<(Bytes.slice (bytes, 0, count)):bytes>>), fn _ => SOME ())
      in
        send (display, Bytes.slice (bytes, count, Bytes.length bytes - count))
      end

  fun sendLines (_, _, _, []) = Ok ()
    | sendLines (display, bytes, start, line :: lines) =
        let
          val (codes, next) = lineAt (bytes, start)
          val* () =
            send (display, Bytes.concatHeap
              (resting :: command (U8.orb (0wx80, line)) :: Bytes.buildHeap <<(rest letter):u8>>
               :: List.map (fn code => whole (letter, code)) codes))
        in
          sendLines (display, bytes, next, lines)
        end

  fun wait milliseconds = Process.sleep (Time.fromMilliseconds milliseconds)

  (* Each call starts the display anew.  So it needs no memory of what was sent, and one that
     lost its power or took a wrong half is right again. *)
  fun show (display, words) =
    let
      val () = wait 50                  (* it may have got its power just now *)
      val* () = send (display, first)
      val () = wait 5
      val* () = send (display, second)
      val () = wait 3
      val* () = sendLines (display, String.toBytes words, 0, lines)
    in
      (* The light's wire may be held low by what it feeds. *)
      Registers.exchange (display, 1, fn room => Buffer.buildInto (room, <<last:bytes>>), fn reply =>
        case reply of
          <<wires:u8>> => if U8.orb (wires, light) = light then SOME () else NONE
        | _ => NONE)
    end

  fun explain NoAnswer = "no display answers: look at its four wires, then at its address, mostly 0x27 or 0x3F"
    | explain Bus = "the display's wires fail: one is loose or touches another"
    | explain Unexpected = "the part that answers is no such display: another part has this address"

  fun print (display, words) = Registers.wait (display, fn display => show (display, words), explain)
end
