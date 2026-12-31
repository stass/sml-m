(* The 25 LEDs of the library's process and a panel, as screens: frames that move, that stay and
   that lie over one another, and between them each call that changes the LEDs another way.
   The second return of the process ends, which has no device, ends the app and with it the
   library's process, which never returns. *)
val white = Color.rgb (255, 255, 255)
val red = Color.rgb (255, 0, 9)
val round = Screen.picture ["0110", "1111", "1111", "0110"]

fun play (_, _, 0) = ()
  | play (screen, x, left) =
      ( Screen.frame (screen, [(x, 1, round), (3 - x, 2, Screen.box (2, 9, red)), (0, 0, Screen.colors (red, 0w0, Screen.text (Screen.small, "L")))])
      ; play (screen, if left mod 3 = 0 then x else x + 1, left - 1) )

fun holds true = ()
  | holds false = General.unreachable ()
fun done outcome = holds (case outcome of Ok _ => true | Err _ => false)

fun through screen =
  ( play (screen, ~2, 7)
  ; done (Screen.show (screen, 1, ~1, round))
  ; done (Screen.show (screen, Screen.width screen, 0, round))
  ; Screen.frame (screen, [])
  ; Screen.print (screen, "a")
  ; play (screen, 0, 2)
  ; done (Screen.start screen)
  ; done (Screen.clear screen) )

fun ends ((), inbox : unit Process.mailbox) = Process.receive inbox

(* A message that comes between an end and the next start finds nobody, so it is sent again at
   each frame.  The library alone reads the clock here: a run whose clock moves on at each reading
   by more than a row's time is no test of this, since Grid.scan then takes no picture. *)
fun stop screen = (ignore (Service.send (Services.ends, ())); Screen.frame (screen, []); stop screen)

fun main ({panel : ColorLed.strip}, _) =
  let val leds = Screen.grid Services.screen and panel = Screen.panel (panel, 8) in
    holds (Screen.width leds = 5 andalso Screen.height leds = 5)
  ; holds (Screen.width panel = 8 andalso Screen.height panel = 4)
  ; through leds
  ; through panel
  ; stop panel
  end
