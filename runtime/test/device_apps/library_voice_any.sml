(* Whatever strangers say by chance, a voice that is heard is no longer than was asked for, has
   no more blocks than there are places for, and each of them as it was said.  The heap has
   room for one message of four seconds and little more. *)

(* Packets of a stranger's (runtime/test/runner_voice.h): few numbers and counts, so that
   messages mix and agree now and then, though more numbers than are remembered, and the
   lengths of both codecs' blocks among others. *)
fun order voice =
  let
    val lengths = Vector.fromList [124, 124, 65, 33, 33, 20, 4, 0, 5, Random.below 125]
    val counts = Vector.fromList [1, 7, 40, 200, 255]
    val steps = Vector.fromList [1, 1, 1, 0, 2]
    val parts = Vector.sub (counts, Random.below 5)
    val packet = List.map U8.fromInt
      [Random.below 2 * Random.below parts, parts, Vector.sub (lengths, Random.below 10),
       Vector.sub (steps, Random.below 5), Random.below 20 div 18]
    val after = U16.fromInt (Random.below 300)
    val step = U16.fromInt (Random.below 15)
    val count = U16.fromInt (1 + Random.below 300)
    val number = 1 + Random.below 24
  in
    ignore (Packet.sendBlock (voice, fn room =>
      Buffer.buildInto (room,
        <<0:u32le, 0:u8, 0:u8, 1:u8, 4:u8, after:u16le, number:i32le, step:u16le, count:u16le,
          (Bytes.fromList packet):bytes>>)))
  end

(* A block whose bytes are not all the same is none that was said. *)
fun isWhole block =
  let fun from i = i < 1 orelse (Bytes.sub (block, i) = Bytes.sub (block, 0) andalso from (i - 1)) in
    from (Bytes.length block - 1)
  end

fun run (_, 0, heard) = Log.line ("heard " ^ Int.toString heard)
  | run (voice, left, heard) =
      let
        val () = if Random.below 3 = 0 then order voice else ()
        val () = Process.sleep (Time.fromMilliseconds (Random.below 60))
        val length = Random.below 4001
      in
        case Voice.heard (voice, length) of
          NONE => run (voice, left - 1, heard)
        | SOME sound =>
            let
              val blocks = Sound.blocks sound
              val samples = List.foldl (fn (block, sum) => sum + Sound.samplesOf block) 0 blocks
              val count = List.length blocks
            in
              if samples > 8 * length orelse count > (length + 29) div 30 orelse not (List.all isWhole blocks) then
                Log.line (String.concat ["wrong: ", Int.toString length, " ", Int.toString samples, " ", Int.toString count])
              else ();
              run (voice, left - 1, heard + 1)
            end
      end

fun main {voice : Voice.radio} = run (voice, 1500, 0)
