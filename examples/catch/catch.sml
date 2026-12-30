(* Keep the ball in the air.  Two buttons move the bat, and each hit is a point. *)

val white = Color.rgb (255, 255, 255)
val ballPicture = Screen.picture ["0110", "1111", "1111", "0110"]
val batWidth = 24
val batPicture = Screen.box (batWidth, 3, white)

(* One frame, and then the next.  Once the ball is lost, this gives the score. *)
fun play (screen, left, right, batX, (x, y), (dx, dy), score) =
  let
    (* A button that is held moves the bat, as far as the edge. *)
    val batX = if Button.down left then Int.max (batX - 3, 0) else batX
    val batX = if Button.down right then Int.min (batX + 3, 128 - batWidth) else batX
    val ball = (x, y, ballPicture)
    val bat = (batX, 60, batPicture)
    (* A ball on its way up may still touch the bat.  That is no second hit. *)
    val isHit = dy > 0 andalso Screen.overlap (ball, bat)
    val score = if isHit then score + 1 else score
    (* The ball is 4 dots wide, so at 124 it is at the right edge. *)
    val dx = if x <= 0 then 2 else if x >= 124 then ~2 else dx
    val dy = if y <= 0 then 1 else if isHit then ~1 else dy
  in
    Screen.frame (screen, [(0, 0, Screen.text (Screen.small, Int.toString score)), bat, ball]);
    if y < 64 then play (screen, left, right, batX, (x + dx, y + dy), (dx, dy), score)
    else score
  end

(* One game after another.  The ball comes from the top, at a place by chance. *)
fun games (screen, left, right) =
  let val score = play (screen, left, right, 52, (Random.below 125, 0), (2, 1), 0) in
    Screen.print (screen, "Game over\nscore " ^ Int.toString score);
    Process.sleep (Time.fromSeconds 2);
    games (screen, left, right)
  end

fun main {oled : I2c.device, left : Pin.input, right : Pin.input} =
  games (Screen.create oled, left, right)
