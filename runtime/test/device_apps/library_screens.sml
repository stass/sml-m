(* The screens that the app runners play, two with an SSD1306 and one with an ST7789, in one
   program and through one function: each has its own text, whatever happens to the others.
   A wrong dot is a fault. *)

fun holds true = ()
  | holds false = General.unreachable ()

fun done outcome = holds (case outcome of Ok () => true | Err _ => false)

fun finish (part, take : local (local bytes -> bool)) =
  case I2c.answer (part, take) of
    Ok right => holds right
  | Err I2c.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); finish (part, take))
  | Err _ => General.unreachable ()

fun finishSpi (bus, take : local (local bytes -> bool)) =
  case Spi.answer (bus, take) of
    Ok right => holds right
  | Err Spi.Answer.Empty => (Process.sleep (Time.fromMilliseconds 1); finishSpi (bus, take))
  | Err _ => General.unreachable ()

fun isLit (picture, x, y) = Screen.dot (picture, x, y) <> 0w0

(* A text on one line at the top left of a glass, which is black elsewhere. *)
fun page (screen, words) =
  let val (width, height) = (Screen.width screen, Screen.height screen) in
    Screen.above [Screen.left (width, Screen.text (Screen.medium, words)), Screen.box (width, height - 16, 0w0)]
  end

(* The glass of an SSD1306 as a person sees it, asked by a byte that no chip has. *)
fun reads (part, screen, words) =
  let
    val picture = page (screen, words)
    fun byteOf (x, y) =
      let fun from bit = if bit = 8 then 0 else (if isLit (picture, x, y + bit) then 1 else 0) + 2 * from (bit + 1)
      in U8.fromInt (from 0) end
    fun quarter (page, column) =
      ( done (I2c.exchange (part, 32, fn room => Buffer.buildInto (room, <<0xF1:u8, (U8.fromInt page):u8, (U8.fromInt column):u8>>)))
      ; finish (part, fn reply =>
          let
            fun right i = if page < 2 then byteOf (column + i, 8 * page) else 0w0
            fun all i = i = 32 orelse (Bytes.sub (reply, i) = right i andalso all (i + 1))
          in
            all 0
          end) )
  in
    List.app (fn page => List.app (fn column => quarter (page, column)) [0, 32, 64, 96]) (List.tabulate (8, fn page => page))
  end

(* The same of the color glass, a row at a time, each dot in two bytes behind one that says
   that the screen is lit. *)
fun readsColor ({bus, command}, screen, words) =
  let
    val picture = page (screen, words)
    val width = Screen.width screen
    fun row y =
      ( done (Spi.exchange (bus, 1 + 2 * width, fn room =>
          (Pin.set (command, false); Buffer.buildInto (room, <<0xF1:u8, 0:u8, (U16.fromInt y):u16>>))))
      ; finishSpi (bus, fn reply =>
          let
            fun all x =
              x = width
              orelse
                let val byte = if y < 16 andalso isLit (picture, x, y) then 0wxFF : u8 else 0wx00 in
                  Bytes.sub (reply, 2 * x + 1) = byte andalso Bytes.sub (reply, 2 * x + 2) = byte andalso all (x + 1)
                end
          in
            Bytes.sub (reply, 0) = 0w1 andalso all 0
          end) )
  in
    List.app row (List.tabulate (Screen.height screen, fn y => y))
  end

fun show (screen, text) = Screen.print (screen, text)

val glass = {width = 60, height = 26, left = 0, top = 0, turn = 0, inverted = false, blueFirst = false}

fun main {left : I2c.device, right : I2c.device, bus : Spi.device, command : Pin.output} =
  let
    val devices = {bus = bus, command = command}
    val one = Screen.create left
    val two = Screen.create right
    (* A color screen that was not started is started by each print, and says of a show that
       it is not lit. *)
    val color = Screen.createColor (glass, devices)
    val () = holds (case Screen.clear color of Err Screen.Unexpected => true | _ => false)
    val () = show (color, "first")
    val () = readsColor (devices, color, "first")
    val color = case Screen.start color of Ok started => started | Err _ => General.unreachable ()

    val () = done (Screen.show (color, 0, 0, Screen.box (60, 26, Color.rgb (255, 255, 255))))
    val () = show (one, "left")
    val () = show (two, "right")
    val () = show (color, "color")
    val () = reads (left, one, "left")
    val () = reads (right, two, "right")
    val () = readsColor (devices, color, "color")

    (* One loses its power, and the other keeps its text. *)
    val () = done (I2c.exchange (left, 0, fn room => Buffer.buildInto (room, <<0xF2:u8>>)))
    val () = finish (left, fn _ => true)
    val () = reads (right, two, "right")
    val () = show (two, "2")
    val () = show (one, "1")
    val () = reads (left, one, "1")
    val () = reads (right, two, "2")

    (* The bus of the color screen fails within a text, which is there in the end. *)
    val () = done (Spi.exchange (bus, 0, fn room =>
      (Pin.set (command, false); Buffer.buildInto (room, <<0xF0:u8, 0x86:u8, 3:u8, 0:u8>>))))
    val () = finishSpi (bus, fn _ => true)
    val () = show (color, "3")
    val () = readsColor (devices, color, "3")

    (* A line is as long as its own glass is wide. *)
    val () = show (color, "123456789")
    val () = readsColor (devices, color, "1234567")

    (* From a text to pictures with the same screen, and a screen that nothing has started
       yet takes no picture. *)
    val dots = Screen.box (8, 8, Color.rgb (255, 255, 255))
    val () = done (Screen.show (one, 120, 56, dots))
    val () = show (one, "4")
    val () = reads (left, one, "4")
    val () = done (I2c.exchange (right, 0, fn room => Buffer.buildInto (room, <<0xF2:u8>>)))
    val () = finish (right, fn _ => true)
  in
    holds (case Screen.show (Screen.create right, 0, 0, dots) of Err Screen.Unexpected => true | _ => false)
  end
