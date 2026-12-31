val ship = Screen.lines (9, 16, [[(4, 0), (7, 8), (4, 6), (1, 8), (4, 0)]])

fun main {oled : I2c.device} =
  case Screen.start (Screen.create oled) of
    Ok screen => ignore (Screen.show (screen, 0, 0, ship))
  | Err _ => ()
