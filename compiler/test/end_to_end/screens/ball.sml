(* Keep the ball in the air.  Two buttons move the bat. *)
val white = Color.rgb (255, 255, 255)
val round = Screen.picture ["0110", "1111", "1111", "0110"]
val flat = Screen.box (24, 3, white)

fun play (screen, left, right, place, (x, y), (dx, dy), score) =
  let
    val place = if Button.down left then Int.max (place - 3, 0) else place
    val place = if Button.down right then Int.min (place + 3, 104) else place
    val ball = (x, y, round)
    val bat = (place, 60, flat)
    val hit = dy > 0 andalso Screen.overlap (ball, bat)
    val score = if hit then score + 1 else score
    val dx = if x <= 0 then 2 else if x >= 124 then ~2 else dx
    val dy = if y <= 0 then 1 else if hit then ~1 else dy
  in
    Screen.frame (screen, [(0, 0, Screen.text (Screen.small, Int.toString score)), bat, ball]);
    if y < 64 then play (screen, left, right, place, (x + dx, y + dy), (dx, dy), score)
    else play (screen, left, right, place, (2 * Random.below 63, 0), (dx, 1), 0)
  end

fun main {oled : I2c.device, left : Pin.input, right : Pin.input} =
  play (Screen.create oled, left, right, 52, (60, 0), (2, 1), 0)
