(* The room's temperature and humidity on a small screen, read every two seconds.  A
   screen that does not answer is looked for again each second. *)
fun tenths thousandths =
  (if thousandths < 0 then "-" else "") ^ Int.toString (abs thousandths div 1000)
  ^ "." ^ Int.toString (abs thousandths mod 1000 div 100)

fun lines climate =
  case Dht11.read climate of
    Ok {temperature, humidity} => (tenths temperature ^ " C", Int.toString (humidity div 1000) ^ " %")
  | Err _ => ("no sensor", "")

fun find (climate, screen) =
  case Oled.start screen of
    Ok oled => show (climate, screen, oled)
  | Err _ => (Process.sleep (Time.fromSeconds 1); find (climate, screen))

and show (climate, screen, oled) =
  let
    val () = Process.sleep (Time.fromSeconds 2)
    val (upper, lower) = lines climate
  in
    case (Oled.text (oled, 0, upper), Oled.text (oled, 1, lower)) of
      (Ok (), Ok ()) => show (climate, screen, oled)
    | _ => find (climate, screen)
  end

fun main ({climate : Pulse.line, screen : I2c.device}, _) = find (climate, screen)
