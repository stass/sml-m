(* Grid: a picture on 25 LEDs that have five rows and five columns of pins and no pin
   each, as the micro:bit V2's.  The one of a row and a column is lit while the row's
   pin is high and the column's low, so the process scan lights one row after another,
   up to 66 times a second in all, and an eye sees the five at once. *)
structure Grid :> sig
  type picture

  (* The picture of its five rows from the top, each five characters from the left: 1
     for a lit LED and 0 for a dark one.  Anything else ends the process, or the build
     where the picture is made at the top of a program. *)
  val picture : string list -> picture

  (* Sends a picture to the process that runs scan.  Once it returns Ok the picture
     waits in that process's mailbox.  The process takes the pictures in order, and each
     round of the rows shows the last that it has taken before the first row.  So this
     one is on the LEDs a round or two later, until the next one, or never where another
     overtakes it.  Err says why it was not taken: Full, for the moment, or Closed, once
     the process has ended. *)
  val show : picture Service.service * picture -> (unit, Process.sendError) result

  (* Moves a text over the LEDs from right to left, one LED further each 150
     thousandths of a second, in the place of what they showed.  Once it returns Ok the
     text is gone and the LEDs are dark, unless another process showed a picture
     meanwhile; an empty text makes them dark for six tenths of a second.  The caller does
     nothing else until then, for up to nine tenths of a second a character.  Where the
     mailbox of the process that runs scan is full it waits for room, so it never answers
     Full; Err Closed says that this process has ended, and the text is given up.

     It has the digits, .,!?-+:/' and the letters A to Z, which it also shows for a to z.
     A space is a gap, and so is every other byte of the text, so that a letter with an
     accent is a wide one. *)
  val scroll : picture Service.service * string -> (unit, Process.sendError) result

  (* The entry of the process that lights the rows, each for three thousandths of a
     second.  It begins with a dark picture. *)
  val scan :
    { row1 : Pin.output, row2 : Pin.output, row3 : Pin.output, row4 : Pin.output,
      row5 : Pin.output, col1 : Pin.output, col2 : Pin.output, col3 : Pin.output,
      col4 : Pin.output, col5 : Pin.output }
    * picture Process.mailbox -> unit
