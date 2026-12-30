(* When each frame returns, by what the program says then. *)
val white = Color.rgb (255, 255, 255)
fun things x = [(x, 8, Screen.box (4, 4, white)), (0, 60, Screen.box (24, 3, white))]

fun main {part : I2c.device} =
  let
    val screen = Screen.create part
    fun framed (x, words) = (Screen.frame (screen, things x); Log.line words)
    fun turns 30 = ()
      | turns x = (framed (x, "frame"); turns (x + 1))
  in
    framed (100, "first")
  ; turns 0
  ; Process.sleep (Time.fromMilliseconds 50)
  ; framed (40, "late")
  ; framed (41, "behind a late one")
  ; framed (41, "behind one, the same")
  ; Screen.print (screen, "a")
  ; Log.line "printed"
  ; framed (42, "behind a print")
  ; ignore (Screen.clear screen)
  ; Log.line "cleared"
  ; framed (43, "behind a clear")
  end
