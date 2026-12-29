(* Screen: texts, bars and pictures on a small screen.  A picture is a value; showing one
   puts it on the glass in one pass, in the place of whatever was there. *)
structure Screen :> sig
  (* A rectangle of dots, each of one color. *)
  type picture

  (* Characters of one size, white on black.  Each has the printing characters of ASCII and
     the signs for degree, plus or minus, micro, squared and cubed, but for digits, which
     has the digits, the space, the signs . , : - + % and the degree sign.  A character
     that a font lacks is an empty box. *)
  type font
  val small : font     (* 5 by 8 dots *)
  val medium : font    (* 8 by 16 *)
  val large : font     (* 16 by 32 *)
  val digits : font    (* 32 by 64 *)

  (* One line of text, as high as the font also where the text is empty. *)
  val text : font * string -> picture

  (* A width, a height and a color, as Color makes it.  A size below 0 is 0. *)
  val box : int * int * u32 -> picture

  (* Rows from the top, each of 1 for a white dot and 0 for a black one, and all of one
     length: anything else is a fault. *)
  val picture : string list -> picture

  (* From left to right, the tops in one line, and from the top down, the left edges in
     one line.  Where one is shorter than another it goes on in black. *)
  val beside : picture list -> picture
  val above : picture list -> picture

  (* A field of so many dots across with the picture at its left or at its right side.
     The rest of it is black, and what does not fit is cut off at the other side. *)
  val left : int * picture -> picture
  val right : int * picture -> picture

  (* The width and the height in dots. *)
  val size : picture -> int * int

  (* The color of the dot so many from the left and so many from the top of a picture, and
     black outside it. *)
  val dot : picture * int * int -> u32

  (* A screen as it is wired, and one that was started. *)
  type panel
  type screen

  (* NoAnswer: the part did not acknowledge: the wiring, or the address.
     Bus: the bus failed, or did not end an exchange in its time.
     Unexpected: something answers and says that it is not lit: a screen that lost its
     power, or another part.
     After each of these three the screen is started again.
     RowsOfEight: this screen takes a picture only where its top and its height divide by
     eight.  Nothing was sent. *)
  datatype error = NoAnswer | Bus | Unexpected | RowsOfEight

  (* The chip SSD1306 with a glass of 128 by 64 dots of one color.  A dot is lit where its
     red, green or blue is 128 or more. *)
  val ssd1306 : I2c.device -> panel

  (* Sets the screen up, whatever an earlier program left in it, and makes it black. *)
  val start : panel -> (screen, error) result

  (* Shows a picture with its left top corner so many dots from the left and from the top
     of the glass, which is any place.  What lies on the glass is drawn, from the top down,
     and nothing beside it changes.  It waits by sleeping, so a message to the
     process that calls stays in its mailbox.  Once it returns Ok, the picture is there. *)
  val show : screen * int * int * picture -> (unit, error) result

  (* Makes the glass black. *)
  val clear : screen -> (unit, error) result

  val width : screen -> int
  val height : screen -> int

  (* What to do about an error, in a sentence. *)
  val explain : error -> string
