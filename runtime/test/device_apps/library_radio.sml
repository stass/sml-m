(* Messages between the runners' board and a parrot, by the library that ships: what each
   form is when it was sent, heard and said once more, what a stranger can send, and ten
   messages at once to a program with room for eight, whose repeats bring the rest. *)

(* Sixty letters, and then enough of two bytes each for more than there is room for: 123
   bytes of it go. *)
val sixty = "abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefgh"
val two = "\195\169\195\169"
val accents = String.concat [two, two, two, two]
val whole = String.concat [sixty, "!", accents, accents, accents, two, two, two, "\195\169"]
val long = whole ^ accents

fun shown (Radio.Text text) =
      if text = whole then "as much as goes"
      else "text " ^ Int.toString (String.size text) ^ " " ^ text
  | shown (Radio.Number number) = "number " ^ Int.toString number
  | shown (Radio.Named (name, number)) = "named " ^ name ^ " " ^ Int.toString number

fun pause () = Process.sleep (Time.fromMilliseconds 20)

(* The next message, for which it waits two seconds: on a board that is slow enough a message
   is over before there is room for it. *)
fun within (_, 0) = Radio.Text "none came"
  | within (radio, left) =
      case Radio.heard radio of
        SOME message => message
      | NONE => (pause (); within (radio, left - 1))
fun next radio = within (radio, 100)

fun say message = Log.line (shown message)

(* What comes of so many calls. *)
fun all (radio, 0) = ()
  | all (radio, left) =
      ( case Radio.heard radio of SOME message => say message | NONE => Log.line "nothing"
      ; all (radio, left - 1) )

fun some (_, 0) = ()
  | some (radio, left) = (say (next radio); some (radio, left - 1))

datatype event = Heard | Tick

(* The next message, for which it looks when the radio's watch says so and at no tick,
   which only has the runner's clock go on, for two seconds. *)
fun told (_, _, 0) = Radio.Text "none came"
  | told (radio, self, left) =
      case Process.receive self of
        Heard =>
          (case Radio.heard radio of SOME message => message | NONE => told (radio, self, left))
      | Tick => told (radio, self, left - 1)

fun main ({radio : Radio.radio}, self) =
  ( Radio.send (radio, "heart")
  ; say (next radio)
  ; Radio.send (radio, "")
  ; Radio.send (radio, long)
  ; Radio.sendNumber (radio, ~2147483648)
  ; Radio.sendNumber (radio, 2147483647)
  ; Radio.sendNamed (radio, "temp", ~5)
  ; Radio.sendNamed (radio, accents ^ accents ^ "c", 7)
  ; some (radio, 6)
  ; Radio.send (radio, "strangers")
  ; say (next radio)
  ; some (radio, 4)
  ; all (radio, 4)
  ; Radio.send (radio, "burst")
  ; some (radio, 10)
  ; all (radio, 1)
  ; ignore (Process.watch (radio, self, Heard))
  ; ignore (Process.sendEvery (self, Time.fromMilliseconds 20, Tick))
  ; Radio.send (radio, "watched")
  ; say (told (radio, self, 100)) )
