(* Sound: effects, and what a microphone recorded, for a board with a loudspeaker of its
   own.  A sound is a value, made once and played as often as you like.  A speaker plays
   one sound at a time, and the newest wins.  For a buzzer on a pin there is the library
   tone.

   A pitch is a number of hertz, held to 20 to 4000, and a length is in thousandths of a
   second, held to 0 to a day. *)
structure Sound :> sig
  (* The loudspeaker, as main takes it. *)
  type speaker = Samples.output

  type sound

  (* tone (pitch, length).  A pitch of 0 or less is a rest. *)
  val tone : int * int -> sound

  (* sweep (from, to, length) goes evenly from one pitch to the other. *)
  val sweep : int * int * int -> sound

  (* Sounds one behind the other, with no gap.  Of no sounds it is one that is over at
     once. *)
  val row : sound list -> sound

  (* Stops what sounds, plays this and returns when it has been heard to its end.  The
     process does nothing else meanwhile, and a message waits in its mailbox.  If the
     speaker had nothing to play in the middle of the sound, as another process or an
     interrupt kept the samples from it, it says how often with Log.line. *)
  val play : speaker * sound -> unit

  (* Stops what sounds, begins this and returns while it plays.  The speaker has room for
     a quarter of a second ahead: a sound that is no longer is not waited for, and a longer
     one is until its last part has found room.  When the process ends, what it began is
     played to its end, or cut off where the speaker's line of the project file has
     end = "cut".  A process that is started behind it waits for that before its first
     sound. *)
  val start : speaker * sound -> unit

  (* Stops what sounds, and returns. *)
  val stop : speaker -> unit

  (* For a library that records or sends speech: a sound of recorded blocks, as Samples.take
     lends them, in their order, by either codec.  What is no such block is silent and takes
     no time.  One of no bytes stands between two recordings. *)
  val ofBlocks : bytes list -> sound

  (* The recorded blocks of a sound in their order, without the tones in it, and with one of
     no bytes between two recordings. *)
  val blocks : sound -> bytes list

  (* How many samples a recorded block is played as, 8,000 to a second, or 0 for what is no
     such block.  Its length says it, whatever its bytes are. *)
  val samplesOf : bytes -> int
