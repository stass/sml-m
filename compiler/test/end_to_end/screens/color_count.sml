val red = Color.rgb (255, 0, 0)
val yellow = Color.rgb (255, 255, 0)
val blue = Color.rgb (0, 0, 255)

fun count (screen, n) =
  let
    val field = Screen.left (320, Screen.text (Screen.large, Int.toString n))
  in
    case Screen.show (screen, 0, 100, Screen.colors (yellow, blue, field)) of
      Ok () => (Process.sleep (Time.fromSeconds 1); count (screen, n + 1))
    | Err error => Log.line (Screen.explain error)
  end

fun main {bus : Spi.device, command : Pin.output, light : Pin.output} =
  case Screen.start (Screen.createColor (Screen.tdeck, {bus = bus, command = command})) of
    Err error => Log.line (Screen.explain error)
  | Ok screen =>
      case Screen.show (screen, 0, 0, Screen.box (320, 10, red)) of
        Err error => Log.line (Screen.explain error)
      | Ok () => ( Pin.set (light, true); count (screen, 0) )
