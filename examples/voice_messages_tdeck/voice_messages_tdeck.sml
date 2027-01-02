(* Hold the trackball down, speak, and let go: the other boards nearby that run a voice
   messenger say it.  Any key says the last one that came again.  The T-Deck has no light
   that shows when its microphone is on, so the screen says it, for as long as it is. *)

val longest = 4000  (* thousandths of a second *)

(* The word is on the screen once this returns. *)
fun show (screen, word) =
  let val letters = Screen.text (Screen.large, word)
  in Screen.frame (screen, [((Screen.width screen - #1 (Screen.size letters)) div 2, 104, letters)]) end

fun rest screen = show (screen, "Hold the ball")

fun send (microphone, voice, ball, screen) =
  let
    val () = show (screen, "Listening")
    val said = Microphone.recordWhile (microphone, longest, fn () => Button.down ball)
  in
    show (screen, "Sending");
    Voice.send (voice, said);
    rest screen
  end

fun say (speaker, screen, message) = (show (screen, "Playing"); Sound.play (speaker, message); rest screen)

fun typed keys = case Keyboard.read keys of Ok (SOME _) => true | _ => false

fun run (given as {microphone, speaker, voice, ball, keys, screen}, last) =
  if Button.down ball then (send (microphone, voice, ball, screen); run (given, last))
  else if typed keys then (say (speaker, screen, last); run (given, last))
  else
    case Voice.heard (voice, longest) of
      SOME message => (say (speaker, screen, message); run (given, message))
    | NONE => (Process.sleep (Time.fromMilliseconds 10); run (given, last))

(* Until a message has come, a key is a short tone. *)
fun main {microphone : Microphone.microphone, speaker : Sound.speaker, voice : Voice.radio,
          ball : Pin.input, keyboard : Keyboard.tdeck,
          bus : Spi.device, command : Pin.output, light : Pin.output} =
  let val screen = Screen.createColor (Screen.tdeck, {bus = bus, command = command})
  in
    rest screen;
    Pin.set (light, true);
    case Keyboard.start keyboard of
      Ok keys =>
        run ({microphone = microphone, speaker = speaker, voice = voice, ball = ball, keys = keys,
              screen = screen}, Sound.tone (880, 200))
    | Err error => Log.line (Keyboard.explain error)
  end
