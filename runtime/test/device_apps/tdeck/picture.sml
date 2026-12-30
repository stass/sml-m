(* A picture by which a person sees whether the T-Deck's screen is set as its glass is: a
   box of one color in each corner with its name beside it, and between them a line in each
   font.  A black screen, and then the picture, comes before the light. *)
val red = Color.rgb (255, 0, 0)
val green = Color.rgb (0, 255, 0)
val blue = Color.rgb (0, 0, 255)
val white = Color.rgb (255, 255, 255)
val yellow = Color.rgb (255, 255, 0)

val side = 40

fun corners (width, height) =
  let
    fun left (color, name, top) =
      [ (0, top, Screen.box (side, side, color)), (side + 8, top + 12, Screen.text (Screen.medium, name)) ]
    fun right (color, name, top) =
      let val words = Screen.text (Screen.medium, name)
      in [ (width - side, top, Screen.box (side, side, color))
         , (width - side - 8 - #1 (Screen.size words), top + 12, words) ] end
    val low = height - side
  in
    List.concat [ left (red, "red", 0), right (green, "green", 0), left (blue, "blue", low), right (white, "white", low) ]
  end

val lines =
  [ (60, 48, Screen.text (Screen.small, "small: SMLMicro on the T-Deck, 0123456789"))
  , (60, 64, Screen.colors (yellow, blue, Screen.text (Screen.medium, "medium, yellow on blue")))
  , (60, 88, Screen.text (Screen.large, "large text"))
  , (60, 128, Screen.text (Screen.digits, "12:34")) ]

fun shown (_, []) = Ok ()
  | shown (screen, (x, y, picture) :: rest) =
      case Screen.show (screen, x, y, picture) of
        Ok () => shown (screen, rest)
      | Err error => Err error

fun forever () = ( Process.sleep (Time.fromSeconds 3600); forever () )

fun main ({bus : Spi.device, command : Pin.output, light : Pin.output}, _) =
  case Screen.start (Screen.createColor (Screen.tdeck, {bus = bus, command = command})) of
    Err error => Log.line (Screen.explain error)
  | Ok screen =>
      case shown (screen, List.append (corners (Screen.width screen, Screen.height screen), lines)) of
        Err error => Log.line (Screen.explain error)
      | Ok () => ( Pin.set (light, true); Log.line "the picture is there"; forever () )
