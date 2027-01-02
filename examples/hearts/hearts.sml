(* Press A, and a heart appears for a second on every other micro:bit that runs this
   program nearby. *)
val heart = Grid.picture ["01010",
                          "11111",
                          "11111",
                          "01110",
                          "00100"]
val dark = Grid.picture ["00000", "00000", "00000", "00000", "00000"]

fun show picture = ignore (Grid.show (Services.screen, picture))

fun run (radio, a, button) =
  let val button = Button.step (button, Button.down a) in
    if Button.pressed button then Radio.send (radio, "heart") else ();
    case Radio.heard radio of
      SOME (Radio.Text "heart") =>
        (show heart; Process.sleep (Time.fromSeconds 1); show dark)
    | _ => Process.sleep (Time.fromMilliseconds 10);
    run (radio, a, button)
  end

fun main {radio : Radio.radio, a : Pin.input} = run (radio, a, Button.released)
