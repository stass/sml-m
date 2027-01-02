(* Microphone: how loud it is around the board, and what is said there, by a microphone of
   its own.  The project file's line of it is microphone = "MICROPHONE".  Nobody listens
   until the program asks, and where the board has a light beside its microphone it is lit
   from then on. *)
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

  (* Listens for so many thousandths of a second and answers what it heard, which Sound.play
     plays.  The microphone rests behind it.  It begins late where the microphone was off: by
     some hundredths of a second, or by about an eighth on a T-Deck.  A second takes about 4,800 bytes of the heap of the
     process, or 2,200 where the microphone's line of the project file has codec = "gsm", and
     where it has no more room the process ends with a fault.  If the process
     was kept from its work for a quarter of a second, a piece is missing, and it says so
     with Log.line. *)
  val record : microphone * int -> Sound.sound

  (* The same, and it ends sooner once the function answers false, which it is asked some
     thirty times a second: fn () => Button.down a records while a button is held.  The
     last hundredths of a second before that are left out.  The function may ask for the
     loudness. *)
  val recordWhile : microphone * int * (unit -> bool) -> Sound.sound

  (* Stops listening, and the light goes out on a board that has one.  The next call of another
     function listens again. *)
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

  (* What the microphone measures comes every 8 thousandths of a second.  It is told to
     listen at each look that finds nothing, as a recording that ends meanwhile makes it
     rest. *)
  fun next microphone =
    case Samples.loudness microphone of
      Ok decibels => decibels
    | Err Samples.Loudness.Empty => (listen (microphone, measuring); pause 8; next microphone)

  (* Looks fifty times a second until a figure is what is waited for.  Nothing loud is
     missed, as each is the loudest since the one before. *)
  fun until (microphone, isIt) =
    if isIt (next microphone) then () else (pause 20; until (microphone, isIt))

  val loudness = next

  fun waitFor (microphone, decibels) =
    ( until (microphone, fn heard => heard <= decibels)
    ; until (microphone, fn heard => heard > decibels) )

  fun rest microphone = listen (microphone, resting)

  fun sayLost 0 = ()
    | sayLost milliseconds =
        Log.line ("the recording lacks " ^ Int.toString milliseconds ^ " ms: the program was late")

  (* Takes what there is of a recording, the newest block first in what it gives, until it
     is over or is wanted no more.  A block comes every 30 or 40 thousandths of a second, and what
     was lost is added up in thousandths too, eight samples each. *)
  fun gather (microphone, isWanted, newest, lost) =
    case Samples.take (microphone, Bytes.copyHeap) of
      Ok block => gather (microphone, isWanted, block :: newest, lost)
    | Err Samples.Take.Empty =>
        if isWanted () then (pause 30; gather (microphone, isWanted, newest, lost))
        else (sayLost lost; newest)
    | Err (Samples.Take.Lost samples) =>
        gather (microphone, isWanted, newest, lost + U32.toInt samples div 8)
    | Err Samples.Take.Over => (sayLost lost; newest)

  fun recordWhile (microphone, length, isWanted) =
    case Samples.record (microphone, Int.max (0, length)) of
      Err Samples.Record.Range => General.unreachable ()
    | Ok () =>
        let val newest = gather (microphone, isWanted, [], 0) in
          rest microphone;
          Sound.ofBlocks (List.rev newest)
        end

  fun record (microphone, length) = recordWhile (microphone, length, fn () => true)
end