end = struct
  type font = Spleen.font
  val small = Spleen.small
  val medium = Spleen.medium
  val large = Spleen.large
  val digits = Spleen.digits

  (* A picture has one source for each of its dots.

     Cells: cells of dots beside each other, one for each byte of codes: a code less first
     is the number of its cell in dots.  A cell is so many columns wide and cellBytes long.
     It lies there by its rows of eight from the top, and of each it has a byte for each
     column from the left, whose lowest bit is the upper dot.  The bits below the height
     are 0.
     Beside, Above: two pictures of one height, and of one width, and where the second
     begins.
     Part: the columns of a picture from one on. *)
  datatype picture =
      Box of {width : int, height : int, color : u32}
    | Cells of {width : int, height : int, dots : bytes, wide : int, cellBytes : int, first : int, codes : bytes}
    | Beside of {width : int, height : int, seam : int, left : picture, right : picture}
    | Above of {width : int, height : int, seam : int, upper : picture, lower : picture}
    | Part of {width : int, height : int, from : int, whole : picture}

  val black = 0w0 : u32
  val white = 0wxFFFFFF : u32

  fun widthOf (Box {width, ...}) = width
    | widthOf (Cells {width, ...}) = width
    | widthOf (Beside {width, ...}) = width
    | widthOf (Above {width, ...}) = width
    | widthOf (Part {width, ...}) = width
  fun heightOf (Box {height, ...}) = height
    | heightOf (Cells {height, ...}) = height
    | heightOf (Beside {height, ...}) = height
    | heightOf (Above {height, ...}) = height
    | heightOf (Part {height, ...}) = height
  fun size picture = (widthOf picture, heightOf picture)

  fun rowsOfEight height = (height + 7) div 8

  fun box (width, height, color) = Box {width = Int.max (0, width), height = Int.max (0, height), color = color}

  (* Two pictures of one height, and two of one width. *)
  fun pair (left, right) =
    let val seam = widthOf left
    in Beside {width = seam + widthOf right, height = heightOf left, seam = seam, left = left, right = right} end
  fun stack (upper, lower) =
    let val seam = heightOf upper
    in Above {width = widthOf upper, height = seam + heightOf lower, seam = seam, upper = upper, lower = lower} end

  (* The same picture, black below it or at its right up to a size. *)
  fun asHigh (picture, height) =
    let val missing = height - heightOf picture
    in if missing = 0 then picture else stack (picture, box (widthOf picture, missing, black)) end
  fun asWide (picture, width) =
    let val missing = width - widthOf picture
    in if missing = 0 then picture else pair (picture, box (missing, heightOf picture, black)) end

  (* One picture of several: neighbors are joined two by two until one is left, so the
     way to each is as short as it can be. *)
  fun joined (_, []) = box (0, 0, black)
    | joined (_, [picture]) = picture
    | joined (join, [one, another]) = join (one, another)
    | joined (join, pictures) =
        let
          fun pairs (one :: another :: rest, done) = pairs (rest, join (one, another) :: done)
            | pairs ([one], done) = List.rev (one :: done)
            | pairs ([], done) = List.rev done
        in
          joined (join, pairs (pictures, []))
        end

  fun most (measure, pictures) = List.foldl (fn (picture, most) => Int.max (measure picture, most)) 0 pictures

  fun beside pictures =
    let val height = most (heightOf, pictures)
    in joined (fn (left, right) => pair (asHigh (left, height), asHigh (right, height)), pictures) end
  fun above pictures =
    let val width = most (widthOf, pictures)
    in joined (fn (upper, lower) => stack (asWide (upper, width), asWide (lower, width)), pictures) end

  fun part (width, from, whole) = Part {width = width, height = heightOf whole, from = from, whole = whole}
  fun left (width, picture) =
    let val width = Int.max (0, width)
    in if width < widthOf picture then part (width, 0, picture) else asWide (picture, width) end
  fun right (width, picture) =
    let
      val width = Int.max (0, width)
      val missing = width - widthOf picture
    in
      if missing < 0 then part (width, ~missing, picture)
      else if missing = 0 then picture
      else pair (box (missing, heightOf picture, black), picture)
    end

  (* The start of the character of UTF-8 that has a byte. *)
  fun startOf (bytes, i) =
    let val byte = Bytes.sub (bytes, i)
    in if byte >= 0wx80 andalso byte < 0wxC0 then startOf (bytes, i - 1) else i end

  (* The codes of a text are its own bytes where each is of the font's characters from first
     to last, and otherwise the places in the font of its characters. *)
  fun text (font, words) =
    let
      val Spleen.Font {width, height, first, last, others, dots} = font
      val cellBytes = width * rowsOfEight height
      fun cells (first, codes) =
        Cells {width = Bytes.length codes * width, height = height, dots = dots, wide = width, cellBytes = cellBytes,
               first = first, codes = codes}
      val bytes = String.toBytes words
      val length = Bytes.length bytes
      fun follows i = let val code = U8.toInt (Bytes.sub (bytes, i)) in code >= first andalso code <= last end
      fun allFollow i = i = length orelse (follows i andalso allFollow (i + 1))

      val signs = String.toBytes others
      val box = Bytes.length dots div cellBytes - 1
      (* The place of the character from start to stop, which is the box's if the font lacks it. *)
      fun placeOf (start, stop) =
        let
          val character = Bytes.slice (bytes, start, stop - start)
          fun among (0, _) = box
            | among (stop, place) =
                let val start = startOf (signs, stop - 1) in
                  if Bytes.equal (Bytes.slice (signs, start, stop - start), character) then place
                  else among (start, place - 1)
                end
        in
          if follows start then U8.toInt (Bytes.sub (bytes, start)) - first else among (Bytes.length signs, box - 1)
        end
      fun places (0, done) = done
        | places (stop, done) =
            let val start = startOf (bytes, stop - 1)
            in places (start, U8.fromInt (placeOf (start, stop)) :: done) end
    in
      if allFollow 0 then cells (first, bytes) else cells (0, Bytes.fromList (places (length, [])))
    end

  (* The codes of one cell alone. *)
  val only = Bytes.buildHeap <<0w0:u8>>

  fun picture rows =
    let
      val width = case rows of [] => 0 | row :: _ => String.size row
      val height = List.length rows
      fun fits row = String.size row = width andalso List.all (fn c => c = #"0" orelse c = #"1") (String.explode row)
      val () = if List.all fits rows then () else General.unreachable ()
      (* The byte of a column of so many of the rows, whose first is worth bit. *)
      fun byte (_, [], _) = 0
        | byte (_, _, 256) = 0
        | byte (x, row :: rest, bit) = (if String.sub (row, x) = #"1" then bit else 0) + byte (x, rest, 2 * bit)
      fun eights [] = []
        | eights rows =
            List.tabulate (width, fn x => U8.fromInt (byte (x, rows, 1)))
            :: eights (if List.length rows <= 8 then [] else List.drop (rows, 8))
    in
      Cells {width = width, height = height, dots = Bytes.fromList (List.concat (eights rows)),
             wide = width, cellBytes = width * rowsOfEight height, first = 0, codes = only}
    end

  (* The place in dots of a column of cells in their first row of eight. *)
  fun columnAt (wide, cellBytes, first, codes, x) = (U8.toInt (Bytes.sub (codes, x div wide)) - first) * cellBytes + x mod wide

  fun dot (picture, x, y) =
    if x < 0 orelse y < 0 orelse x >= widthOf picture orelse y >= heightOf picture then black
    else
      case picture of
        Box {color, ...} => color
      | Cells {dots, wide, cellBytes, first, codes, ...} =>
          let val byte = Bytes.sub (dots, columnAt (wide, cellBytes, first, codes, x) + y div 8 * wide) in
            if U8.andb (U8.shiftRight (byte, U32.fromInt (y mod 8)), 0w1) = 0w0 then black else white
          end
      | Beside {seam, left, right, ...} => if x < seam then dot (left, x, y) else dot (right, x - seam, y)
      | Above {seam, upper, lower, ...} => if y < seam then dot (upper, x, y) else dot (lower, x, y - seam)
      | Part {from, whole, ...} => dot (whole, from + x, y)

  (* Drawing for a chip that takes eight dots of a column in a byte, the upper one lowest.

     Each function that puts takes the room of one exchange, and puts so many bytes into it:
     eight rows of a picture from y on, from the column x to the right. *)
  val roomBytes = 31
  val blacks = Bytes.fromList (List.tabulate (roomBytes, fn _ => 0wx00))
  val whites = Bytes.fromList (List.tabulate (roomBytes, fn _ => 0wxFF))

  fun isLit color = U32.andb (color, 0wx808080) <> 0w0

  (* The eight dots down from a place, of which some may be above the picture or below. *)
  fun byteAt (picture, x, y) : u8 =
    case picture of
      Box {height, color, ...} =>
        if isLit color then
          let
            val below = if y < 0 then U8.shiftLeft (0wxFF, U32.fromInt (~y)) else 0wxFF
          in
            if y + 8 > height then U8.andb (below, U8.shiftRight (0wxFF, U32.fromInt (y + 8 - height))) else below
          end
        else 0w0
    | Cells {dots, wide, cellBytes, first, codes, ...} =>
        let
          val top = columnAt (wide, cellBytes, first, codes, x)
          fun byte row =
            if row < 0 orelse row * wide >= cellBytes then 0w0 else Bytes.sub (dots, top + row * wide)
          val shift = U32.fromInt (y mod 8)
        in
          if shift = 0w0 then byte (y div 8)
          else U8.orb (U8.shiftRight (byte (y div 8), shift), U8.shiftLeft (byte (y div 8 + 1), 0w8 - shift))
        end
    | Beside {seam, left, right, ...} => if x < seam then byteAt (left, x, y) else byteAt (right, x - seam, y)
    | Above {seam, upper, lower, ...} =>
        if y >= seam then byteAt (lower, x, y - seam)
        else if y + 8 <= seam then byteAt (upper, x, y)
        else U8.orb (byteAt (upper, x, y), byteAt (lower, x, y - seam))
    | Part {from, whole, ...} => byteAt (whole, from + x, y)

  fun putEach (room : local Buffer.writer, picture, x, y, count) =
    if count = 0 then Ok ()
    else
      let val* () = Buffer.buildInto (room, <<(byteAt (picture, x, y)):u8>>)
      in putEach (room, picture, x + 1, y, count - 1) end

  fun put (room : local Buffer.writer, picture, x, y, count) =
    case picture of
      Box {color, ...} =>
        Buffer.buildInto (room, <<(Bytes.slice (if isLit color then whites else blacks, 0, count)):bytes>>)
    | Cells {dots, wide, cellBytes, first, codes, ...} =>
        if y mod 8 <> 0 then putEach (room, picture, x, y, count)
        else
          let
            val row = y div 8 * wide
            (* From a column within the cell of the code at a place. *)
            fun cells (place, within, count) =
              let
                val now = Int.min (count, wide - within)
                val cell = (U8.toInt (Bytes.sub (codes, place)) - first) * cellBytes
                val* () = Buffer.buildInto (room, <<(Bytes.slice (dots, cell + row + within, now)):bytes>>)
              in
                if now = count then Ok () else cells (place + 1, 0, count - now)
              end
          in
            cells (x div wide, x mod wide, count)
          end
    | Beside {seam, left, right, ...} =>
        if x >= seam then put (room, right, x - seam, y, count)
        else if x + count <= seam then put (room, left, x, y, count)
        else
          let val* () = put (room, left, x, y, seam - x)
          in put (room, right, 0, y, x + count - seam) end
    | Above {seam, upper, lower, ...} =>
        if y >= seam then put (room, lower, x, y - seam, count)
        else if y + 8 <= seam then put (room, upper, x, y, count)
        else putEach (room, picture, x, y, count)
    | Part {from, whole, ...} => put (room, whole, from + x, y, count)

  (* The rows of eight of a picture from the row y on, of each so many columns from left on:
     so many of their bytes, behind those that were sent. *)
  fun putRows (room : local Buffer.writer, picture, left, y, columns, sent, count) =
    let
      val x = sent mod columns
      val now = Int.min (count, columns - x)
      val* () = put (room, picture, left + x, y + sent div columns * 8, now)
    in
      if now = count then Ok () else putRows (room, picture, left, y, columns, sent + now, count - now)
    end

  datatype error = NoAnswer | Bus | Unexpected | RowsOfEight

  fun explain NoAnswer = "no screen answers: look at its four wires, then at its address"
    | explain Bus = "the screen's wires fail: one is loose or touches another"
    | explain Unexpected = "the screen is not lit: it lost its power, or another part has this address"
    | explain RowsOfEight =
        "this screen takes a picture only on rows of eight: put its top at row 0, 8, 16 and so on, \
        \and make it 8, 16, 24 dots high and so on; add rows of black"

  datatype screen = Screen of {width : int, height : int, draw : int * int * picture -> (unit, error) result}
  datatype panel = Panel of unit -> (screen, error) result

  fun start (Panel begin) = begin ()
  fun width (Screen {width, ...}) = width
  fun height (Screen {height, ...}) = height
  fun show (Screen {draw, ...}, x, y, picture) = draw (x, y, picture)
  fun clear (Screen {width, height, draw}) = draw (0, 0, box (width, height, black))

  (* An exchange of a run is over in less than a thousandth of a second at 400 kHz, and in
     three at 100, so a wait is a turn of the other processes and no more. *)
  fun pause () = Process.sleep (Time.fromMilliseconds 0)

  fun finish (part, take) =
    case I2c.answer (part, take) of
      Ok true => Ok ()
    | Ok false => Err Unexpected
    | Err I2c.Answer.Empty => (pause (); finish (part, take))
    | Err I2c.Answer.NoAnswer => Err NoAnswer
    | Err I2c.Answer.Timeout => Err Bus
    | Err I2c.Answer.Unavailable => Err Bus

  (* One exchange, waited for.  A bus is busy until it has let go of the last one, and
     until the outcome of that is taken: one that the program left is dropped here. *)
  fun exchange (part, wanted, send : local (local Buffer.writer -> (unit, Buffer.buildError) result), take) =
    case I2c.exchange (part, wanted, send) of
      Ok () => finish (part, take)
    | Err I2c.Exchange.Busy =>
        ( ignore (I2c.answer (part, fn _ => ()))
        ; pause ()
        ; exchange (part, wanted, send, take) )
    | Err I2c.Exchange.Unavailable => Err Bus
    | Err I2c.Exchange.TooLarge => General.unreachable ()
    | Err (I2c.Exchange.Callback _) => General.unreachable ()

  (* The first byte of an exchange with an SSD1306 says what the others are. *)
  val commands = 0wx00 : u8
  val memory = 0wx40 : u8

  fun command (part, values : local bytes) =
    region r limit 64 in
      exchange (part, 0, (fn room => Buffer.buildInto (room, <<commands:u8, values:bytes>>)) at r, fn _ => true)
    end

  (* Whether the screen says that it is lit.  One that lost its power says that it is
     not, and takes every byte all the same. *)
  fun isLitUp part =
    exchange (part, 1, fn room => Buffer.buildInto (room, <<commands:u8>>), fn reply =>
      case reply of <<status:u8>> => U8.andb (status, 0wx40) = 0w0 | _ => false)

  (* Every setting that an earlier program can have changed.  A screen may still wait for
     the values of a command that was cut off, six at the most, and takes for them what
     comes first: here a command that does nothing. *)
  val settings =
    Bytes.buildHeap <<
      0xE3:u8, 0xE3:u8, 0xE3:u8, 0xE3:u8, 0xE3:u8, 0xE3:u8,
      0xAE:u8,              (* dark, until its memory is black *)
      0xD5:u8, 0x80:u8,     (* the clock *)
      0xA8:u8, 0x3F:u8,     (* 64 rows *)
      0xD3:u8, 0x00:u8,     (* the first of them at the top *)
      0x40:u8,
      0x8D:u8, 0x14:u8,     (* the LEDs' voltage is made by the chip, from its supply *)
      0x20:u8, 0x00:u8,     (* bytes go to the right, and then to the next row of eight *)
      0xA1:u8, 0xC8:u8,     (* column 0 at the left and row 0 at the top *)
      0xDA:u8, 0x12:u8,     (* how the rows of such a panel are wired *)
      0x81:u8, 0xCF:u8,     (* the brightness *)
      0xD9:u8, 0xF1:u8,     (* the times and the level at which a dot is lit *)
      0xDB:u8, 0x20:u8,
      0xA4:u8, 0xA6:u8,     (* the memory is shown, and a 1 is a lit dot *)
      0x2E:u8>>             (* and does not move *)
  val lit = Bytes.buildHeap <<0wxAF:u8>>

  (* Draws so many columns of a picture from left and so many rows of eight from top on,
     to the glass from x and the row of eight y on. *)
  fun drawPart (part, picture, left, top, columns, rows, x, y) =
    let
      val* () =
        region r limit 64 in
          command (part, Bytes.buildIn (r, <<
            0x21:u8, (U8.fromInt x):u8, (U8.fromInt (x + columns - 1)):u8,
            0x22:u8, (U8.fromInt y):u8, (U8.fromInt (y + rows - 1)):u8>>))
        end
      val whole = columns * rows
      fun rest sent =
        if sent = whole then Ok ()
        else
          let
            val count = Int.min (roomBytes, whole - sent)
            val* () =
              region r limit 128 in
                exchange (part, 0, (fn room =>
                  let val* () = Buffer.buildInto (room, <<memory:u8>>)
                  in putRows (room, picture, left, 8 * top, columns, sent, count) end) at r, fn _ => true)
              end
          in
            rest (sent + count)
          end
    in
      rest 0
    end

  (* What lies on a glass of so many of a picture that begins at a place: how many of it
     are before the glass, and how many are on it. *)
  fun onGlass (place, length, glass) =
    if place >= glass orelse place <= ~length then (0, 0)
    else if place < 0 then (~place, Int.min (glass, length + place))
    else (0, Int.min (glass - place, length))

  fun ssd1306 part =
    let
      val width = 128
      val height = 64
      fun draw (x, y, picture) =
        if y mod 8 <> 0 orelse heightOf picture mod 8 <> 0 then Err RowsOfEight
        else
          let
            val (skipped, columns) = onGlass (x, widthOf picture, width)
            val (skippedRows, rows) = onGlass (y, heightOf picture, height)
          in
            if columns = 0 orelse rows = 0 then Ok ()
            else
              let
                val* () =
                  drawPart (part, picture, skipped, skippedRows div 8, columns, rows div 8, Int.max (0, x), Int.max (0, y) div 8)
              in
                isLitUp part
              end
          end
      fun begin () =
        let
          val* () = command (part, settings)
          val* () = drawPart (part, box (width, height, black), 0, 0, width, height div 8, 0, 0)
          val* () = command (part, lit)
          val* () = isLitUp part
        in
          Ok (Screen {width = width, height = height, draw = draw})
        end
    in
      Panel begin
    end
end
