(* A fan that runs from 26 degrees on, and the temperature on a small screen.  The fan is
   switched every two seconds, also while the screen does not answer. *)
fun measure (climate, fan) =
  case Dht11.read climate of
    Ok {temperature, humidity = _} =>
      let val degrees = Int.quot (temperature, 1000) in
        Pin.set (fan, degrees >= 26);
        Int.toString degrees ^ " \u00B0C"
      end
  | Err _ => (Pin.set (fan, false); "no reading")

(* A line is as wide as the glass, so a shorter text leaves nothing of a longer one. *)
fun show (screen, words) =
  Screen.show (screen, 0, 0, Screen.left (Screen.width screen, Screen.text (Screen.medium, words)))

(* One try: the screen is started where it was not, and shows the words.  What comes back
   is the screen to go on with. *)
fun try (screen, isStarted, words) =
  let
    val* screen = if isStarted then Ok screen else Screen.start screen
    val* () = show (screen, words)
  in
    Ok screen
  end

fun run (climate, fan, screen, isStarted) =
  let
    val () = Process.sleep (Time.fromSeconds 2)
    val words = measure (climate, fan)
  in
    case try (screen, isStarted, words) of
      Ok screen => run (climate, fan, screen, true)
    | Err error => (Log.line (Screen.explain error); run (climate, fan, screen, false))
  end

fun main {climate : Dht11.sensor, fan : Pin.output, oled : I2c.device} =
  run (climate, fan, Screen.create oled, false)
