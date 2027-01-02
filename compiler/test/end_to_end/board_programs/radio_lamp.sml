fun light (lamp, isOn) = Pin.set (lamp, not isOn)

fun run (radio, button, lamp, finger) =
  let val finger = Button.step (finger, Button.down button) in
    if Button.pressed finger then Radio.send (radio, "heart") else ();
    case Radio.heard radio of
      SOME (Radio.Text "heart") =>
        (light (lamp, true); Process.sleep (Time.fromSeconds 1); light (lamp, false))
    | _ => Process.sleep (Time.fromMilliseconds 10);
    run (radio, button, lamp, finger)
  end

fun main {radio : Radio.radio, button : Pin.input, lamp : Pin.output} =
  (light (lamp, false); run (radio, button, lamp, Button.released))
