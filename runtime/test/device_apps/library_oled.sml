(* The screen that the app runners play, by the library that ships: what a person sees of
   it after each call, whatever an earlier program left in it, one that fails at each kind
   of exchange and comes back, and one that lost its power.  A wrong picture or answer is
   a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

fun finish (part, take : local (local bytes -> bool)) =
  case I2c.answer (part, take) of
    Ok right => holds right
  | Err I2c.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); finish (part, take))
  | Err _ => General.unreachable ()

fun sent (part, bytes : bytes) =
  ( holds (case I2c.exchange (part, 0, fn room => Buffer.buildInto (room, <<bytes:bytes>>)) of
             Ok () => true
           | Err _ => false)
  ; finish (part, fn _ => true) )

(* What is behind the two bytes that only the runners' screen has. *)
fun cutPower part = sent (part, Bytes.buildHeap <<0xF2:u8>>)
fun sees (part, page, column, right : local (local bytes -> bool)) =
  ( holds (case I2c.exchange (part, 32, fn room => Buffer.buildInto (room, <<0xF1:u8, (U8.fromInt page):u8, (U8.fromInt column):u8>>)) of
             Ok () => true
           | Err _ => false)
  ; finish (part, right) )

(* So many of the next exchanges succeed, and the one behind them has this fate: 1 not
   acknowledged, 2 a timeout, 3 a failure of the bus, 4 an outcome that some looks do not
   find yet, 6 a reply of ones. *)
fun fated (part, count, fate : u8) =
  sent (part, Bytes.buildHeap <<0xF0:u8, (U8.fromInt (128 + count)):u8, fate:u8, 0:u8>>)

(* The dots of the ten characters below, one for each square of 2 by 2 on the screen. *)
val ten = "2. Cg!~\127%z"
val dots =
  [ ".###...............###..........#.........#####.##..#......"
  , "#...#.............#...#.........#.........#...#.##..#......"
  , "....#.............#......####...#....#..#.#...#....#..#####"
  , "..##..............#.....#...#...#...#.#.#.#...#...#......#."
  , ".#................#.....#...#...#...#..#..#...#..#......#.."
  , "#......##.........#...#..####.............#...#.#..##..#..."
  , "#####..##..........###......#...#.........#####.#..##.#####"
  , ".........................###..............................." ]

(* The byte of a page at a column, the upper dot lowest, for a page of a line's two. *)
fun byteOf (page, column) =
  let
    fun lit row =
      let val dots = List.nth (dots, row)
      in column div 2 < String.size dots andalso String.sub (dots, column div 2) = #"#" end
    fun from bit = if bit = 8 then 0 else (if lit ((8 * page + bit) div 2) then 1 else 0) + 2 * from (bit + 1)
  in
    U8.fromInt (from 0)
  end
val upper = Bytes.fromList (List.tabulate (128, fn column => byteOf (0, column)))
val lower = Bytes.fromList (List.tabulate (128, fn column => byteOf (1, column)))
val dark = Bytes.fromList (List.tabulate (128, fn _ => 0w0))

(* The screen's four lines are these: true for one that has the ten characters. *)
fun shows (part, lines) =
  let
    fun page (_, _, 128) = ()
      | page (number, wanted, column) =
          ( sees (part, number, column, fn reply => Bytes.equal (reply, Bytes.slice (wanted, column, 32)))
          ; page (number, wanted, column + 32) )
    fun line (_, []) = ()
      | line (number, full :: rest) =
          ( page (2 * number, if full then upper else dark, 0)
          ; page (2 * number + 1, if full then lower else dark, 0)
          ; line (number + 1, rest) )
  in
    line (0, lines)
  end

fun fails (outcome, wanted : Oled.error) =
  holds (case outcome of Ok _ => false | Err error => error = wanted)
fun succeeds outcome = holds (case outcome of Ok () => true | Err _ => false)
fun started part = case Oled.start part of Ok screen => screen | Err _ => General.unreachable ()

(* Each setting as no start leaves it: a picture that is turned, moved, cut, scrolled,
   inverse and too dim to see. *)
fun spoiled part =
  sent (part, Bytes.buildHeap
    <<0:u8, 0x20:u8, 1:u8, 0x21:u8, 9:u8, 20:u8, 0x22:u8, 3:u8, 4:u8, 0x45:u8, 0x81:u8, 0:u8, 0x8D:u8, 0x10:u8,
      0xA0:u8, 0xA5:u8, 0xA7:u8, 0xA8:u8, 0x0F:u8, 0xC0:u8, 0xD3:u8, 7:u8, 0xDA:u8, 2:u8, 0x2F:u8, 0xAF:u8>>)

fun main ({part : I2c.device}, _) =
  let
    val () = spoiled part
    val screen = started part
    val () = shows (part, [false, false, false, false])

    val () = succeeds (Oled.text (screen, 0, ten))
    val () = shows (part, [true, false, false, false])
    val () = succeeds (Oled.text (screen, 2, ten ^ "and more"))
    val () = shows (part, [true, false, true, false])
    val () = succeeds (Oled.text (screen, 0, ""))
    val () = succeeds (Oled.text (screen, 9, ten))
    val () = shows (part, [false, false, true, true])
    val () = succeeds (Oled.text (screen, ~1, "\n\194\176" ^ ten))
    val () = succeeds (Oled.text (screen, 0, ten))
    val () = shows (part, [true, false, true, true])
    val () = succeeds (Oled.clear screen)
    val () = shows (part, [false, false, false, false])

    (* A command that was cut off in front of its last six, two or one values. *)
    fun cut command =
      ( sent (part, command)
      ; succeeds (Oled.text (started part, 1, ten))
      ; shows (part, [false, true, false, false]) )
    val () = cut (Bytes.buildHeap <<0:u8, 0x26:u8>>)
    val () = cut (Bytes.buildHeap <<0:u8, 0x22:u8>>)
    val () = cut (Bytes.buildHeap <<0:u8, 0x21:u8, 0:u8>>)

    (* A start is its settings, a window, 34 exchanges of dark dots, the word to light the
       screen, and the question whether it is lit. *)
    fun startFails (count, fate, error) =
      ( succeeds (Oled.text (started part, 1, ten))
      ; fated (part, count, fate)
      ; fails (Oled.start part, error)
      ; ignore (started part)
      ; shows (part, [false, false, false, false]) )
    val () = startFails (0, 1, Oled.NoAnswer)
    val () = startFails (1, 1, Oled.NoAnswer)
    val () = startFails (2, 3, Oled.Bus)
    val () = startFails (35, 1, Oled.NoAnswer)
    val () = startFails (36, 2, Oled.Bus)
    val () = startFails (37, 1, Oled.NoAnswer)
    val () = startFails (37, 6, Oled.Unexpected)

    (* A text is a window, eight exchanges of dots, and the same question. *)
    fun textFails (count, fate, error) =
      let val screen = started part in
        fated (part, count, fate)
      ; fails (Oled.text (screen, 0, ten), error)
      ; succeeds (Oled.text (started part, 3, ten))
      ; shows (part, [false, false, false, true])
      end
    val () = textFails (0, 1, Oled.NoAnswer)
    val () = textFails (1, 3, Oled.Bus)
    val () = textFails (8, 1, Oled.NoAnswer)
    val () = textFails (9, 1, Oled.NoAnswer)

    fun clearFails (count, fate, error) =
      let val screen = started part in
        fated (part, count, fate)
      ; fails (Oled.clear screen, error)
      end
    val () = clearFails (0, 1, Oled.NoAnswer)
    val () = clearFails (31, 3, Oled.Bus)
    val () = clearFails (32, 1, Oled.NoAnswer)

    val screen = started part
    val () = fated (part, 3, 4)
    val () = succeeds (Oled.text (screen, 1, ten))
    val () = shows (part, [false, true, false, false])

    (* A screen whose power came back takes every byte and shows none. *)
    val () = cutPower part
    val () = fails (Oled.text (screen, 1, ten), Oled.Unexpected)
    val () = fails (Oled.clear screen, Oled.Unexpected)
    val () = succeeds (Oled.text (started part, 1, ten))
  in
    shows (part, [false, true, false, false])
  end
