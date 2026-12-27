(* A heart that beats on the 25 LEDs of the micro:bit V2, while a second process
   computes without rest.  The heart does not flicker. *)

(* The LEDs as a screen.  They have no pin each: the one in row y and column x is lit
   while the pin of the row is high and the pin of the column is low.  So the process
   `scan` shows one row at a time, each for 3 ms, 66 times a second in all, and the
   eye sees the five at once.

   A picture says of each LED whether it is lit.  `picture` reads one from its rows,
   from the top, where "#" is a lit LED.  `set (p, x, y, on)` is the picture p with one
   LED changed: x counts from 0 at the left, y from 0 at the top, and an LED beyond the
   edge is left out.  `dark` has none lit.

   `show` puts a picture on the screen, where it stays until the next one, and `clear`
   shows the dark one; both do nothing once the process has ended.  `scroll` moves a text through from right to left and returns
   when it is gone.  It has the letters, which it shows as capitals, the digits and
   .,!?-+:/' and a gap for any other character.

   The project file gives `LedGrid.scan` its ten pins and names its process led_grid. *)
structure LedGrid : sig
  type picture
  type message
  val width : int
  val height : int
  val dark : picture
  val set : picture * int * int * bool -> picture
  val picture : string list -> picture
  val show : picture -> unit
  val clear : unit -> unit
  val scroll : string -> unit
  val scan :
    { row1 : Pin.output, row2 : Pin.output, row3 : Pin.output, row4 : Pin.output,
      row5 : Pin.output, column1 : Pin.output, column2 : Pin.output,
      column3 : Pin.output, column4 : Pin.output, column5 : Pin.output }
    * message Process.mailbox -> unit
