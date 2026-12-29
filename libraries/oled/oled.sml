(* Oled: four lines of large text on a small screen of 128 by 64 dots whose chip is an
   SSD1306, on an I2C bus.  Its address is 0x3C, or 0x3D where its board is set so.  The
   dots are lit in blue, white or yellow, as the screen was made. *)
structure Oled :> sig
  (* A screen that was started. *)
  type screen

  datatype error = datatype Registers.error

  (* Sets the screen up, whatever an earlier program left in it, and makes it dark.  A
     screen that failed is started again. *)
  val start : I2c.device -> (screen, error) result

  (* Puts a text in the place of a line, 0 to 3 from the top; a number below 0 is line 0
     and one above 3 is line 3.  A line has ten characters: a shorter text leaves the
     rest of it dark, and of a longer one the first ten are shown.  A byte that is not a
     printing character of ASCII is an empty box, so a letter with an accent is two.
     Once it returns Ok the text is on the screen.  A screen that lost its power since it was
     started is Unexpected. *)
  val text : screen * int * string -> (unit, error) result

  (* Makes the four lines dark. *)
  val clear : screen -> (unit, error) result
end = struct
  datatype error = datatype Registers.error
  datatype screen = Started of I2c.device

  val width = 128
  val pages = 8           (* rows of bytes, whose lowest bit is the upper dot *)
  val lines = 4
  val characters = 10     (* in a line *)

  (* A character is five columns of eight dots, each a square of 2 by 2 on the screen, and
     one dark column stands between it and the next. *)
  val wide = 5
  val pitch = wide + 1
  val lineWidth = characters * pitch * 2

  (* The font, twelve characters to a sheet: the printing ones of ASCII in their order, and
     the sign for every other byte.  It was drawn for this library. *)
  val sheets =
    [ (*       !     "     #     $     %     &     '     (     )     *     + *)
      ["..... ..#.. .#.#. .#.#. ..#.. ##..# .##.. ..#.. ...#. .#... ..... .....",
       "..... ..#.. .#.#. .#.#. .#### ##..# #..#. ..#.. ..#.. ..#.. #.#.# ..#..",
       "..... ..#.. ..... ##### #.#.. ...#. #.#.. ..... .#... ...#. .###. ..#..",
       "..... ..#.. ..... .#.#. .###. ..#.. .#... ..... .#... ...#. ##### #####",
       "..... ..#.. ..... ##### ..#.# .#... #.#.# ..... .#... ...#. .###. ..#..",
       "..... ..... ..... .#.#. ####. #..## #..#. ..... ..#.. ..#.. #.#.# ..#..",
       "..... ..#.. ..... .#.#. ..#.. #..## .##.# ..... ...#. .#... ..... .....",
       "..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ....."],
      (* ,     -     .     /     0     1     2     3     4     5     6     7 *)
      ["..... ..... ..... ....# .###. ..#.. .###. .###. ...#. ##### ..##. #####",
       "..... ..... ..... ....# #...# .##.. #...# #...# ..##. #.... .#... ....#",
       "..... ..... ..... ...#. #..## #.#.. ....# ....# .#.#. ####. #.... ...#.",
       "..... .###. ..... ..#.. #.#.# ..#.. ..##. ..##. #..#. ....# ####. ...#.",
       "..... ..... ..... .#... ##..# ..#.. .#... ....# ##### ....# #...# ..#..",
       ".##.. ..... .##.. #.... #...# ..#.. #.... #...# ...#. #...# #...# ..#..",
       ".##.. ..... .##.. #.... .###. ##### ##### .###. ...#. .###. .###. ..#..",
       ".#... ..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ....."],
      (* 8     9     :     ;     <     =     >     ?     @     A     B     C *)
      [".###. .###. ..... ..... ...#. ..... .#... .###. .###. ..#.. ####. .###.",
       "#...# #...# .##.. .##.. ..#.. ..... ..#.. #...# #...# .#.#. #...# #...#",
       "#...# #...# .##.. .##.. .#... ##### ...#. ....# #.### #...# #...# #....",
       ".###. .#### ..... ..... #.... ..... ....# ...#. #.#.# #...# ####. #....",
       "#...# ....# .##.. ..... .#... ##### ...#. ..#.. #.### ##### #...# #....",
       "#...# ...#. .##.. .##.. ..#.. ..... ..#.. ..... #.... #...# #...# #...#",
       ".###. .##.. ..... .##.. ...#. ..... .#... ..#.. .#### #...# ####. .###.",
       "..... ..... ..... .#... ..... ..... ..... ..... ..... ..... ..... ....."],
      (* D     E     F     G     H     I     J     K     L     M     N     O *)
      ["###.. ##### ##### .###. #...# .###. ..### #...# #.... #...# #...# .###.",
       "#..#. #.... #.... #...# #...# ..#.. ...#. #..#. #.... ##.## ##..# #...#",
       "#...# #.... #.... #.... #...# ..#.. ...#. #.#.. #.... #.#.# ##..# #...#",
       "#...# ####. ####. #.### ##### ..#.. ...#. ##... #.... #.#.# #.#.# #...#",
       "#...# #.... #.... #...# #...# ..#.. ...#. #.#.. #.... #...# #..## #...#",
       "#..#. #.... #.... #...# #...# ..#.. #..#. #..#. #.... #...# #..## #...#",
       "###.. ##### #.... .###. #...# .###. .##.. #...# ##### #...# #...# .###.",
       "..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ....."],
      (* P     Q     R     S     T     U     V     W     X     Y     Z     [ *)
      ["####. .###. ####. .###. ##### #...# #...# #...# #...# #...# ##### .###.",
       "#...# #...# #...# #...# ..#.. #...# #...# #...# #...# #...# ....# .#...",
       "#...# #...# #...# #.... ..#.. #...# #...# #...# .#.#. .#.#. ...#. .#...",
       "####. #...# ####. .###. ..#.. #...# #...# #.#.# ..#.. ..#.. ..#.. .#...",
       "#.... #.#.# #.#.. ....# ..#.. #...# .#.#. #.#.# .#.#. ..#.. .#... .#...",
       "#.... #..#. #..#. #...# ..#.. #...# .#.#. ##.## #...# ..#.. #.... .#...",
       "#.... .##.# #...# .###. ..#.. .###. ..#.. #...# #...# ..#.. ##### .###.",
       "..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ..... ....."],
      (* \     ]     ^     _     `     a     b     c     d     e     f     g *)
      ["#.... .###. ..#.. ..... .#... ..... #.... ..... ....# ..... ..##. .....",
       "#.... ...#. .#.#. ..... ..#.. ..... #.... ..... ....# ..... .#... .....",
       ".#... ...#. #...# ..... ..... .###. ####. .###. .#### .###. ####. .####",
       "..#.. ...#. ..... ..... ..... ....# #...# #...# #...# #...# .#... #...#",
       "...#. ...#. ..... ..... ..... .#### #...# #.... #...# ##### .#... #...#",
       "....# ...#. ..... ..... ..... #...# #...# #...# #...# #.... .#... .####",
       "....# .###. ..... ..... ..... .#### ####. .###. .#### .###. .#... ....#",
       "..... ..... ..... ##### ..... ..... ..... ..... ..... ..... ..... .###."],
      (* h     i     j     k     l     m     n     o     p     q     r     s *)
      ["#.... ..#.. ...#. #.... .##.. ..... ..... ..... ..... ..... ..... .....",
       "#.... ..... ..... #.... ..#.. ..... ..... ..... ..... ..... ..... .....",
       "####. .##.. ..##. #..#. ..#.. ##.#. ####. .###. ####. .#### #.##. .####",
       "#...# ..#.. ...#. #.#.. ..#.. #.#.# #...# #...# #...# #...# ##..# #....",
       "#...# ..#.. ...#. ##... ..#.. #.#.# #...# #...# #...# #...# #.... .###.",
       "#...# ..#.. ...#. #.#.. ..#.. #.#.# #...# #...# ####. .#### #.... ....#",
       "#...# .###. #..#. #..#. .###. #.#.# #...# .###. #.... ....# #.... ####.",
       "..... ..... .##.. ..... ..... ..... ..... ..... #.... ....# ..... ....."],
      (* t     u     v     w     x     y     z     {     |     }     ~     sign *)
      [".#... ..... ..... ..... ..... ..... ..... ...## ..#.. ##... ..... #####",
       ".#... ..... ..... ..... ..... ..... ..... ..#.. ..#.. ..#.. ..... #...#",
       "####. #...# #...# #...# #...# #...# ##### ..#.. ..#.. ..#.. .#..# #...#",
       ".#... #...# #...# #.#.# .#.#. #...# ...#. .#... ..#.. ...#. #.#.# #...#",
       ".#... #...# #...# #.#.# ..#.. #...# ..#.. ..#.. ..#.. ..#.. #..#. #...#",
       ".#... #...# .#.#. #.#.# .#.#. .#### .#... ..#.. ..#.. ..#.. ..... #...#",
       "..##. .#### ..#.. .#.#. #...# ....# ##### ...## ..#.. ##... ..... #####",
       "..... ..... ..... ..... ..... .###. ..... ..... ..... ..... ..... ....."] ]

  (* The bytes of the font, one for each column of each character, whose lowest bit is the
     upper dot. *)
  val font =
    let
      fun byte (rows, x) =
        U8.fromInt (List.foldr (fn (row, sum) => 2 * sum + (if String.sub (row, x) = #"#" then 1 else 0)) 0 rows)
      fun bytes rows = List.tabulate (12 * wide, fn i => byte (rows, i div wide * pitch + i mod wide))
    in
      Bytes.fromList (List.concat (List.map bytes sheets))
    end

  val first = Char.ord #" "
  val sign = Bytes.length font div wide - 1

  fun glyphOf character =
    let val glyph = Char.ord character - first in
      if glyph >= 0 andalso glyph < sign then glyph else sign
    end

  (* Four dots of a column, each twice, for each of their sixteen patterns. *)
  val twice =
    Bytes.fromList (List.tabulate (16, fn four =>
      U8.fromInt (List.foldr (fn (bit, sum) => 4 * sum + 3 * (four div bit mod 2)) 0 [1, 2, 4, 8])))

  (* The registers that a byte goes to: a command, or the picture. *)
  val commands = 0wx00 : u8
  val picture = 0wx40 : u8

  (* The most bytes that one exchange has room for behind the register. *)
  val room = 31

  (* A bound on what a call builds beside its frames, with what the calls in it build. *)
  val scratch = 256

  fun command (part, bytes : local bytes) =
    region r limit scratch in
      Registers.writeBytes (part, commands, Bytes.length bytes, (fn i => Bytes.sub (bytes, i)) at r)
    end

  (* Every setting that an earlier program can have changed.  A screen may still wait for
     the values of a command that was cut off, six at the most, and takes for them what
     comes first: here a command that does nothing. *)
  val settings =
    Bytes.buildHeap <<
      0xE3:u8, 0xE3:u8, 0xE3:u8, 0xE3:u8, 0xE3:u8, 0xE3:u8,
      0xAE:u8,              (* dark, until its picture is there *)
      0xD5:u8, 0x80:u8,     (* the clock *)
      0xA8:u8, 0x3F:u8,     (* 64 rows *)
      0xD3:u8, 0x00:u8,     (* the first of them at the top *)
      0x40:u8,
      0x8D:u8, 0x14:u8,     (* the LEDs' voltage is made by the chip, from its supply *)
      0x20:u8, 0x00:u8,     (* bytes go to the right, and then to the next page *)
      0xA1:u8, 0xC8:u8,     (* column 0 at the left and page 0 at the top *)
      0xDA:u8, 0x12:u8,     (* how the rows of such a panel are wired *)
      0x81:u8, 0xCF:u8,     (* the brightness *)
      0xD9:u8, 0xF1:u8,     (* the times and the level at which a dot is lit *)
      0xDB:u8, 0x20:u8,
      0xA4:u8, 0xA6:u8,     (* the picture is shown, and a 1 is a lit dot *)
      0x2E:u8>>             (* and does not move *)
  val shown = 0wxAF : u8

  (* Draws the pages from one to another, whole or the lines' part of them.  The function
     gives the bytes, from the left and page after page. *)
  fun draw (part, columns, from, to, byteAt : local (int -> u8)) =
    let
      val right = U8.fromInt (columns - 1)
      val upper = U8.fromInt from
      val lower = U8.fromInt to
      val* () =
        region r limit scratch in
          command (part, Bytes.buildIn (r, <<0x21:u8, 0:u8, right:u8, 0x22:u8, upper:u8, lower:u8>>))
        end
      val size = columns * (to - from + 1)
      fun rest sent =
        if sent = size then Ok ()
        else
          let
            val count = Int.min (room, size - sent)
            val* () =
              region r limit scratch in
                Registers.writeBytes (part, picture, count, (fn i => byteAt (sent + i)) at r)
              end
          in
            rest (sent + count)
          end
    in
      rest 0
    end

  fun dark (_ : int) = 0wx00 : u8

  (* Whether the screen says that it is lit.  One that lost its power says that it is
     not, and takes every byte all the same. *)
  fun isShown part =
    Registers.read (part, commands, 1, fn reply =>
      case reply of <<status:u8>> => if U8.andb (status, 0wx40) = 0w0 then SOME () else NONE | _ => NONE)

  fun start part =
    let
      val* () = command (part, settings)
      val* () = draw (part, width, 0, pages - 1, dark)
      val* () = Registers.write (part, commands, shown)
      val* () = isShown part
    in
      Ok (Started part)
    end

  (* The byte of a line's two pages at a place, the upper page first. *)
  fun byteOf (words, i) =
    let
      val x = i mod lineWidth div 2
      val character = x div pitch
      val column = x mod pitch
    in
      if column = wide orelse character >= String.size words then 0w0
      else
        let
          val dots = U8.toInt (Bytes.sub (font, glyphOf (String.sub (words, character)) * wide + column))
        in
          Bytes.sub (twice, if i < lineWidth then dots mod 16 else dots div 16)
        end
    end

  fun text (Started part, line, words) =
    let
      val upper = 2 * Int.max (0, Int.min (lines - 1, line))
      val* () =
        region r limit scratch in
          draw (part, lineWidth, upper, upper + 1, (fn i => byteOf (words, i)) at r)
        end
    in
      isShown part
    end

  fun clear (Started part) =
    let val* () = draw (part, lineWidth, 0, pages - 1, dark)
    in isShown part end
end
