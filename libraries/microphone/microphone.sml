(* Microphone: how loud it is around the board, by a microphone of its own.  The project
   file's line of it is microphone = "MICROPHONE".  Nobody listens until the program
   asks, and where the board has a light beside its microphone it is lit from then on. *)
structure Microphone :> sig
  (* A microphone, as main takes it. *)
  type microphone = Samples.input

  (* The loudest moment since the last call, in decibels: some 60 are a person who speaks
     beside the board, and a clap is above 80.  The figure is good to a few.  It waits
     until there is one: some hundredths of a second where the microphone was off, and up
     to 8 thousandths behind the last call.  What waitFor listened to counts as asked for:
     it answers what came behind the noise that waitFor returned for. *)
  val loudness : microphone -> int

  (* Returns once it was louder than so many decibels, behind a moment at which it was not.
     An echo that comes back loud is a second sound: a program that wants one answer to
     one clap sleeps some 300 thousandths of a second before it waits again.  It waits
     for good where it is never as quiet as that: ask for more decibels than loudness
     answers in a quiet room. *)
  val waitFor : microphone * int -> unit

  (* Stops listening, and the light goes out.  The next call of another function listens
     again. *)
  val rest : microphone -> unit
end = struct
  type microphone = Samples.input

  val resting = 0
  val measuring = 1

  (* Listens already where it did, and then this changes nothing. *)
  fun listen (microphone, what) =
    case Samples.listen (microphone, what) of
      Ok () => ()
    | Err Samples.Listen.Range => General.unreachable ()

  fun pause milliseconds = Process.sleep (Time.fromMilliseconds milliseconds)

  (* What the microphone measures comes every 8 thousandths of a second. *)
  fun next microphone =
    case Samples.loudness microphone of
      Ok decibels => decibels
    | Err Samples.Loudness.Empty => (pause 8; next microphone)

  (* Looks fifty times a second until a figure is what is waited for.  Nothing loud is
     missed, as each is the loudest since the one before. *)
  fun until (microphone, isIt) =
    if isIt (next microphone) then () else (pause 20; until (microphone, isIt))

  fun loudness microphone = (listen (microphone, measuring); next microphone)

  fun waitFor (microphone, decibels) =
    ( listen (microphone, measuring)
    ; until (microphone, fn heard => heard <= decibels)
    ; until (microphone, fn heard => heard > decibels) )

  fun rest microphone = listen (microphone, resting)
end
