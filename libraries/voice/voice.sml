(* Voice: what a microphone recorded, or any sound of recorded speech, from board to board,
   over Bluetooth, with no pairing.  The project file's line of it is voice = "RADIO", or
   voice = { at = "RADIO", group = 7 } where several groups of boards are in one room, and a
   program may have such a line for the library radio beside it.  Every board of the group
   that listens hears what one sends, and nobody answers that it did.  Anybody in range can
   hear a voice, keep it and send one, in every group, so nothing said here is a secret or
   proves who said it. *)
structure Voice :> sig
  (* The board's radio, as main takes it.  It listens from the program's start on. *)
  type radio = Packet.voice

  (* Sends the recordings of a sound, all of them twice, which takes two thirds of the time
     that was spoken, and returns when the last part is on its way.  A tone in it is not
     sent, and nothing behind its first 255 blocks, which are 7.7 seconds of a recording, or
     10.2 by the codec gsm.  A board that sends hears nobody. *)
  val send : radio * Sound.sound -> unit

  (* heard (radio, length).  NONE at once where nobody's voice is there.  Where one is, it is
     waited for until it is whole or has ended, for no longer than length, in thousandths of
     a second.  Then it is a sound that is no longer than that either, with a silence for
     each part that was lost, or NONE where more than a quarter was.  It has one block at the
     most for each 30 thousandths of the length, so of very short ones it is over sooner.  A
     voice that began while the program was busy is heard too, as it is said twice. *)
  val heard : radio * int -> Sound.sound option
end = struct
  type radio = Packet.voice

  (* A message is a row of recorded blocks, and each block is a packet, with a number that
     all of a message share, its place among them and how many they are. *)
  val form = 0w4 : u8
  val mostBlocks = 255

  fun pause milliseconds = Process.sleep (Time.fromMilliseconds milliseconds)

  fun sendBlock (place as (radio, number, part, parts), block) =
    case Packet.sendBlock (radio, fn room =>
           Buffer.buildInto (room,
             <<number:u32le, 0:u8, part:u8, parts:u8, form:u8, block:bytes>>)) of
      Ok () => ()
    | Err Packet.SendBlock.Busy => (pause 5; sendBlock (place, block))
    | Err (Packet.SendBlock.Callback _) => General.unreachable ()

  (* What is no block of a codec is silent and takes no time.  An empty one stands for it,
     since it may be longer than a packet. *)
  val silent = Bytes.empty

  fun sendFrom (place as (radio, number, part, parts), blocks) =
    case blocks of
      [] => ()
    | block :: rest =>
        if part = parts then ()
        else
          ( sendBlock (place, if Sound.samplesOf block = 0 then silent else block)
          ; sendFrom ((radio, number, part + 0w1, parts), rest) )

  fun send (radio, sound) =
    let
      val blocks = Sound.blocks sound
      val parts = U8.fromInt (Int.min (List.length blocks, mostBlocks))
      val number = U32.fromInt (Random.below 2147483647)
      fun round () = sendFrom ((radio, number, 0w0, parts), blocks)
    in
      round (); round ()
    end

  (* No codec's full block is played in less than the one, and none in more than the other,
     in thousandths of a second. *)
  val shortBlock = 30
  val longBlock = 40

  (* A message that is silent for so long is over. *)
  fun soon () = Time.deadline (Time.fromMilliseconds 300)

  (* What is being heard: its number, how many parts it says it has, a place for each that is
     waited for, with the block that came for it, and the moment at which it has to be over. *)
  type message = {number : u32, parts : u8, places : bytes option array, limit : Time.instant}

  (* What the oldest packet was: none, one of somebody else's, one of the message for which
     there is no empty place, or one that was kept, with the samples it is played as. *)
  datatype packet = Nothing | Other | Again | Kept of int

  (* A block is copied once and only where it is kept, since a stranger's packets, and all
     that are said a second time, come through here too. *)
  fun next (radio, {number, parts, places, ...} : message) =
    case Packet.takeBlock (radio, fn packet =>
           case packet of
             <<its:u32le, _:u8, part:u8, ^parts:u8, _:u8, block:bytes>> =>
               let val part = U8.toInt part in
                 if its <> number then Other
                 else if part >= Array.length places then Again
                 else case Array.sub (places, part) of
                   SOME _ => Again
                 | NONE =>
                     let val kept = Bytes.copyHeap block in
                       Array.update (places, part, SOME kept);
                       Kept (Sound.samplesOf kept)
                     end
               end
           | _ => Other) of
      Ok packet => packet
    | Err Packet.TakeBlock.Empty => Nothing

  (* Waits until each place is filled or the message is over, and answers how many are and how
     many samples the longest block has. *)
  fun gather (radio, message as {places, limit, ...} : message, filled, longest, silent) =
    if filled = Array.length places orelse Time.reached limit orelse Time.reached silent then
      (filled, longest)
    else
      case next (radio, message) of
        Nothing => (pause 10; gather (radio, message, filled, longest, silent))
      | Other => gather (radio, message, filled, longest, silent)
      | Again => gather (radio, message, filled, longest, soon ())
      | Kept samples =>
          gather (radio, message, filled + 1, Int.max (longest, samples), soon ())

  fun silence samples = Sound.tone (0, samples div 8)

  (* The places as one sound of so many samples at the most, up to the first that is played in
     more than are left.  A place that is empty is a silence as long as the longest block. *)
  fun joined (places, longest, most) =
    let
      fun samplesAt place =
        case Array.sub (places, place) of
          SOME block => Sound.samplesOf block
        | NONE => longest
      fun fitting (place, left) =
        if place = Array.length places orelse samplesAt place > left then place
        else fitting (place + 1, left - samplesAt place)
      fun front (0, blocks, behind) = Sound.ofBlocks blocks :: behind
        | front (place, blocks, behind) =
            case Array.sub (places, place - 1) of
              SOME block => front (place - 1, block :: blocks, behind)
            | NONE => front (place - 1, [], silence longest :: Sound.ofBlocks blocks :: behind)
    in
      Sound.row (front (fitting (0, most), [], []))
    end

  (* The first packet of a message, whichever of its blocks it is. *)
  fun first packet =
    case packet of
      <<number:u32le, _:u8, part:u8, parts:u8, _:u8, block:bytes>> =>
        SOME (number, part, parts, Bytes.copyHeap block)
    | _ => NONE

  fun heard (radio, length) =
    case Packet.takeBlock (radio, first) of
      Err Packet.TakeBlock.Empty => NONE
    | Ok NONE => NONE
    | Ok (SOME (number, part, parts, block)) =>
        let
          val length = Int.max (0, Int.min (length, mostBlocks * longBlock))
          val most = (length + shortBlock - 1) div shortBlock
          val places = Array.array (Int.min (U8.toInt parts, most), NONE)
          val message =
            {number = number, parts = parts, places = places,
             limit = Time.deadline (Time.fromMilliseconds length)}
          val (filled, samples) =
            if U8.toInt part >= Array.length places then (0, 0)
            else (Array.update (places, U8.toInt part, SOME block); (1, Sound.samplesOf block))
          val (filled, samples) = gather (radio, message, filled, samples, soon ())
        in
          Packet.dropVoice (radio, number);
          if filled = 0 orelse 4 * filled < 3 * Array.length places then NONE
          else SOME (joined (places, samples, 8 * length))
        end
end
