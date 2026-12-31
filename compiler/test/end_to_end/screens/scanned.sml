(* Thirty frames of one unchanged picture on the 25 LEDs, and then a show, whose outcome is said. *)
val white = Color.rgb (255, 255, 255)
val corner = Screen.picture ["111", "100", "100"]

fun frames (_, 0) = ()
  | frames (screen, left) = (Screen.frame (screen, [(0, 0, corner), (3, 4, Screen.box (2, 1, white))]); frames (screen, left - 1))

fun main ((), _) =
  let val screen = Screen.grid Services.screen in
    frames (screen, 30)
  ; Log.line (case Screen.show (screen, 4, 0, Screen.box (1, 1, white)) of Ok () => "shown" | Err error => Screen.explain error)
  end
