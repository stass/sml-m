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

  (* A width, a height and paths, each a list of points: so many dots from the left and so
     many from the top.  A straight line of white dots goes from each point of a path to the
     next, both ends among them, on black, and is the same one in either direction.  A path of
     one point is a dot, and one of none is nothing.  What lies outside the picture is not
     drawn.  Points more than 46,000 dots apart, or at the ends of an int, can be a fault. *)
  val lines : int * int * (int * int) list list -> picture

  (* From left to right, the tops in one line, and from the top down, the left edges in
     one line.  Where one is shorter than another it goes on in black. *)
  val beside : picture list -> picture
  val above : picture list -> picture

  (* A field of so many dots across with the picture at its left or at its right side.
     The rest of it is black, and what does not fit is cut off at the other side. *)
  val left : int * picture -> picture
  val right : int * picture -> picture

  (* The same picture in two colors: the first for every white dot and the second for every
     black one.  A dot of another color keeps it. *)
  val colors : u32 * u32 * picture -> picture

  (* The width and the height in dots. *)
  val size : picture -> int * int

  (* The color of the dot so many from the left and so many from the top of a picture, and
     black outside it. *)
  val dot : picture * int * int -> u32

  (* A screen: the devices that it is, and the size of its glass.  What is on the glass the
     screen alone knows. *)
  type screen

  (* NoAnswer: the part did not acknowledge: the wiring, or the address.
     Bus: the bus failed, or did not end an exchange in its time.
     Unexpected: something answers and says that it is not lit: a screen that lost its
     power, or another part.  A color screen that was not started is Unexpected too.
     After each of these three the screen is started again.
     RowsOfEight: this screen takes a picture only where its top and its height divide by
     eight.  Nothing was sent. *)
  datatype error = NoAnswer | Bus | Unexpected | RowsOfEight

  (* A screen with the chip SSD1306 and a glass of 128 by 64 dots of one color.  A dot is lit
     where its red, green or blue is 128 or more.  Nothing is sent to it yet.
     A glass has one such value, since that remembers whether the screen was started: a
     second one of the same part knows nothing of what the first one did. *)
  val create : I2c.device -> screen

  (* Makes the whole glass the text, and starts the screen first where that is needed: lines
     from the top left, in letters 16 dots high, and black behind them.  On a glass of 128 by
     64 dots these are four lines of 16 characters.  A newline begins the next line, and so
     does a line that is full; what the glass has no room for is not shown.
     Where the screen does not answer, one line of the log says what to look at, and the call
     tries again each second until the text is there: nothing behind it runs before. *)
  val print : screen * string -> unit

  (* A screen with the chip ST7789 and a glass of 65,536 colors.  The chip's memory has 240
     columns and 320 rows, and this says where the glass lies in it: how many columns and
     rows it has, and how many are left of it and above it.  A turn is how many quarters of
     a circle the picture is turned clockwise on the glass, from 0 to 3, and Screen.width
     and Screen.height are those of the turned picture.  A glass that is inverted shows its
     colors wrong until the chip inverts them, and one with blueFirst has red and blue
     exchanged.
     command is the pin of the data or command line, and its line of the project file states
     end = "hold".  Nothing on these wires says that a screen is there: without one every
     answer is Ok, but for a show on one that was not started, which is Unexpected.  Print
     starts such a one, and later prints find it started.  Nor do the wires say that the
     screen lost its power: it then stays dark until a start. *)
  type glass =
    {width : int, height : int, left : int, top : int, turn : int, inverted : bool, blueFirst : bool}
  val createColor : glass * {bus : Spi.device, command : Pin.output} -> screen

  (* The glass of the LilyGO T-Deck, which is 320 dots wide and 240 high as it is held.  Its
     light is a pin of its own, and the screen is dark until a program sets that high. *)
  val tdeck : glass

  (* The 25 LEDs of the process that runs Grid.scan, by its service: a screen of 5 by 5 dots
     of one color, each lit where its red, green or blue is 128 or more.  It needs no start.
     Once a show returns Ok, all 25 wait in that process's mailbox.  It shows them within
     its next two rounds, unless a later picture overtakes them.  Unexpected says that it has ended: it is not started again, or not yet.
     The letters of Screen.print are higher than these LEDs, so a print makes them dark: a
     text is moved over them by Grid.scroll. *)
  val grid : Grid.picture Service.service -> screen

  (* A panel of color LEDs, by its strip and how many are beside each other: they count from
     the left top corner to the right, and each row goes on from the left again.  A width
     below 1, and one that leaves a row in part, is a fault.  It needs no start.  Once a show
     returns Ok, the strip has taken the whole picture for its wires, on which nothing
     answers. *)
  val panel : ColorLed.strip * int -> screen

  (* For a program that handles a failure itself: start, show and clear try once.
     Start sets the screen up, whatever an earlier program left in it, and makes it black.
     One that loses its power within the start and has it back shows random dots instead.
     What it gives is the screen that it was handed. *)
  val start : screen -> (screen, error) result

  (* Shows a picture with its left top corner so many dots from the left and from the top
     of the glass, which is any place.  What lies on the glass is drawn, and nothing
     beside it changes: a one-color screen is filled from the top down, and a color screen
     from the left.  It waits by sleeping, so a message to the process that calls stays in
     its mailbox.  Once it returns Ok, the picture is there. *)
  val show : screen * int * int * picture -> (unit, error) result

  (* A picture and where its left top corner is, in the order of Screen.show. *)
  type thing = int * int * picture

  (* One step of a moving picture.  The glass then shows these things and no others, on
     black: a later one lies over an earlier one, and the black dots of a thing are clear.  A
     thing is at any place, on each screen.  The screen is started first where that is needed.
     A frame returns no sooner than a thirtieth of a second after the frame before it did, so
     a loop that calls this turns thirty times a second.  The first frame, and one behind a
     print, a show or a clear, returns once it is drawn, which takes longer: it is the whole
     glass, and any other frame is what changed.
     Where the screen does not answer, this waits for it as print does. *)
  val frame : screen * thing list -> unit

  (* Whether the rectangles of two things share a dot. *)
  val overlap : thing * thing -> bool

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
     Inked: such cells, whose dots are ink where a bit is 1 and paper where it is 0.  In fours
     lie four dots down for each four bits, as a chip of many colors takes them.
     Beside, Above: two pictures of one height, and of one width, and where the second
     begins.
     Part: the columns of a picture from one on. *)
  datatype picture =
      Box of {width : int, height : int, color : u32}
    | Cells of {width : int, height : int, dots : bytes, wide : int, cellBytes : int, first : int, codes : bytes}
    | Inked of {width : int, height : int, ink : u32, paper : u32, fours : bytes, cells : picture}
    | Beside of {width : int, height : int, seam : int, left : picture, right : picture}
    | Above of {width : int, height : int, seam : int, upper : picture, lower : picture}
    | Part of {width : int, height : int, from : int, whole : picture}

  val black = 0w0 : u32
  val white = 0wxFFFFFF : u32

  fun widthOf (Box {width, ...}) = width
    | widthOf (Cells {width, ...}) = width
    | widthOf (Inked {width, ...}) = width
    | widthOf (Beside {width, ...}) = width
    | widthOf (Above {width, ...}) = width
    | widthOf (Part {width, ...}) = width
  fun heightOf (Box {height, ...}) = height
    | heightOf (Cells {height, ...}) = height
    | heightOf (Inked {height, ...}) = height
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

  (* Whether a byte of UTF-8 is behind the first one of a character. *)
  fun goesOn (bytes, i) = let val byte = Bytes.sub (bytes, i) in byte >= 0wx80 andalso byte < 0wxC0 end

  (* The start of the character that has a byte. *)
  fun startOf (bytes, i) = if goesOn (bytes, i) then startOf (bytes, i - 1) else i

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

  (* A picture of one cell, which has these dots. *)
  fun dotted (width, height, dots) =
    Cells {width = width, height = height, dots = dots, wide = width, cellBytes = width * rowsOfEight height,
           first = 0, codes = only}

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
      dotted (width, height, Bytes.fromList (List.concat (eights rows)))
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
      | Inked {ink, paper, cells, ...} => if dot (cells, x, y) = white then ink else paper
      | Beside {seam, left, right, ...} => if x < seam then dot (left, x, y) else dot (right, x - seam, y)
      | Above {seam, upper, lower, ...} => if y < seam then dot (upper, x, y) else dot (lower, x, y - seam)
      | Part {from, whole, ...} => dot (whole, from + x, y)

  (* A color as a chip of many takes it: five bits of red, six of green and five of blue. *)
  fun bitsOf color =
    let fun bits (right, mask) = U32.andb (U32.shiftRight (color, right), mask)
    in U16.fromInt (U32.toInt (U32.orb (bits (0w8, 0wxF800), U32.orb (bits (0w5, 0wx07E0), bits (0w3, 0wx001F))))) end

  (* Four dots down in two colors for each four bits, the lowest of them on top. *)
  fun foursOf (ink, paper) =
    let
      val ink = bitsOf ink and paper = bitsOf paper
      val twos = Bytes.buildHeap <<paper:u16, paper:u16, ink:u16, paper:u16, paper:u16, ink:u16, ink:u16, ink:u16>>
      fun two bits = Bytes.slice (twos, 4 * bits, 4)
      fun from 16 = []
        | from bits = two (bits mod 4) :: two (bits div 4) :: from (bits + 1)
    in
      Bytes.concatHeap (from 0)
    end

  fun colors (ink, paper, picture) =
    let
      fun taken color = if color = white then ink else if color = black then paper else color
      val fours = foursOf (ink, paper)
      fun within picture =
        case picture of
          Box {width, height, color} => Box {width = width, height = height, color = taken color}
        | Cells {width, height, ...} => Inked {width = width, height = height, ink = ink, paper = paper, fours = fours, cells = picture}
        | Inked {width, height, ink = oldInk, paper = oldPaper, fours, cells} =>
            let
              val ink = taken oldInk and paper = taken oldPaper
              val fours = if ink = oldInk andalso paper = oldPaper then fours else foursOf (ink, paper)
            in
              Inked {width = width, height = height, ink = ink, paper = paper, fours = fours, cells = cells}
            end
        | Beside {width, height, seam, left, right} =>
            Beside {width = width, height = height, seam = seam, left = within left, right = within right}
        | Above {width, height, seam, upper, lower} =>
            Above {width = width, height = height, seam = seam, upper = within upper, lower = within lower}
        | Part {width, height, from, whole} => Part {width = width, height = height, from = from, whole = within whole}
    in
      within picture
    end

  (* Drawing for a chip that takes eight dots of a column in a byte, the upper one lowest.

     Each function that puts takes the room of one exchange, and puts so many bytes into it:
     eight rows of a picture from y on, from the column x to the right. *)
  val roomBytes = 31
  val blacks = Bytes.fromList (List.tabulate (roomBytes, fn _ => 0wx00))
  val whites = Bytes.fromList (List.tabulate (roomBytes, fn _ => 0wxFF))

  fun isLit color = U32.andb (color, 0wx808080) <> 0w0

  (* Of the eight dots down from a row those that are within so many rows. *)
  fun inside (height, y) : u8 =
    let
      val below = if y < 0 then U8.shiftLeft (0wxFF, U32.fromInt (~y)) else 0wxFF
    in
      if y > height - 8 then U8.andb (below, U8.shiftRight (0wxFF, U32.fromInt (8 - (height - y)))) else below
    end

  (* The eight dots down from a place, of which some may be above the picture or below. *)
  fun byteAt (picture, x, y) : u8 =
    case picture of
      Box {height, color, ...} => if isLit color then inside (height, y) else 0w0
    | Inked {height, ink, paper, cells, ...} =>
        let
          val all = inside (height, y)
          val inked = byteAt (cells, x, y)
        in
          U8.orb (if isLit ink then inked else 0w0, if isLit paper then U8.xorb (all, inked) else 0w0)
        end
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
        else if y <= seam - 8 then byteAt (upper, x, y)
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
    | Inked {ink, paper, cells, ...} =>
        if isLit ink andalso not (isLit paper) then put (room, cells, x, y, count) else putEach (room, picture, x, y, count)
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

  (* The dots of lines.

     Lit are bytes of a cell that have a white dot, each with its place.  Passed are those up
     to the last one that was lit, the nearest first, and coming are those behind it, the
     nearest first too.  A line goes from dot to dot, so the next byte is seldom far; between
     dots that are far apart every lit byte is passed. *)
  fun lighted (place, bit, passed, coming) =
    case passed of
      (lit as (spot, byte)) :: rest =>
        if spot < place then onward (place, bit, passed, coming)
        else if spot = place then ((spot, U8.orb (byte, bit)) :: rest, coming)
        else lighted (place, bit, rest, lit :: coming)
    | [] => onward (place, bit, passed, coming)
  and onward (place, bit, passed, coming) =
    case coming of
      (lit as (spot, _)) :: rest =>
        if spot > place then ((place, bit) :: passed, coming) else lighted (place, bit, lit :: passed, rest)
    | [] => ((place, bit) :: passed, coming)

  (* The bytes of a cell up to a place, with those that are lit, the last first, and black
     between them.  Behind that place stand a run of bytes and then the parts. *)
  fun filled (stop, lit, run, parts) =
    let
      fun dark (count, parts) =
        if count <= roomBytes then Bytes.slice (blacks, 0, count) :: parts else dark (count - roomBytes, blacks :: parts)
    in
      case lit of
        [] => Bytes.concatHeap (dark (stop, Bytes.fromList run :: parts))
      | (spot, byte) :: rest =>
          if spot = stop - 1 then filled (spot, rest, byte :: run, parts)
          else filled (spot, rest, [byte], dark (stop - spot - 1, Bytes.fromList run :: parts))
    end

  fun lines (width, height, paths) =
    let
      val width = Int.max (0, width)
      val height = Int.max (0, height)
      fun light (x, y, (passed, coming)) =
        if x < 0 orelse y < 0 orelse x >= width orelse y >= height then (passed, coming)
        else lighted (y div 8 * width + x, U8.shiftLeft (0w1, U32.fromInt (y mod 8)), passed, coming)
      (* The dots behind the first point of a line.  Along its longer side it has one at each
         place, of which only those inside the picture are gone through, and beside that the
         one nearest to the line, of two as near the lower one or the one to the right. *)
      fun line ((x, y), (toX, toY), lit) =
        let
          fun along (isFlat, from, to, aside, rise, most) =
            let
              val long = Int.abs (to - from)
              val rise = if to < from then ~rise else rise
              fun dots (_, _, 0, lit) = lit
                | dots (place, step, left, lit) =
                    let val beside = aside + ((place - from) * rise + long div 2) div long
                    in dots (place + step, step, left - 1, if isFlat then light (place, beside, lit) else light (beside, place, lit)) end
              val first = if to < from then Int.min (from, most) - 1 else Int.max (~1, from) + 1
              val count = if to < from then first + 1 - Int.max (0, to) else Int.min (most - 1, to) + 1 - first
            in
              dots (first, if to < from then ~1 else 1, Int.max (0, count), lit)
            end
          val right = toX - x and down = toY - y
        in
          if Int.abs right >= Int.abs down then along (true, x, toX, y, down, width) else along (false, y, toY, x, right, height)
        end
      fun path ([], lit) = lit
        | path ((x, y) :: rest, lit) =
            #2 (List.foldl (fn (to, (from, lit)) => (to, line (from, to, lit))) ((x, y), light (x, y, lit)) rest)
      val (passed, coming) = List.foldl path ([], []) paths
    in
      dotted (width, height, filled (width * rowsOfEight height, List.revAppend (coming, passed), [], []))
    end

  (* Drawing for a chip that takes a dot in two bytes, down each column and then the next.

     Each function that puts takes the room of one exchange, and puts so many dots of the
     rows from top to bottom of a picture into it, from the place x, y on: down to bottom,
     and then from top on in the column to the right.  In fours are the runs of the colors
     that cells are drawn in. *)
  val roomDots = 128
  val blackDots = Bytes.fromList (List.tabulate (2 * roomDots, fn _ => 0wx00))
  val whiteDots = Bytes.fromList (List.tabulate (2 * roomDots, fn _ => 0wxFF))
  val whiteOnBlack = foursOf (white, black)

  fun putBox (room : local Buffer.writer, color, count) =
    if color = black then Buffer.buildInto (room, <<(Bytes.slice (blackDots, 0, 2 * count)):bytes>>)
    else if color = white then Buffer.buildInto (room, <<(Bytes.slice (whiteDots, 0, 2 * count)):bytes>>)
    else
      let
        val dot = bitsOf color
      in
        region r limit 128 in
          let
            val eight = Bytes.buildIn (r, <<dot:u16, dot:u16, dot:u16, dot:u16, dot:u16, dot:u16, dot:u16, dot:u16>>)
            fun fill count =
              if count > 64 then
                let val* () = Buffer.buildInto (room, <<eight:bytes, eight:bytes, eight:bytes, eight:bytes, eight:bytes, eight:bytes, eight:bytes, eight:bytes>>)
                in fill (count - 64) end
              else if count > 8 then
                let val* () = Buffer.buildInto (room, <<eight:bytes>>)
                in fill (count - 8) end
              else Buffer.buildInto (room, <<(Bytes.slice (eight, 0, 2 * count)):bytes>>)
          in
            fill count
          end
        end
      end

  fun putDots (room : local Buffer.writer, picture, fours, top, bottom, x, y, count) =
    case picture of
      Box {color, ...} => putBox (room, color, count)
    | Cells {dots, wide, cellBytes, first, codes, ...} =>
        let
          (* The place in fours of the upper half of the eight dots in a byte, and of the lower. *)
          fun upper place = U8.toInt (U8.andb (U8.shiftLeft (Bytes.sub (dots, place), 0w3), 0wx78))
          fun lower place = U8.toInt (U8.andb (U8.shiftRight (Bytes.sub (dots, place), 0w1), 0wx78))
          (* So many bytes of a column down from a place. *)
          fun bytes (place, count) =
            if count = 0 then Ok ()
            else if count = 1 then
              Buffer.buildInto (room, <<(Bytes.slice (fours, upper place, 8)):bytes, (Bytes.slice (fours, lower place, 8)):bytes>>)
            else
              let
                val next = place + wide
                val* () =
                  Buffer.buildInto (room,
                    <<(Bytes.slice (fours, upper place, 8)):bytes, (Bytes.slice (fours, lower place, 8)):bytes,
                      (Bytes.slice (fours, upper next, 8)):bytes, (Bytes.slice (fours, lower next, 8)):bytes>>)
              in
                bytes (next + wide, count - 2)
              end
          (* So many dots down from the row y of a column whose first byte is at a place, at
             most four in a piece. *)
          fun pieces (column, y, count) =
            if count = 0 then Ok ()
            else
              let
                val place = column + y div 8 * wide
                val within = y mod 4
                val now = Int.min (4 - within, count)
                val* () = Buffer.buildInto (room, <<(Bytes.slice (fours, (if y mod 8 < 4 then upper place else lower place) + 2 * within, 2 * now)):bytes>>)
              in
                pieces (column, y + now, count - now)
              end
          fun columns (x, y, count) =
            let
              val now = Int.min (count, bottom - y)
              val column = columnAt (wide, cellBytes, first, codes, x)
              val* () =
                if y mod 8 = 0 andalso now mod 8 = 0 then bytes (column + y div 8 * wide, now div 8)
                else pieces (column, y, now)
            in
              if now = count then Ok () else columns (x + 1, top, count - now)
            end
        in
          columns (x, y, count)
        end
    | Inked {fours, cells, ...} => putDots (room, cells, fours, top, bottom, x, y, count)
    | Beside {seam, left, right, ...} =>
        if x >= seam then putDots (room, right, fours, top, bottom, x - seam, y, count)
        else if seam - x >= count then putDots (room, left, fours, top, bottom, x, y, count)
        else
          let val ofLeft = (seam - x) * (bottom - top) - (y - top) in
            if count <= ofLeft then putDots (room, left, fours, top, bottom, x, y, count)
            else
              let val* () = putDots (room, left, fours, top, bottom, x, y, ofLeft)
              in putDots (room, right, fours, top, bottom, 0, top, count - ofLeft) end
          end
    | Above {seam, upper, lower, ...} =>
        if bottom <= seam then putDots (room, upper, fours, top, bottom, x, y, count)
        else if top >= seam then putDots (room, lower, fours, top - seam, bottom - seam, x, y - seam, count)
        else
          let
            (* The rest of one column in the one part or in the other, and then on. *)
            fun across (x, y, count) =
              let
                val stop = if y < seam then seam else bottom
                val now = Int.min (count, stop - y)
                val* () =
                  if y < seam then putDots (room, upper, fours, top, seam, x, y, now)
                  else putDots (room, lower, fours, 0, bottom - seam, x, y - seam, now)
              in
                if now = count then Ok () else if y < seam then across (x, seam, count - now) else across (x + 1, top, count - now)
              end
          in
            across (x, y, count)
          end
    | Part {from, whole, ...} => putDots (room, whole, fours, top, bottom, from + x, y, count)

  (* The dots of one column alone. *)
  fun putDown (room : local Buffer.writer, picture, x, y, count) =
    putDots (room, picture, whiteOnBlack, y, y + count, x, y, count)

  type thing = int * int * picture

  (* Whether two runs of places share one.  A place and a length are added only where the
     place is before 0, and two places are taken from each other only where neither is. *)
  fun meet (place, length, other, otherLength) =
    let fun within (later, place, length) = if place < 0 then later < place + length else later - place < length
    in
      length > 0 andalso otherLength > 0
      andalso (if place <= other then within (other, place, length) else within (place, other, otherLength))
    end
  fun overlap ((x, y, picture) : thing, (otherX, otherY, other) : thing) =
    meet (x, widthOf picture, otherX, widthOf other) andalso meet (y, heightOf picture, otherY, heightOf other)

  (* Things over one another, for either chip.

     A dot is that of the last thing whose own dot there is not black.  Of a layer, which is a
     thing to draw, is known how wide and high its picture is, which each run asks, whether it is
     black and white alone, and whether each color in it is black or lit. *)
  type layer = {left : int, top : int, width : int, height : int, picture : picture, plain : bool, bright : bool}

  fun isMadeOf (isTaken : u32 -> bool, picture) =
    case picture of
      Box {color, ...} => isTaken color
    | Cells _ => true
    | Inked {ink, paper, ...} => isTaken ink andalso isTaken paper
    | Beside {left, right, ...} => isMadeOf (isTaken, left) andalso isMadeOf (isTaken, right)
    | Above {upper, lower, ...} => isMadeOf (isTaken, upper) andalso isMadeOf (isTaken, lower)
    | Part {whole, ...} => isMadeOf (isTaken, whole)

  fun layer ((left, top, picture) : thing) : layer =
    { left = left, top = top, width = widthOf picture, height = heightOf picture, picture = picture
    , plain = isMadeOf (fn color => color = black orelse color = white, picture)
    , bright = isMadeOf (fn color => color = black orelse isLit color, picture) }

  (* A run of places goes down, a dot each, or to the right, eight dots down each.  A layer
     that has dots in the first of them is seen from a place x, y in its own picture on, where
     y may be some dots above it. *)
  type seen = {x : int, y : int, picture : picture, plain : bool, bright : bool}

  (* The layers that have dots in the first place of a run, the uppermost first, and for how
     many places they stay the same ones.  Below a box that is not black nothing is seen, and
     a black one is not seen itself. *)
  fun covering (layers, isDown, x, y, count) =
    List.foldl (fn ({left, top, width, height, picture, plain, bright} : layer, (found, count)) =>
        let
          val (first, length, place) = if isDown then (top, height, y) else (left, width, x)
          val isAside =
            if isDown then left > x orelse left <= x - width else top >= y + 8 orelse top <= y - height
        in
          if isAside orelse first <= place - length then (found, count)
          else if first > place then (found, Int.min (count, first - place))
          else
            let
              val down = y - top
              val layer = {x = x - left, y = down, picture = picture, plain = plain, bright = bright} : seen
              val found =
                case picture of
                  Box {color, ...} =>
                    if color = black then found
                    else if isDown orelse (down >= 0 andalso down <= height - 8) then [layer]
                    else layer :: found
                | _ => layer :: found
            in
              (found, Int.min (count, first - place + length))
            end
        end) ([], count) layers

  (* The dots of so many bytes over one another, each eight dots down from the last one or
     beside it.  The last byte of a run down can have dots behind the run's end. *)
  fun bitsOver (found, isDown, count) =
    Bytes.fromList (List.tabulate (count, fn i =>
      List.foldl (fn ({x, y, picture, ...} : seen, byte) =>
          U8.orb (byte, if isDown then byteAt (picture, x, y + 8 * i) else byteAt (picture, x + i, y)))
        0wx00 found))

  (* So many dots down, a box for each that begins another color. *)
  fun dotsOver (found, count) =
    let
      fun colorOf ([] : seen list, _) = black
        | colorOf ({x, y, picture, ...} :: below, i) =
            let val color = if y >= heightOf picture - i then black else dot (picture, x, y + i)
            in if color = black then colorOf (below, i) else color end
      (* From a dot of a color on.  What the search for the end of that color finds behind it is
         where the next box begins. *)
      fun boxes (i, color) =
        let
          fun next i =
            if i = count then (i, black)
            else let val found = colorOf (found, i) in if found = color then next (i + 1) else (i, found) end
          val (stop, another) = next (i + 1)
        in
          box (1, stop - i, color) :: (if stop = count then [] else boxes (stop, another))
        end
    in
      above (boxes (0, colorOf (found, 0)))
    end

  (* What to put for a run, from which place in it, and for how much of the run.  One layer
     goes as its picture does.  Bits say all where each dot that is not black is white, and to
     the right, for a chip of one color, where each is lit or there is one layer: then a dot
     is white where any layer has it so.  Else the colors are looked at dot by dot, eight dots
     down at a time. *)
  fun pieceOf (found : seen list, isDown, same) =
    let
      fun bits () =
        let val (width, height, bytes) = if isDown then (1, same, rowsOfEight same) else (same, 8, same) in
          (Cells {width = width, height = height, dots = bitsOver (found, isDown, bytes), wide = width,
                  cellBytes = bytes, first = 0, codes = only}, 0, 0, same)
        end
    in
      case found of
        [] => (box (0, 0, black), 0, 0, same)
      | [{x, y, picture, ...}] =>
          if isDown orelse (y >= 0 andalso y <= heightOf picture - 8) then (picture, x, y, same) else bits ()
      | _ =>
          if List.all (fn {plain, bright, ...} => if isDown then plain else bright) found then bits ()
          else if isDown then let val count = Int.min (same, 8) in (dotsOver (found, count), 0, 0, count) end
          else (dotsOver (found, 8), 0, 0, 1)
    end

  (* How a chip puts a run of one picture, from a place in the picture on. *)
  type putting = local Buffer.writer * picture * int * int * int -> (unit, Buffer.buildError) result

  (* Puts so many places of a rectangle, from x, y on, into the room of an exchange, by the
     put of its chip: down each column and then the next, or along each row of eight and then
     the next, where an x past the last column is one of a later row. *)
  type laying = putting * local Buffer.writer * int * int * int -> (unit, Buffer.buildError) result

  datatype error = NoAnswer | Bus | Unexpected | RowsOfEight

  fun explain NoAnswer = "no screen answers: look at its four wires, then at its address"
    | explain Bus = "the screen's wires fail: one is loose or touches another"
    | explain Unexpected = "the screen is not lit: it lost its power, another part has this address, or Grid.scan ended"
    | explain RowsOfEight =
        "this screen takes a picture only on rows of eight: put its top at row 0, 8, 16 and so on, \
        \and make it 8, 16, 24 dots high and so on; add rows of black"

  (* What is known of a screen from what was sent to it.
     Unknown: nothing, since nothing started it or something failed behind its start.
     Lit: it was started, and all that was sent since then has arrived.
     Shows: the same, and the glass shows the things of a frame and no others.  What it holds
     is the next frame: it takes the next things, draws what differs, and returns when its
     instant has come.  So a program without frames has a word for them and none of their code. *)
  datatype mark = Unknown | Lit | Shows of thing list -> (unit, error) result

  (* A rectangle of the glass: its left top corner, and how wide and high it is. *)
  type place = {left : int, top : int, across : int, down : int}

  (* Gives the LEDs of a rectangle their colors, which nobody sees yet.  It asks for each run
     down a column, from a place in the rectangle on and of so many dots at most, what to put
     there: a picture, from which place in it, and for how many dots. *)
  type lighting = place * local (int * int * int -> picture * int * int * int) -> unit

  (* How a screen takes what is drawn.
     Eight: its rows of eight, each exchange to be seen at once.
     Any: the same at any place, down each column.
     Whole: the LEDs of a place, which light puts, and behind the last place handOver gives all
     of them to what shows them.  That may forget them, and then each frame hands them over. *)
  datatype way = Eight | Any | Whole of {light : lighting, handOver : unit -> (unit, error) result, forgets : bool}

  (* What each chip does its own way: begin sets the screen up and makes it black, and draw
     shows a picture.  A chip that tells whether it is lit is asked that by both, and draw
     goes by the mark for one that does not. *)
  datatype screen =
    Screen of
      { width : int, height : int, mark : mark ref, way : way
      , draw : screen * int * int * picture * laying option -> (unit, error) result
      , begin : screen -> (unit, error) result }

  fun width (Screen {width, ...}) = width
  fun height (Screen {height, ...}) = height

  (* What is known of a screen, of which this was known, behind exchanges with this outcome.
     A picture that arrived says nothing of how a screen is set that nothing started; and it
     may be no thing of a frame, so the glass no longer shows those alone. *)
  fun settled (Screen {mark, ...}, known, outcome) =
    ( case outcome of
        Ok () => (case known of Unknown => () | _ => mark := Lit)
      | Err _ => mark := Unknown
    ; outcome )

  fun start (screen as Screen {mark, begin, ...}) =
    ( mark := Lit
    ; case begin screen of
        Ok () => Ok screen
      | Err error => (mark := Unknown; Err error) )

  fun show (screen as Screen {draw, ...}, x, y, picture) = draw (screen, x, y, picture, NONE)

  (* Makes a rectangle of the glass, so wide and high from left, top on, what is there of the
     things, a later one over an earlier one, and black where none is.  The rectangle lies on
     the glass and has a dot.  The screen takes so many rows at a time, and one that takes any
     goes down each column. *)
  fun lay (screen as Screen {draw, way, ...}, rows, left, top, width, height, things) =
    let
      val ground = box (width, height, black)
      val layers =
        List.mapPartial (fn thing => if overlap (thing, (left, top, ground)) then SOME (layer thing) else NONE) things
      val isDown = rows = 1
      (* What to put from a place in the rectangle on, for so many places at most. *)
      fun piece (x, y, most) =
        let val (found, same) = covering (layers, isDown, left + x, top + y, most)
        in pieceOf (found, isDown, same) end
      fun laid (put : putting, room : local Buffer.writer, x, y, count) =
        let
          val (x, y) =
            if not isDown then (x mod width, y + x div width * 8) else if y = height then (x + 1, 0) else (x, y)
          val (picture, right, down, now) = piece (x, y, Int.min (count, if isDown then height - y else width - x))
          val* () = put (room, picture, right, down, now)
        in
          if now = count then Ok ()
          else if isDown then laid (put, room, x, y + now, count - now)
          else laid (put, room, x + now, y, count - now)
        end
    in
      case way of
        Whole {light, ...} => Ok (light ({left = left, top = top, across = width, down = height}, piece))
      | _ => draw (screen, left, top, ground, case layers of [] => NONE | _ => SOME laid)
    end

  fun clear (screen as Screen {width, height, ...}) = show (screen, 0, 0, box (width, height, black))

  (* An exchange of a run is over in less than a thousandth of a second at 400 kHz, and in
     three at 100, so a wait is a turn of the other processes and no more. *)
  fun pause () = Process.sleep (Time.fromMilliseconds 0)

  fun finish (device, take) =
    case I2c.answer (device, take) of
      Ok true => Ok ()
    | Ok false => Err Unexpected
    | Err I2c.Answer.Empty => (pause (); finish (device, take))
    | Err I2c.Answer.NoAnswer => Err NoAnswer
    | Err I2c.Answer.Timeout => Err Bus
    | Err I2c.Answer.Unavailable => Err Bus

  (* One exchange, waited for.  A bus is busy until it has let go of the last one, and
     until the outcome of that is taken: one that the program left is dropped here. *)
  fun exchange (device, wanted, send : local (local Buffer.writer -> (unit, Buffer.buildError) result), take) =
    case I2c.exchange (device, wanted, send) of
      Ok () => finish (device, take)
    | Err I2c.Exchange.Busy =>
        ( ignore (I2c.answer (device, fn _ => ()))
        ; pause ()
        ; exchange (device, wanted, send, take) )
    | Err I2c.Exchange.Unavailable => Err Bus
    | Err I2c.Exchange.TooLarge => General.unreachable ()
    | Err (I2c.Exchange.Callback _) => General.unreachable ()

  (* The first byte of an exchange with an SSD1306 says what the others are. *)
  val commands = 0wx00 : u8
  val memory = 0wx40 : u8

  fun command (device, values : local bytes) =
    region r limit 64 in
      exchange (device, 0, (fn room => Buffer.buildInto (room, <<commands:u8, values:bytes>>)) at r, fn _ => true)
    end

  (* Whether the screen says that it is lit.  One that lost its power says that it is
     not, and takes every byte all the same. *)
  fun isLitUp device = exchange (device, 1, fn room => Buffer.buildInto (room, <<commands:u8>>), fn reply =>
      case reply of <<status:u8>> => U8.andb (status, 0wx40) = 0w0 | _ => false)

  (* A screen may still wait for the values of a command that was cut off, six at the most,
     and takes for them what comes first: here commands that do nothing. *)
  val nothing =
    Bytes.buildHeap <<
      0xE3:u8, 0xE3:u8, 0xE3:u8, 0xE3:u8, 0xE3:u8, 0xE3:u8>>

  (* How the memory is shown: what an earlier program or a loss of power can have changed. *)
  val howShown =
    Bytes.buildHeap <<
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
      0xA4:u8, 0xA6:u8>>    (* the memory is shown, and a 1 is a lit dot *)

  (* Dark, until the memory is black, and a picture that does not move.  The word for that
     goes out here alone: behind it the chip wants its memory written anew. *)
  val settings = Bytes.buildHeap <<nothing:bytes, 0xAE:u8, howShown:bytes, 0x2E:u8>>

  (* The settings go out once more with the word that lights the screen: one that lost its
     power behind the first time would else be lit without them, and say no more than that
     it is lit. *)
  val lit = Bytes.buildHeap <<howShown:bytes, 0xAF:u8>>

  (* Draws so many columns of a picture from left on and so many rows of eight from the row top
     on, to the glass from x and the row of eight y on.
     The order of the bytes is said first, since another program can have left a lit screen
     that keeps to one row of eight.  Where such a command was cut off behind any byte, the
     screen takes these two for the values that it waits for, two at the most, and what they
     make of it is said anew right behind them. *)
  fun drawPart (device, picture, over, left, top, columns, rows, x, y) =
    let
      val* () =
        region r limit 64 in
          command (device, Bytes.buildIn (r, <<
            0x20:u8, 0x00:u8, 0x21:u8, (U8.fromInt x):u8, (U8.fromInt (x + columns - 1)):u8,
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
                exchange (device, 0, (fn room =>
                  let val* () = Buffer.buildInto (room, <<memory:u8>>)
                  in
                    case over of
                      NONE => putRows (room, picture, left, top, columns, sent, count)
                    | SOME (laid : laying) => laid (put, room, sent, 0, count)
                  end) at r, fn _ => true)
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

  (* The glass of an SSD1306. *)
  val oledWidth = 128
  val oledHeight = 64

  fun drawOled (screen as Screen {mark, ...}, device, x, y, picture, over) =
    if y mod 8 <> 0 orelse heightOf picture mod 8 <> 0 then Err RowsOfEight
    else
      let
        val (skipped, columns) = onGlass (x, widthOf picture, oledWidth)
        val (skippedRows, rows) = onGlass (y, heightOf picture, oledHeight)
      in
        if columns = 0 orelse rows = 0 then Ok ()
        else
          settled
            ( screen
            , !mark
            , let
                val* () =
                  drawPart (device, picture, over, skipped, skippedRows, columns, rows div 8, Int.max (0, x), Int.max (0, y) div 8)
              in
                isLitUp device
              end )
      end

  fun startOled device =
    let
      val* () = command (device, settings)
      val* () = drawPart (device, box (oledWidth, oledHeight, black), NONE, 0, 0, oledWidth, oledHeight div 8, 0, 0)
      val* () = command (device, lit)
    in
      isLitUp device
    end

  fun create device =
    let
      fun draw (screen, x, y, picture, over) = drawOled (screen, device, x, y, picture, over)
      fun begin _ = startOled device
    in
      Screen {width = oledWidth, height = oledHeight, mark = ref Unknown, way = Eight, draw = draw, begin = begin}
    end

  (* An ST7789 is told by the level of a line whether an exchange is a command, by a low
     one, or the numbers that belong to the last command.  Nothing is on the wires while a
     room is lent, so the line changes there and under no byte.  A command, whatever came
     before it, is the end of the last one. *)
  fun ended bus =
    case Spi.answer (bus, fn _ => ()) of
      Ok () => Ok ()
    | Err Spi.Answer.Empty => (pause (); ended bus)
    | Err Spi.Answer.Unavailable => Err Bus

  fun transfer (devices as {bus, command}, isCommand, send : local (local Buffer.writer -> (unit, Buffer.buildError) result)) =
    let
      val sent =
        region r limit 64 in
          Spi.exchange (bus, 0, (fn room => (Pin.set (command, not isCommand); send room)) at r)
        end
    in
      case sent of
        Ok () => ended bus
      | Err Spi.Exchange.Busy =>
          ( ignore (Spi.answer (bus, fn _ => ()))
          ; pause ()
          ; transfer (devices, isCommand, send) )
      | Err Spi.Exchange.TooLarge => General.unreachable ()
      | Err (Spi.Exchange.Callback _) => General.unreachable ()
    end

  fun tell (devices, byte : u8) =
    region r limit 64 in
      transfer (devices, true, (fn room => Buffer.buildInto (room, <<byte:u8>>)) at r)
    end
  fun tellWith (devices, byte, numbers : local bytes) =
    let val* () = tell (devices, byte) in
      region r limit 64 in
        transfer (devices, false, (fn room => Buffer.buildInto (room, <<numbers:bytes>>)) at r)
      end
    end

  (* The first and the last of so many places of the chip's memory. *)
  fun span (devices, byte, first, count) =
    region r limit 64 in
      tellWith (devices, byte, Bytes.buildIn (r, <<(U16.fromInt first):u16, (U16.fromInt (first + count - 1)):u16>>))
    end

  (* Draws so many columns and rows of a picture from the column left and the row top on.
     The first column goes to so many a place of the chip's memory along the glass, and the
     first row to so many a place down it. *)
  fun drawDots (devices, picture, over, left, top, columns, rows, along, down) =
    let
      val* () = span (devices, 0wx2A, down, rows)
      val* () = span (devices, 0wx2B, along, columns)
      val* () = tell (devices, 0wx2C)
      val bottom = top + rows
      fun rest (_, _, 0) = Ok ()
        | rest (x, y, missing) =
            let
              val count = Int.min (roomDots, missing)
              val* () =
                region r limit 128 in
                  transfer (devices, false, (fn room =>
                    case over of
                      NONE => putDots (room, picture, whiteOnBlack, top, bottom, x, y, count)
                    | SOME (laid : laying) => laid (putDown, room, x, y, count)) at r)
                end
              val passed = y - top + count
            in
              rest (x + passed div rows, top + passed mod rows, missing - count)
            end
    in
      rest (left, top, columns * rows)
    end

  type glass =
    {width : int, height : int, left : int, top : int, turn : int, inverted : bool, blueFirst : bool}

  (* As the board's maker has it, and as a T-Deck Plus shows it. *)
  val tdeck =
    {width = 240, height = 320, left = 0, top = 0, turn = 1, inverted = true, blueFirst = false}

  (* The chip's memory. *)
  val chipWidth = 240
  val chipHeight = 320

  fun createColor ({width, height, left, top, turn, inverted, blueFirst} : glass, devices) =
    let
      fun fits (place, length, all) = place >= 0 andalso length > 0 andalso length <= all andalso place <= all - length
      val () =
        if fits (left, width, chipWidth) andalso fits (top, height, chipHeight) andalso turn >= 0 andalso turn <= 3 then ()
        else General.unreachable ()

      (* The order in which the chip counts through its memory.  It always goes down a
         column of the picture first, which is a row of the memory where the sides are
         exchanged, and it may begin at the right or at the bottom. *)
      val (order, isExchanged, fromRight, fromBottom) =
        case turn of
          0 => (0wx20, false, false, false)
        | 1 => (0wx40, true, true, false)
        | 2 => (0wxE0, false, true, true)
        | _ => (0wx80, true, false, true)
      (* The glass's first column and its first row, from the end where the chip begins. *)
      val column = if fromRight then chipWidth - left - width else left
      val row = if fromBottom then chipHeight - top - height else top
      val (across, high, firstAlong, firstDown) =
        if isExchanged then (height, width, row, column) else (width, height, column, row)

      fun draw (screen as Screen {mark, ...}, x, y, picture, over) =
        let
          val (skipped, columns) = onGlass (x, widthOf picture, across)
          val (skippedRows, rows) = onGlass (y, heightOf picture, high)
        in
          case !mark of
            Unknown => Err Unexpected
          | _ =>
              if columns = 0 orelse rows = 0 then Ok ()
              else
                settled
                  ( screen
                  , Lit
                  , drawDots (devices, picture, over, skipped, skippedRows, columns, rows, firstAlong + Int.max (0, x), firstDown + Int.max (0, y)) )
        end

      fun wait milliseconds = Process.sleep (Time.fromMilliseconds milliseconds)

      (* A chip that was just woken takes no reset for 120 ms, and one that slept is not
         woken for as long behind it.  The reset puts back every setting but how a dot is
         sent and in which order, and leaves the screen dark and the memory as it was. *)
      fun begin (screen as Screen {width, height, draw, ...}) =
        let
          val () = wait 120
          val* () = tell (devices, 0wx01)
          val () = wait 120
          val* () = tell (devices, 0wx11)
          val () = wait 5
          val* () = tellWith (devices, 0wx3A, Bytes.buildHeap <<0x55:u8>>)
          val* () = tellWith (devices, 0wx36, Bytes.buildHeap <<(if blueFirst then U8.orb (order, 0wx08) else order):u8>>)
          val* () = tell (devices, if inverted then 0wx21 else 0wx20)
          val* () = draw (screen, 0, 0, box (width, height, black), NONE)
        in
          tell (devices, 0wx29)
        end
    in
      Screen {width = across, height = high, mark = ref Unknown, way = Any, draw = draw, begin = begin}
    end

  (* A screen of LEDs, whose colors are put one by one and then handed over.  Nothing has to
     start it, so it is known as lit from the first. *)
  fun leds (width, height, forgets, put : int * int * u32 -> unit, handOver : unit -> (unit, error) result) =
    let
      fun light ({left, top, across, down} : place, piece : local (int * int * int -> picture * int * int * int)) =
        let
          fun run (_, _, _, _, _, 0) = ()
            | run (picture, right, from, x, y, count) =
                ( put (x, y, case picture of Box {color, ...} => color | _ => dot (picture, right, from))
                ; run (picture, right, from + 1, x, y + 1, count - 1) )
          fun runs (x, y) =
            if x = across then ()
            else if y = down then runs (x + 1, 0)
            else
              let val (picture, right, from, count) = piece (x, y, down - y)
              in run (picture, right, from, left + x, top + y, count); runs (x, y + count) end
        in
          runs (0, 0)
        end
      fun draw (screen, x, y, picture, _) =
        let
          val (skipped, columns) = onGlass (x, widthOf picture, width)
          val (skippedRows, rows) = onGlass (y, heightOf picture, height)
        in
          if columns = 0 orelse rows = 0 then Ok ()
          else
            ( light ({left = Int.max (0, x), top = Int.max (0, y), across = columns, down = rows},
                     fn (right, from, most) => (picture, skipped + right, skippedRows + from, most))
            ; settled (screen, Lit, handOver ()) )
        end
      fun begin screen = draw (screen, 0, 0, box (width, height, black), NONE)
    in
      Screen {width = width, height = height, mark = ref Lit, draw = draw, begin = begin,
              way = Whole {light = light, handOver = handOver, forgets = forgets}}
    end

  (* What shows LEDs takes some thousandths of a second for a picture, so it is asked again a
     thousandth later, and not at the next turn as a chip is. *)
  fun waitForLeds () = Process.sleep (Time.fromMilliseconds 1)

  val side = 5

  (* A picture of 25 LEDs, of a bit for each, the lowest of the left top corner. *)
  fun pictureOfBits bits =
    Grid.picture (List.tabulate (side, fn y => String.implode (List.tabulate (side, fn x =>
      if U32.andb (U32.shiftRight (bits, U32.fromInt (y * side + x)), 0w1) = 0w0 then #"0" else #"1"))))

  fun grid service =
    let
      val bits = ref (0w0 : u32)
      (* What was handed over last, and the bits that it was made of. *)
      val handed = ref (0w0 : u32, pictureOfBits 0w0)
      fun put (x, y, color) =
        let val bit = U32.shiftLeft (0w1, U32.fromInt (y * side + x))
        in bits := (if isLit color then U32.orb (!bits, bit) else U32.andb (!bits, U32.notb bit)) end
      fun send picture =
        case Grid.show (service, picture) of
          Ok () => Ok ()
        | Err Process.Full => (waitForLeds (); send picture)
        | Err Process.Closed => Err Unexpected
        | Err Process.TooLarge => General.unreachable ()
      fun handOver () =
        ( if #1 (!handed) = !bits then () else handed := (!bits, pictureOfBits (!bits))
        ; send (#2 (!handed)) )
    in
      leds (side, side, true, put, handOver)
    end

  fun panel (strip, width) =
    let
      val pixels = ColorLed.length strip
      val () = if width >= 1 andalso pixels mod width = 0 then () else General.unreachable ()
      fun put (x, y, color) =
        case ColorLed.set (strip, y * width + x, color) of
          Ok () => ()
        | Err ColorLed.Set.Busy => (waitForLeds (); put (x, y, color))
        | Err ColorLed.Set.Range => General.unreachable ()
      (* At least one color was put before, so the strip is done with the last picture. *)
      fun handOver () =
        case ColorLed.show strip of
          Ok () => Ok ()
        | Err ColorLed.Show.Busy => General.unreachable ()
    in
      leds (width, pixels div width, false, put, handOver)
    end

  val printed = medium

  (* A text as a picture of a whole glass: a line ends before a newline, which is not shown,
     and behind as many characters as go beside each other. *)
  fun page (width, height, words) =
    let
      val Spleen.Font {width = across, height = down, ...} = printed
      val bytes = String.toBytes words
      val length = Bytes.length bytes
      fun isNewline i = i < length andalso Bytes.sub (bytes, i) = 0wx0A
      (* Where a line ends that has room for so many characters from a place on. *)
      fun stopOf (i, room) =
        if i = length orelse isNewline i then i
        else if goesOn (bytes, i) then stopOf (i + 1, room)
        else if room = 0 then i
        else stopOf (i + 1, room - 1)
      fun lines (_, 0) = []
        | lines (start, count) =
            let val stop = stopOf (start, width div across) in
              text (printed, String.substring (words, start, stop - start))
              :: lines (if isNewline stop then stop + 1 else stop, count - 1)
            end
    in
      asHigh (left (width, above (lines (0, height div down))), height)
    end

  (* Tries until the outcome is Ok, with a start before the first attempt or without.  A screen
     that is found dark is started at once, and behind any other failure one line says what to
     look at, and each further attempt comes a second later and begins with a start: nobody
     knows then what the screen has kept. *)
  fun persist (screen, attempt, starts) =
    let
      fun until (starts, isSaid) =
        case
          let val* screen = if starts then start screen else Ok screen
          in attempt screen end
        of
          Ok () => ()
        | Err error =>
            if error = Unexpected andalso not starts then until (true, isSaid)
            else
              ( if isSaid then () else Log.line (explain error)
              ; Process.sleep (Time.fromSeconds 1)
              ; until (true, true) )
    in
      until (starts, false)
    end

  fun print (screen as Screen {width, height, ...}, words) =
    let val whole = page (width, height, words)
    in persist (screen, fn screen => show (screen, 0, 0, whole), false) end

  (* Whether two pictures were made alike, and so have the same dots.  Cells are compared by
     the dots of those that their codes name, so a text costs its own dots and not its font's. *)
  fun alike (one, other) =
    case (one, other) of
      (Box a, Box b) => #width a = #width b andalso #height a = #height b andalso #color a = #color b
    | (Cells a, Cells b) =>
        let
          val {dots, cellBytes, first, codes, ...} = a
          val others = #dots b
          fun cells i =
            i = Bytes.length codes
            orelse
              let val start = (U8.toInt (Bytes.sub (codes, i)) - first) * cellBytes in
                Bytes.equal (Bytes.slice (dots, start, cellBytes), Bytes.slice (others, start, cellBytes))
                andalso cells (i + 1)
              end
        in
          #width a = #width b andalso #height a = #height b andalso #wide a = #wide b andalso cellBytes = #cellBytes b
          andalso first = #first b andalso Bytes.equal (codes, #codes b) andalso cells 0
        end
    | (Inked a, Inked b) => #ink a = #ink b andalso #paper a = #paper b andalso alike (#cells a, #cells b)
    | (Beside a, Beside b) => alike (#left a, #left b) andalso alike (#right a, #right b)
    | (Above a, Above b) => alike (#upper a, #upper b) andalso alike (#lower a, #lower b)
    | (Part a, Part b) => #from a = #from b andalso #width a = #width b andalso alike (#whole a, #whole b)
    | _ => false
  fun isSame ((x, y, picture) : thing, (otherX, otherY, other) : thing) =
    x = otherX andalso y = otherY andalso alike (picture, other)

  (* Whether a thing is among the next few of a list. *)
  fun isNear (thing, things) =
    let
      fun among (_, 0) = false
        | among ([], _) = false
        | among (next :: rest, few) = isSame (next, thing) orelse among (rest, few - 1)
    in
      among (things, 3)
    end

  (* The things, of two lists, outside of whose rectangles no dot differs between the glass
     that shows the one list and the glass that shows the other, with those that were found.
     What is left out are pairs of things that are the same, and those stand in both lists in
     one order. *)
  fun changed ([], things, found) = List.revAppend (things, found)
    | changed (kept, [], found) = List.revAppend (kept, found)
    | changed (kept as one :: olds, things as another :: news, found) =
        if isSame (one, another) then changed (olds, news, found)
        else if isNear (another, olds) then changed (olds, things, one :: found)
        else if isNear (one, news) then changed (kept, news, another :: found)
        else changed (olds, news, one :: another :: found)

  (* A rectangle of the glass, which has a dot, up to the column right and the row bottom. *)
  type area = {left : int, top : int, right : int, bottom : int}

  (* What lies on the glass of a thing, if anything does, with whole rows where a screen takes
     so many at a time. *)
  fun areaOf (Screen {width, height, ...}, rows, (x, y, picture) : thing) =
    let
      val (_, columns) = onGlass (x, widthOf picture, width)
      val (_, down) = onGlass (y, heightOf picture, height)
      val left = Int.max (0, x)
      val top = Int.max (0, y)
    in
      if columns = 0 orelse down = 0 then NONE
      else
        SOME ({left = left, top = top div rows * rows, right = left + columns, bottom = (top + down + rows - 1) div rows * rows} : area)
    end

  (* The areas with one more, where those that touch each other are one. *)
  fun including (area : area, areas) =
    let
      fun touches ({left, top, right, bottom} : area) =
        left <= #right area andalso #left area <= right andalso top <= #bottom area andalso #top area <= bottom
      fun both ({left, top, right, bottom} : area, {left = otherLeft, top = otherTop, right = otherRight, bottom = otherBottom} : area) =
        { left = Int.min (left, otherLeft), top = Int.min (top, otherTop)
        , right = Int.max (right, otherRight), bottom = Int.max (bottom, otherBottom) } : area
    in
      case List.partition touches areas of
        ([], _) => area :: areas
      | (near, others) => including (List.foldl both area near, others)
    end

  (* How many rows a screen takes at a time. *)
  fun rowsAtATime (Screen {way, ...}) = case way of Eight => 8 | _ => 1

  (* The end of a frame, of which something was drawn or nothing: LEDs are handed over. *)
  fun finish (screen as Screen {way, ...}, isDrawn) =
    case way of
      Whole {handOver, forgets, ...} => if isDrawn orelse forgets then settled (screen, Lit, handOver ()) else Ok ()
    | _ => Ok ()

  fun layEach (screen, _, [], _) = finish (screen, true)
    | layEach (screen, rows, ({left, top, right, bottom} : area) :: areas, things) =
        let val* () = lay (screen, rows, left, top, right - left, bottom - top, things)
        in layEach (screen, rows, areas, things) end

  (* The whole glass, in strips from the left.  A run of dots asks each thing that lies in its
     area whether it is there, so in one area a glass full of things would ask all of them for
     each run. *)
  val stripWidth = 32
  fun stripsOf (Screen {width, height, ...}) =
    List.tabulate ((width + stripWidth - 1) div stripWidth, fn i =>
      let val left = i * stripWidth
      in {left = left, top = 0, right = Int.min (width, left + stripWidth), bottom = height} : area end)

  fun update (screen, kept, things) =
    let
      val rows = rowsAtATime screen
      fun areas (thing, areas) = case areaOf (screen, rows, thing) of NONE => areas | SOME area => including (area, areas)
    in
      case List.foldl areas [] (changed (kept, things, [])) of
        [] => finish (screen, false)
      | found => layEach (screen, rows, found, things)
    end

  (* Waits by sleeping so many thousandths of a second, and half of that where less is left. *)
  fun waitUntil (due, milliseconds) =
    if Time.reached due then ()
    else if milliseconds > 1 andalso Time.compare (Time.deadline (Time.fromMilliseconds milliseconds), due) = GREATER then
      waitUntil (due, milliseconds div 2)
    else (Process.sleep (Time.fromMilliseconds milliseconds); waitUntil (due, milliseconds))

  (* The next frame is due a thirtieth of a second after the return of this one. *)
  fun frame (screen as Screen {mark, ...}, things) =
    let
      fun attempt screen =
        case !mark of
          Shows follow => follow things
        | _ => layEach (screen, rowsAtATime screen, stripsOf screen, things)
      val () = persist (screen, attempt, case !mark of Unknown => true | _ => false)
      val due = Time.deadline (Time.fromMicroseconds 33334)
      fun follow next =
        let val* () = update (screen, things, next)
        in Ok (waitUntil (due, 16)) end
    in
      mark := Shows follow
    end
end
