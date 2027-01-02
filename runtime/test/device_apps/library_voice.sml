(* Voices between the runners' board, a parrot and a stranger, by the library that ships.
   What is heard is played, so that the blocks, the silences between them and the length are
   those that a loudspeaker gets.  No block here was spoken: each is so many bytes of its own
   place in the message. *)

fun block (bytes, part) = Bytes.tabulate (bytes, fn _ => U8.fromInt part)
fun blocks (bytes, count) = List.tabulate (count, fn part => block (bytes, part))

(* An order to the runners' other board, a block of the message 0, is for so many packets of a
   stranger's: how long until the first, in ticks, the number of its message, how far they are
   apart, how many they are, and then the part, of how many, the bytes, and how much more the
   next one's part and number are. *)
fun order (voice, asked as (after, number, step, count, (part, parts, bytes, partsUp, numberUp))) =
  let
    val packet = List.map U8.fromInt [part, parts, bytes, partsUp, numberUp]
    val (after, step, count) = (U16.fromInt after, U16.fromInt step, U16.fromInt count)
  in
    case Packet.sendBlock (voice, fn room =>
           Buffer.buildInto (room,
             <<0:u32le, 0:u8, 0:u8, 1:u8, 4:u8, after:u16le, number:i32le, step:u16le, count:u16le,
               (Bytes.fromList packet):bytes>>)) of
      Ok () => ()
    | Err _ => (Process.sleep (Time.fromMilliseconds 5); order (voice, asked))
  end

(* A message of full blocks in their order, one each 10 ticks, and some of it. *)
fun some (number, first, count, parts) = (100, number, 10, count, (first, parts, 124, 1, 0))
fun message (number, parts) = some (number, 0, parts, parts)

fun main {radio : Radio.radio, speaker : Sound.speaker, voice : Voice.radio} =
  let
    fun played (SOME sound) = (Log.line "heard"; Sound.play (speaker, sound))
      | played NONE = Log.line "nothing"

    (* What one call hears, whose length is from the word to what is said of it. *)
    fun hear (word, length) = (Log.line word; played (Voice.heard (voice, length)))

    (* The same of somebody who is still to speak, for whom it looks so many times. *)
    fun await (word, length, looks) =
      let
        fun look 0 = NONE
          | look left =
              case Voice.heard (voice, length) of
                NONE => (Process.sleep (Time.fromMilliseconds 10); look (left - 1))
              | heard => heard
      in
        Log.line word; played (look looks)
      end

    (* Everybody is quiet, and what is left of a message is gone. *)
    fun quiet () =
      ( Process.sleep (Time.fromMilliseconds 1500)
      ; case Packet.takeBlock (voice, fn _ => ()) of Ok () => quiet () | Err _ => () )

    fun said (word, orders, length) =
      ( List.app (fn one => order (voice, one)) orders
      ; await (word, length, 100)
      ; quiet () )

    val short = Sound.ofBlocks (blocks (60, 3))
  in
    hear ("nobody", 4000);
    (* The parrot. *)
    Voice.send (voice, Sound.ofBlocks (blocks (124, 9) @ [block (20, 9)]));
    await ("whole", 4000, 200);
    quiet ();
    Voice.send (voice, Sound.ofBlocks (blocks (124, 20)));
    await ("a gap", 4000, 200);
    quiet ();
    Voice.send (voice, Sound.row [short, Sound.tone (1000, 50), short, short]);
    await ("a row", 4000, 200);
    quiet ();
    Voice.send (voice, Sound.tone (1000, 50));
    await ("a tone", 4000, 30);
    Voice.send (voice, Sound.ofBlocks [block (60, 0), block (200, 1), block (60, 2)]);
    await ("a block of no codec", 4000, 200);
    quiet ();
    Radio.send (radio, "between");
    Voice.send (voice, short);
    await ("beside a text", 4000, 200);
    case Radio.heard radio of
      SOME (Radio.Text text) => Log.line ("text " ^ text)
    | _ => Log.line "no text";
    quiet ();
    (* A stranger. *)
    said ("endless", [message (1, 255)], 4000);
    said ("the second time alone",
          [some (2, 5, 5, 10),
           (150, 2, 10, 10, (0, 10, 124, 1, 0))], 4000);
    said ("two at once", [message (3, 12),
          (105, 4, 10, 11, (0, 11, 20, 1, 0))], 4000);
    said ("another count", [message (5, 8),
          (105, 5, 10, 8, (0, 20, 20, 1, 0))], 4000);
    said ("a quarter lost", [some (6, 1, 6, 8)], 4000);
    said ("more lost", [some (7, 1, 5, 8)], 4000);
    said ("no blocks of a codec", [(100, 8, 10, 4, (0, 4, 5, 1, 0))], 4000);
    said ("cut", [message (9, 12)], 200);
    said ("cut by gsm", [(100, 30, 10, 20, (0, 20, 65, 1, 0))], 500);
    (* One that dawdles, one that says one block again and again, and one of ever new messages. *)
    order (voice, (100, 10, 250, 30, (0, 200, 124, 1, 0)));
    Process.sleep (Time.fromMilliseconds 120);
    hear ("a dawdler", 1000);
    hear ("and behind it", 1000);
    quiet (); quiet (); quiet (); quiet (); quiet ();
    order (voice, (100, 11, 20, 200, (3, 9, 124, 0, 0)));
    Process.sleep (Time.fromMilliseconds 120);
    hear ("one block", 1000);
    Process.sleep (Time.fromMilliseconds 60);
    hear ("and once more", 1000);
    quiet (); quiet ();
    order (voice, (100, 100, 20, 200, (3, 9, 124, 0, 1)));
    Process.sleep (Time.fromMilliseconds 120);
    hear ("ever new", 1000);
    hear ("the next", 1000);
    quiet (); quiet ();
    order (voice, message (12, 2));
    Process.sleep (Time.fromMilliseconds 120);
    hear ("no time for it", 0);
    Log.line "over"
  end
