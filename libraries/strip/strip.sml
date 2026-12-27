(* Strip: pictures and effects on a strip of color LEDs, a panel, or a single LED,
   which is a strip of one. *)
structure Strip :> sig
  (* Gives every pixel the color that the function says for its number, from 0, and
     shows them at once.  Once it returns the strip has taken the picture for the
     wire, on which nothing answers.  While the strip still sends an earlier one, it
     waits. *)
  val draw : ColorLed.strip * (int -> u32) -> unit

  (* Draws one color on every pixel. *)
  val fill : ColorLed.strip * u32 -> unit

  (* A rainbow along the strip that moves on with each step: the color at a step of
     the pixel of a number, for draw.  It comes round every 32 pixels, and every 256
     steps. *)
  val rainbow : int -> int -> u32
end = struct
  fun pause () = Process.sleep (Time.fromMilliseconds 1)

  fun set (strip, pixel, color) =
    case ColorLed.set (strip, pixel, color) of
      Ok () => ()
    | Err ColorLed.Set.Busy => (pause (); set (strip, pixel, color))
    | Err ColorLed.Set.Range => General.unreachable ()

  fun show strip =
    case ColorLed.show strip of
      Ok () => ()
    | Err ColorLed.Show.Busy => (pause (); show strip)

  fun draw (strip, color) =
    let
      val pixels = ColorLed.length strip
      fun from pixel =
        if pixel = pixels then show strip
        else (set (strip, pixel, color pixel); from (pixel + 1))
    in
      from 0
    end

  fun fill (strip, color) = draw (strip, fn _ => color)

  fun rainbow step pixel = Color.wheel (step mod 256 + 8 * pixel)
end
