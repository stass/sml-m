(* Goes through the ways of the program parrot on another board, with nobody there and without
   a sound: names a way, sends a voice of four seconds of silence, and says which of its blocks
   did not come back the first time, the second, and neither time.  Behind a stranger it also says what Voice.heard makes of
   it. *)
val parts = 133

datatype packet = Nothing | Other | Part of int

fun pause milliseconds = Process.sleep (Time.fromMilliseconds milliseconds)

fun next voice =
  case Packet.takeBlock (voice, fn packet =>
         case packet of
           <<_:i32le, _:u8, part:u8, its:u8, _:u8, _:bytes>> =>
             if U8.toInt its = parts then Part (U8.toInt part) else Other
         | _ => Other) of
    Ok packet => packet
  | Err Packet.TakeBlock.Empty => Nothing

(* Keeps in rounds the rounds in which each part came, 1, 2 or 3 for both, until nothing of the
   voice has come for half a second, and answers how many other packets came.  The parts come in
   their order, so the second round begins where a part is not behind the last one. *)
fun listen (voice, rounds, (round, last), others, until) =
  if Time.reached until then others
  else
    case next voice of
      Nothing => (pause 10; listen (voice, rounds, (round, last), others, until))
    | Other => listen (voice, rounds, (round, last), others + 1, until)
    | Part part =>
        let
          val round = if part <= last then 2 else round
          val seen = if part < parts then Array.sub (rounds, part) else 3
        in
          if seen = 0 orelse seen + round = 3 then Array.update (rounds, part, seen + round) else ();
          listen (voice, rounds, (round, part), others, Time.deadline (Time.fromMilliseconds 500))
        end

(* A line of the log has a hundred letters, so the count stands before the list. *)
fun sayMissing (what, rounds, isMissing) =
  let val missing = List.filter (fn part => isMissing (Array.sub (rounds, part))) (List.tabulate (parts, fn part => part)) in
    Log.line (String.concat
      [what, " ", Int.toString (List.length missing), ": ", String.concatWith " " (List.map Int.toString missing)])
  end

fun say (way, rounds, others) =
  ( Log.line (String.concat ["way ", Int.toString way, ", and ", Int.toString others, " packets of a stranger"])
  ; sayMissing ("not the first time", rounds, fn came => came = 0 orelse came = 2)
  ; sayMissing ("not the second", rounds, fn came => came <= 1)
  ; sayMissing ("never", rounds, fn came => came = 0) )

fun ask (voice, radio, way) =
  let val block = Bytes.tabulate (124, fn _ => 0w0) in
    Radio.sendNumber (radio, way);
    pause 3000;
    Log.line "sends";
    Voice.send (voice, Sound.ofBlocks (List.tabulate (parts, fn _ => block)));
    Log.line "has sent"
  end

(* The blocks of a sound that have something to play: an empty one stands for what was lost. *)
fun playable sound =
  List.length (List.filter (fn block => Sound.samplesOf block > 0) (Sound.blocks sound))

(* What Voice.heard answers, up to the first that has something to play, as no stranger's has. *)
fun hears (voice, until) =
  if Time.reached until then Log.line "Voice.heard: nothing"
  else
    case Voice.heard (voice, 4000) of
      NONE => (pause 10; hears (voice, until))
    | SOME sound =>
        case playable sound of
          0 => (Log.line "Voice.heard: a sound of nothing"; hears (voice, until))
        | blocks => Log.line (String.concat ["Voice.heard: ", Int.toString blocks, " blocks"])

fun main {voice : Voice.radio, radio : Radio.radio} =
  let
    fun soon seconds = Time.deadline (Time.fromSeconds seconds)
    fun each way =
      let val rounds = Array.array (parts, 0) in
        ask (voice, radio, way);
        say (way, rounds, listen (voice, rounds, (1, ~1), 0, soon 15));
        pause 1000
      end
  in
    List.app each [0, 1, 2, 3, 4];
    ask (voice, radio, 4);
    hears (voice, soon 20);
    Radio.sendNumber (radio, 0);
    Log.line "asked them all"
  end
