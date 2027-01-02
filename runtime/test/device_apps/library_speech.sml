(* What the library sound says of recorded blocks without a speaker: how long a block of each
   length plays, and what stands between two recordings that are taken apart. *)

fun ofLength length = Bytes.tabulate (length, fn _ => 0w0)

fun words numbers = String.concatWith " " (List.map Int.toString numbers)

fun main () =
  let
    val first = Sound.ofBlocks [ofLength 65, ofLength 33]
    val second = Sound.ofBlocks [ofLength 124]
    val row = Sound.row [first, second, Sound.tone (440, 10), first]
  in
    List.app
      (fn from =>
         Log.line (words (List.tabulate (10, fn more => Sound.samplesOf (ofLength (from + more))))))
      (List.tabulate (14, fn ten => 10 * ten));
    Log.line (words (List.map Bytes.length (Sound.blocks row)))
  end
