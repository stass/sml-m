(* The room's temperature and humidity on a small screen, read every two seconds.  A
   screen that does not answer is said why and looked for again each second. *)
fun tenths thousandths =
  (if thousandths < 0 then "-" else "") ^ Int.toString (abs thousandths div 1000)
  ^ "." ^ Int.toString (abs thousandths mod 1000 div 100)

fun lines climate =
  case Dht11.read climate of
    Ok {temperature, humidity} => (tenths temperature ^ " \u00B0C", Int.toString (humidity div 1000) ^ " %")
  | Err _ => ("no sensor", "")

(* A line is as wide as the glass, so a shorter text leaves nothing of a longer one. *)
fun line (screen, words) =
  Screen.left (Screen.width screen, Screen.text (Screen.medium, words))

fun find (climate, wires) =
  case Screen.start (Screen.ssd1306 wires) of
    Ok screen => show (climate, wires, screen)
  | Err error => again (climate, wires, error)

and again (climate, wires, error) =
  ( Log.line (Screen.explain error); Process.sleep (Time.fromSeconds 1); find (climate, wires) )

and show (climate, wires, screen) =
  let
    val () = Process.sleep (Time.fromSeconds 2)
    val (upper, lower) = lines climate
    val both = Screen.above [line (screen, upper), line (screen, lower)]
  in
    case Screen.show (screen, 0, 0, both) of
      Ok () => show (climate, wires, screen)
    | Err error => again (climate, wires, error)
  end

fun main ({climate : Pulse.line, wires : I2c.device}, _) = find (climate, wires)