end = struct
  val width = 5
  val height = 5

  (* A bit for each LED, row after row; the lowest is the top left. *)
  type picture = u32
  datatype message = Turn | Show of picture

  val dark : picture = 0w0

  fun bit (x, y) = U32.shiftLeft (0w1, U32.fromInt (y * width + x))

  fun set (picture, x, y, on) =
    if x < 0 orelse x >= width orelse y < 0 orelse y >= height then picture
    else if on then U32.orb (picture, bit (x, y))
    else U32.andb (picture, U32.notb (bit (x, y)))

  fun picture rows =
    let
      fun row (picture, _, []) = picture
        | row (picture, y, text :: rest) =
            let
              fun led (picture, x) =
                if x = String.size text then row (picture, y + 1, rest)
                else led (set (picture, x, y, String.sub (text, x) = #"#"), x + 1)
            in
              led (picture, 0)
            end
    in
      row (dark, 0, rows)
    end


  (* The row that was shown goes dark before the columns change, so that no LED shows
     what is meant for another row. *)
  fun turn (rows, columns, inbox, picture, y) =
    case Process.receive inbox of
      Show picture => turn (rows, columns, inbox, picture, y)
    | Turn =>
        let
          val next = if y + 1 = height then 0 else y + 1
          fun column (x, pin) = Pin.set (pin, U32.andb (picture, bit (x, next)) = 0w0)
        in
          Pin.set (Vector.sub (rows, y), false);
          Vector.appi column columns;
          Pin.set (Vector.sub (rows, next), true);
          turn (rows, columns, inbox, picture, next)
        end

  fun scan ({row1, row2, row3, row4, row5, column1, column2, column3, column4, column5},
      inbox) =
    (Process.sendEvery (inbox, Time.fromMilliseconds 3, Turn);
     turn (Vector.fromList [row1, row2, row3, row4, row5],
       Vector.fromList [column1, column2, column3, column4, column5], inbox, dark, 0))

  (* The mailbox of `scan` is full only until its next turn. *)
  fun show picture =
    case Service.send (Services.led_grid, Show picture) of
      Err Process.Full => (Process.sleep (Time.fromMilliseconds 1); show picture)
    | _ => ()

  fun clear () = show dark


  (* The font, nine characters to a sheet and each six places after the last one. *)
  val sheets =
    [("ABCDEFGHI",
      [".##.. ###.. .###. ###.. ####. ####. .###. #..#. ###..",
       "#..#. #..#. #.... #..#. #.... #.... #.... #..#. .#...",
       "####. ###.. #.... #..#. ###.. ###.. #.##. ####. .#...",
       "#..#. #..#. #.... #..#. #.... #.... #..#. #..#. .#...",
       "#..#. ###.. .###. ###.. ####. #.... .###. #..#. ###.."]),
     ("JKLMNOPQR",
      ["..##. #..#. #.... #...# #...# .##.. ###.. .##.. ###..",
       "...#. #.#.. #.... ##.## ##..# #..#. #..#. #..#. #..#.",
       "...#. ##... #.... #.#.# #.#.# #..#. ###.. #..#. ###..",
       "#..#. #.#.. #.... #...# #..## #..#. #.... #.##. #.#..",
       ".##.. #..#. ####. #...# #...# .##.. #.... .###. #..#."]),
     ("STUVWXYZ0",
      [".###. ##### #..#. #...# #...# #...# #...# ####. .##..",
       "#.... ..#.. #..#. #...# #...# .#.#. .#.#. ..#.. #.##.",
       ".##.. ..#.. #..#. #...# #.#.# ..#.. ..#.. .#... #..#.",
       "...#. ..#.. #..#. .#.#. ##.## .#.#. ..#.. #.... ##.#.",
       "###.. ..#.. .##.. ..#.. #...# #...# ..#.. ####. .##.."]),
     ("123456789",
      [".#... ###.. ####. #..#. ####. .##.. ####. .##.. .##..",
       "##... ...#. ...#. #..#. #.... #.... ...#. #..#. #..#.",
       ".#... .##.. .##.. ####. ###.. ###.. ..#.. .##.. .###.",
       ".#... #.... ...#. ...#. ...#. #..#. .#... #..#. ...#.",
       "###.. ####. ###.. ...#. ###.. .##.. .#... .##.. .##.."]),
     (".,!?-+:/'",
      ["..... ..... #.... ###.. ..... ..... ..... ....# #....",
       "..... ..... #.... ...#. ..... .#... #.... ...#. #....",
       "..... ..... #.... .##.. ###.. ###.. ..... ..#.. .....",
       "..... .#... ..... ..... ..... .#... #.... .#... .....",
       "#.... #.... #.... .#... ..... ..... ..... #.... ....."])]

  fun cut (rows, i) = picture (List.map (fn row => String.substring (row, 6 * i, 5)) rows)

  val font =
    Vector.fromList (List.concat (List.map
      (fn (characters, rows) =>
        List.tabulate (String.size characters,
          fn i => (String.sub (characters, i), cut (rows, i))))
      sheets))

  fun glyphOf c =
    case Vector.find (fn (character, _) => character = Char.toUpper c) font of
      SOME (_, glyph) => glyph
    | NONE => dark

  val leftColumn = picture ["#", "#", "#", "#", "#"]
  val leftFour = picture ["####", "####", "####", "####", "####"]

  (* The picture one LED further left, and at its right the left column of the glyph. *)
  fun slide (picture, glyph) =
    U32.orb (U32.andb (U32.shiftRight (picture, 1), leftFour),
      U32.shiftLeft (U32.andb (glyph, leftColumn), 0w4))

  fun withoutColumn glyph = U32.andb (U32.shiftRight (glyph, 1), leftFour)

  fun scroll text =
    let
      fun step (picture, glyph) =
        let
          val picture = slide (picture, glyph)
        in
          show picture;
          Process.sleep (Time.fromMilliseconds 100);
          picture
        end
      fun letter (picture, glyph) =    (* its columns, and one that is dark *)
        if glyph = dark then step (picture, dark)
        else letter (step (picture, glyph), withoutColumn glyph)
      fun away 0 _ = ()
        | away n picture = away (n - 1) (step (picture, dark))
      fun character (picture, i) =
        if i = String.size text then away (width - 1) picture
        else character (letter (picture, glyphOf (String.sub (text, i))), i + 1)
    in
      character (dark, 0)
    end
end


val large = LedGrid.picture
  [".#.#.",
   "#####",
   "#####",
   ".###.",
   "..#.."]

val small = LedGrid.picture
  [".....",
   ".#.#.",
   ".###.",
   "..#..",
   "....."]

fun pause ms = Process.sleep (Time.fromMilliseconds ms)

(* Two strokes and a rest. *)
fun beat () =
  (LedGrid.show large; pause 150;
   LedGrid.show small; pause 150;
   LedGrid.show large; pause 150;
   LedGrid.show small; pause 650;
   beat ())

fun heart ((), _) =
  (LedGrid.scroll "HELLO!";
   beat ())


(* This process never waits.  It looks for ever larger primes. *)
fun hasDivisor (n, d) =
  d * d <= n andalso (n mod d = 0 orelse hasDivisor (n, d + 2))

fun search (n, largest) =
  if n > 1000000000 then search (3, 2)
  else search (n + 2, if hasDivisor (n, 3) then largest else n)

fun busy ((), _) = search (3, 2)