end = struct
  val side = 5

  (* A bit for each LED, row after row; the lowest is the last one's. *)
  type picture = u32

  fun led (character, rest) =
    U32.orb (U32.shiftLeft (rest, 0w1),
      case character of #"0" => 0w0 | #"1" => 0w1 | _ => General.unreachable ())

  fun picture rows =
    if List.length rows = side andalso List.all (fn row => String.size row = side) rows
    then List.foldl led 0w0 (String.explode (String.concat rows))
    else General.unreachable ()

  fun lit (picture, y, x) =
    U32.andb (U32.shiftRight (picture, U32.fromInt (side * side - 1 - y * side - x)), 0w1) = 0w1

  val show = Service.send

  val dark : picture = 0w0

  (* The font: the characters of a sheet, and its five rows, where each character has
     five places from the left and one between it and the next. *)
  val sheets =
    [("ABCDEFGHI",
      ["01100 11100 01110 11100 11110 11110 01110 10010 11100",
       "10010 10010 10000 10010 10000 10000 10000 10010 01000",
       "11110 11100 10000 10010 11100 11100 10110 11110 01000",
       "10010 10010 10000 10010 10000 10000 10010 10010 01000",
       "10010 11100 01110 11100 11110 10000 01110 10010 11100"]),
     ("JKLMNOPQR",
      ["00110 10010 10000 10001 10001 01100 11100 01100 11100",
       "00010 10100 10000 11011 11001 10010 10010 10010 10010",
       "00010 11000 10000 10101 10101 10010 11100 10010 11100",
       "10010 10100 10000 10001 10011 10010 10000 10110 10100",
       "01100 10010 11110 10001 10001 01100 10000 01110 10010"]),
     ("STUVWXYZ0",
      ["01110 11111 10010 10001 10001 10001 10001 11110 01100",
       "10000 00100 10010 10001 10001 01010 01010 00100 10110",
       "01100 00100 10010 10001 10101 00100 00100 01000 10010",
       "00010 00100 10010 01010 11011 01010 00100 10000 11010",
       "11100 00100 01100 00100 10001 10001 00100 11110 01100"]),
     ("123456789",
      ["01000 11100 11110 10010 11110 01100 11110 01100 01100",
       "11000 00010 00010 10010 10000 10000 00010 10010 10010",
       "01000 01100 01100 11110 11100 11100 00100 01100 01110",
       "01000 10000 00010 00010 00010 10010 01000 10010 00010",
       "11100 11110 11100 00010 11100 01100 01000 01100 01100"]),
     (".,!?-+:/'",
      ["00000 00000 10000 11100 00000 00000 00000 00001 10000",
       "00000 00000 10000 00010 00000 01000 10000 00010 10000",
       "00000 00000 10000 01100 11100 11100 00000 00100 00000",
       "00000 01000 00000 00000 00000 01000 10000 01000 00000",
       "10000 10000 10000 01000 00000 00000 00000 10000 00000"])]

  val drawn =
    List.concat (List.map
      (fn (characters, rows) =>
        let fun cut i = picture (List.map (fn row => String.substring (row, 6 * i, side)) rows) in
          List.tabulate (String.size characters, fn i => (String.sub (characters, i), cut i))
        end)
      sheets)

  (* The picture of each character from ! to Z, at the left; dark for one that no sheet
     has. *)
  val first = Char.ord #"!"
  val font =
    Vector.tabulate (Char.ord #"Z" - first + 1, fn i =>
      case List.find (fn (character, _) => Char.ord character = first + i) drawn of
        SOME (_, picture) => picture
      | NONE => dark)

  fun glyphOf character =
    let val i = Char.ord (Char.toUpper character) - first in
      if i >= 0 andalso i < Vector.length font then Vector.sub (font, i) else dark
    end

  val leftFour = picture ["11110", "11110", "11110", "11110", "11110"]
  val rightColumn = picture ["00001", "00001", "00001", "00001", "00001"]

  (* A picture one LED further to the left, whose right column is dark. *)
  fun moved picture = U32.andb (U32.shiftLeft (picture, 0w1), leftFour)

  (* The left column of a picture, at the right. *)
  fun entering picture = U32.andb (U32.shiftRight (picture, 0w4), rightColumn)

  fun put (screen, picture) =
    case show (screen, picture) of
      Err Process.Full => (Process.sleep (Time.fromMilliseconds 1); put (screen, picture))
    | answer => answer

  (* Moves the columns of a glyph up to its last lit one in from the right, and then so
     many dark ones.  What the LEDs show then follows. *)
  fun enter (screen, shown, glyph, gap) =
    if glyph = dark andalso gap = 0 then Ok shown
    else
      let
        val next = U32.orb (moved shown, entering glyph)
        val* () = put (screen, next)
        val () = Process.sleep (Time.fromMilliseconds 150)
      in
        enter (screen, next, moved glyph, if glyph = dark then gap - 1 else gap)
      end

  fun scroll (screen, text) =
    let
      (* One dark column behind a character, two more for a gap, and at the end as many
         as move the last one out. *)
      fun from (shown, i) =
        if i = String.size text then enter (screen, shown, dark, side - 1)
        else
          let
            val glyph = glyphOf (String.sub (text, i))
            val* shown = enter (screen, shown, glyph, if glyph = dark then 2 else 1)
          in
            from (shown, i + 1)
          end
    in
      Result.map ignore (from (dark, 0))
    end

  (* The latest picture once the instant has come.  A message that waits is taken even
     after the instant, so a stream of them would put it off without end if the instant
     were not looked at before each. *)
  fun latest (inbox, picture, until) =
    if Time.reached until then picture
    else
      case Process.receiveBy (inbox, until) of
        SOME picture => latest (inbox, picture, until)
      | NONE => picture

  fun scan ({row1, row2, row3, row4, row5, col1, col2, col3, col4, col5}, inbox) =
    let
      val rows = Vector.fromList [row1, row2, row3, row4, row5]
      val cols = Vector.fromList [col1, col2, col3, col4, col5]

      (* A row is dark again before the columns change, so that no LED shows what is
         meant for another row. *)
      fun turn (shown, next, y) =
        if y = side then turn (next, next, 0)
        else
          let
            val row = Vector.sub (rows, y)
            val () = Vector.appi (fn (x, col) => Pin.set (col, not (lit (shown, y, x)))) cols
            val () = Pin.set (row, true)
            val next = latest (inbox, next, Time.deadline (Time.fromMilliseconds 3))
          in
            Pin.set (row, false);
            turn (shown, next, y + 1)
          end
    in
      turn (dark, dark, 0)
    end
end