end = struct
  type speaker = Samples.output

  (* A piece of a sound.  A wave has a count of samples above 0, its pitch goes from one to
     the other, and 0 is a rest. *)
  datatype piece = Wave of {from : int, to : int, count : int} | Speech of bytes list

  (* Pieces one behind the other. *)
  type sound = piece list

  val longest = 86400000        (* in thousandths of a second: a day *)

  fun piece (from, to, length) =
    if length <= 0 then []
    else [Wave {from = from, to = to, count = 16 * Int.min (length, longest)}]

  fun audible pitch = Int.max (20, Int.min (4000, pitch))

  fun sweep (from, to, length) = piece (audible from, audible to, length)

  fun tone (pitch, length) =
    if pitch <= 0 then piece (0, 0, length) else sweep (pitch, pitch, length)

  val row = List.concat

  (* What stands between two recordings: the speaker plays a block by the codec gsm on from the
     one before it, and behind this one as the first of a recording. *)
  val nothing = Bytes.empty

  fun ofBlocks [] = []
    | ofBlocks blocks = [Speech blocks]

  fun blocks [] = []
    | blocks (Wave _ :: rest) = blocks rest
    | blocks (Speech speech :: rest) =
        case blocks rest of [] => speech | later => speech @ nothing :: later

  (* A block by the codec gsm is 65 bytes, or 33 with the first half of it.  One by adpcm has
     a first sample in 4 bytes, and two in each byte behind them. *)
  fun samplesOf block =
    case Bytes.length block of
      65 => 320
    | 33 => 160
    | length =>
        if length < 4 orelse length > 124 orelse length mod 4 <> 0 then 0
        else 1 + 2 * (length - 4)

  (* Samples of one level, as the telephone's law writes them.  A wave goes an eighth of the
     full scale up and as much down: at the full scale a small loudspeaker would get far more
     than is good for it. *)
  val run = 64
  fun flat sample = Bytes.tabulate (run, fn _ => sample)
  val high = flat 0wxAF
  val low = flat 0wx2F
  val silence = flat 0wxFF

  (* Half a wave is over when its pitch, added up once for each sample, comes to this. *)
  val half = 8000

  (* A place in a sound: what is left of it, with so many samples done of its first piece,
     and the half wave that is begun, whether it is up, with the samples that it still has
     and what the next one has of its sum already. *)
  type place = {left : sound, done : int, up : bool, still : int, sum : int}

  fun beginning sound : place = {left = sound, done = 0, up = false, still = 0, sum = 0}

  (* Where no sample is done this is the first pitch.  The product of a long sweep has no
     room in an int. *)
  fun pitchAt ({from, to, count}, done) =
    if from = to then from
    else from + I64.toInt (I64.fromInt (to - from) * I64.fromInt done div I64.fromInt count)

  (* Writes the next samples of waves, as many as there is room for or stand before the next
     speech, and gives the place behind them.  A half wave keeps the pitch that it began
     with and goes on across the end of a room, so no room's size is heard. *)
  fun write (_, _, [], _, _, _, _) = beginning []
    | write (_, _, left as Speech _ :: _, _, _, _, _) = beginning left
    | write (room, free, left as Wave first :: rest, done, up, still, sum) =
        wave (room, free, first, left, rest, done, up, still, sum)

  (* The same within the first piece, which is taken apart once and not for each half wave. *)
  and wave (_, 0, _, left, _, done, up, still, sum) =
        {left = left, done = done, up = up, still = still, sum = sum}
    | wave (room, free, first as {from, count, ...}, left, rest, done, up, still, sum) =
        if still = 0 then
          if from = 0 then wave (room, free, first, left, rest, done, up, count, 0)
          else
            let
              val pitch = pitchAt (first, done)
              val samples = (half - sum + pitch - 1) div pitch
            in
              wave (room, free, first, left, rest, done, not up, samples,
                    sum + samples * pitch - half)
            end
        else
          let
            val now = Int.min (Int.min (still, count - done), Int.min (free, run))
            val level = if from = 0 then silence else if up then high else low
            val samples = Bytes.slice (level, 0, now)
          in
            case Buffer.buildInto (room, <<samples:bytes>>) of
              Err _ => General.unreachable ()
            | Ok () =>
                if done + now = count then write (room, free - now, rest, 0, false, 0, 0)
                else wave (room, free - now, first, left, rest, done + now, up, still - now, sum)
          end

  val block = 512               (* samples: the room that is lent at once *)

  fun rest length = Process.sleep (Time.fromMilliseconds length)

  (* Asks until the speaker says yes and answers what it says, every 8 thousandths of a
     second, which is how often its hardware is handed samples. *)
  fun until (ask, speaker) =
    case ask speaker of
      Ok said => said
    | Err _ => (rest 8; until (ask, speaker))

  (* How long to rest where the speaker has no room, in thousandths of a second: until there
     is some for all that is left, at 32 for a block, and at the most until half of it is
     free, while the other half still plays. *)
  fun restFor ({left, done, ...} : place) =
    let
      fun samples (_, 2048) = 2048
        | samples (Wave {count, ...} :: rest, known) = samples (rest, Int.min (2048, known + count))
        | samples (_, known) = known
    in
      (samples (left, ~done) + block - 1) div block * 32
    end

  (* As restFor, of blocks of speech, which last 30 to 40 thousandths of a second: where the
     rest was too short, the speaker is asked again.  No more than half of the room is waited
     for. *)
  fun restForSpeech (_, 4) = 128
    | restForSpeech ([], known) = known * 32
    | restForSpeech (_ :: rest, known) = restForSpeech (rest, known + 1)

  fun handSpeech (_, []) = ()
    | handSpeech (speaker, blocks as block :: later) =
        case Samples.sendRecorded (speaker, fn room =>
               (ignore (Buffer.buildInto (room, <<block:bytes>>)); Ok ())) of
          Ok () => handSpeech (speaker, later)
        | Err Samples.SendRecorded.Busy =>
            (rest (restForSpeech (blocks, 0)); handSpeech (speaker, blocks))
        | Err (Samples.SendRecorded.Callback ()) => General.unreachable ()

  (* Hands all of a sound over.  The place behind a block comes back by a ref, since what
     fills a room can give no value back. *)
  fun hand (_, {left = [], ...} : place) = ()
    | hand (speaker, {left = Speech blocks :: rest, ...}) =
        ( handSpeech (speaker, blocks)
        ; case rest of Speech _ :: _ => handSpeech (speaker, [nothing]) | _ => ()
        ; hand (speaker, beginning rest) )
    | hand (speaker, place as {left, done, up, still, sum}) =
      let val behind = ref place in
        case Samples.send (speaker, fn room =>
               (behind := write (room, block, left, done, up, still, sum); Ok ())) of
          Ok () => hand (speaker, !behind)
        | Err Samples.Send.Busy => (rest (restFor place); hand (speaker, place))
        | Err (Samples.Send.Callback ()) => General.unreachable ()
      end

  fun stop speaker = until (Samples.cut, speaker)

  fun start (speaker, sound) =
    ( stop speaker
    ; hand (speaker, beginning sound) )

  fun sayGaps 0 = ()
    | sayGaps gaps =
        Log.line ("the sound had gaps: " ^ Int.toString gaps ^ ", the program was late")

  fun play (speaker, sound) =
    ( start (speaker, sound)
    ; sayGaps (until (Samples.over, speaker)) )
end
